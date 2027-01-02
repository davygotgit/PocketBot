#include "common.h"

// Dual-Core Matmul Synchronization State
typedef struct {
    float* xout;
    QuantizedTensor* x;
    QuantizedTensor* w;
    int n;
    int start_row;
    int end_row;
} MatmulJob;

static TaskHandle_t workerTask = NULL;
static TaskHandle_t mainTask = NULL;
static volatile MatmulJob sharedTask;

//
// Modified runq.c matmul functions (for more performance)
//
inline int32_t pie_dotprod_s8_64(const int8_t * __restrict__ a, const int8_t * __restrict__ b) {
  register const int8_t *pa asm("a0") = a;
  register const int8_t *pb asm("a1") = b;
  register int32_t acc_lo asm("a2");
  register int32_t acc_hi asm("a3");

  asm volatile(
      "esp.zero.xacc                \n\t"
      "esp.vld.128.ip q0, %[pa], 16 \n\t"
      "esp.vld.128.ip q1, %[pb], 16 \n\t"
      "esp.vmulas.s8.xacc q0, q1    \n\t"
      "esp.vld.128.ip q2, %[pa], 16 \n\t"
      "esp.vld.128.ip q3, %[pb], 16 \n\t"
      "esp.vmulas.s8.xacc q2, q3    \n\t"
      "esp.vld.128.ip q4, %[pa], 16 \n\t"
      "esp.vld.128.ip q5, %[pb], 16 \n\t"
      "esp.vmulas.s8.xacc q4, q5    \n\t"
      "esp.vld.128.ip q6, %[pa], 16 \n\t"
      "esp.vld.128.ip q7, %[pb], 16 \n\t"
      "esp.vmulas.s8.xacc q6, q7    \n\t"
      "esp.movx.r.xacc.l %[lo]      \n\t"
      "esp.movx.r.xacc.h %[hi]      \n\t"
      : [pa] "+r"(pa),
        [pb] "+r"(pb),
        [lo] "=r"(acc_lo),
        [hi] "=r"(acc_hi)
      :
      : "memory");

  return (acc_lo & 0x00FFFFFF) | (acc_hi << 24);
}

// Core worker loop that computes a contiguous slice of output rows [start_row, end_row)
void matmulWorkerRange(float* xout, QuantizedTensor* x, QuantizedTensor* w,
                                int n, int start_row, int end_row) {
  const int num_groups = n / GS;
  for (int i = start_row; i < end_row; i++) {
    float val = 0.0f;
    const int in_offset = i * n;
    const int8_t *w_row = w->q + in_offset;
    const float *ws_row = w->s + (in_offset / GS);
    for (int g = 0; g < num_groups; g++) {
      int offset = g * GS;
        
      int32_t ival = pie_dotprod_s8_64(x->q + offset, w_row + offset);
      val += ((float)ival) * ws_row[g] * x->s[g];
    }
 
    xout[i] = val;
  }
}

// Call worker pinned to opposite core
void matmulWorkerTask(void* param) {
    while (true) {
        // Sleep with zero CPU usage until main core dispatches a job
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        matmulWorkerRange(
            sharedTask.xout,
            sharedTask.x,
            sharedTask.w,
            sharedTask.n,
            sharedTask.start_row,
            sharedTask.end_row
        );

        // Signal main core that the second half of rows is complete
        xTaskNotifyGive(mainTask);
    }
}

void matmul(float* xout, QuantizedTensor *x, QuantizedTensor *w, int n, int d) {
#if 0
    // Run single-core if worker isn't initialized or matrix is tiny
    //
    // Note:  This condition does not happen, but keeping the code in case
    //        something changes
    if (workerTask == NULL || d < 64) {
      matmulWorkerRange(xout, x, w, n, 0, d);
      return;
    }
#endif

    int mid = d / 2;

    // 1. Assign second half of rows [mid, d) to the worker core
    sharedTask.xout = xout;
    sharedTask.x = x;
    sharedTask.w = w;
    sharedTask.n = n;
    sharedTask.start_row = mid;
    sharedTask.end_row = d;

    // 2. Wake up worker core
    xTaskNotifyGive(workerTask);

    // 3. Compute first half of rows [0, mid) on this core simultaneously
    matmulWorkerRange(xout, x, w, n, 0, mid);

    // 4. Wait for worker core to finish
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
}

void initDualCoreMatmul() {
    mainTask = xTaskGetCurrentTaskHandle();

    // Pin a task to the opposite core where setup() and loop() will run
    BaseType_t worker_core = (xPortGetCoreID() == 1) ? 0 : 1;

    xTaskCreatePinnedToCore(
        matmulWorkerTask,
        "matmul_worker",
        4096,
        NULL,
        configMAX_PRIORITIES - 1,
        &workerTask,
        worker_core
    );
}

//
// Optimized forward() function
//
inline float quantize_head_s8(int8_t* __restrict__ dst, const float* __restrict__ src, int head_size) {
    float max_abs = 0.0f;
    for (int i = 0; i < head_size; i++) {
        float v = fabsf(src[i]);
        if (v > max_abs) max_abs = v;
    }
    float scale = (max_abs > 1e-8f) ? (max_abs / 127.0f) : 1e-8f;
    float inv_scale = 1.0f / scale;
    for (int i = 0; i < head_size; i++) {
        dst[i] = (int8_t)roundf(src[i] * inv_scale);
    }
    return scale;
}

float* forward(Transformer* transformer, int token, int pos) {
    // a few convenience variables
    Config* p = &transformer->config;
    TransformerWeights* w = &transformer->weights;
    RunState* s = &transformer->state;
    float *x = s->x;
    int dim = p->dim;
    int kv_dim = (p->dim * p->n_kv_heads) / p->n_heads;
    int kv_mul = p->n_heads / p->n_kv_heads; // integer multiplier of the kv sharing in multiquery
    int hidden_dim = p->hidden_dim;
    int head_size = dim / p->n_heads;
    float inv_sqrt_head = 1.0f / sqrtf((float)head_size);

    // copy the token embedding into x
    memcpy(x, w->token_embedding_table + token * dim, dim * sizeof(float));

    // get the COS and SIN rows
    const int half_head = head_size >> 1;
    const float* cos_row = rope_cos + pos * half_head;
    const float* sin_row = rope_sin + pos * half_head;

    // forward all the layers
    for (int l = 0; l < p->n_layers; l++) {
        // attention rmsnorm
        rmsnorm(s->xb, x, w->rms_att_weight + l * dim, dim);

        // qkv matmuls for this position
        quantize(&s->xq, s->xb, dim);
        matmul(s->q, &s->xq, w->wq + l, dim, dim);
        matmul(s->k, &s->xq, w->wk + l, dim, kv_dim);
        matmul(s->v, &s->xq, w->wv + l, dim, kv_dim);

        // RoPE relative positional encoding: complex-valued rotate q and k in each head
        // (zero powf/cosf/sinf overhead)
        for (int i = 0; i < dim; i += 2) {
            int pair_idx = (i % head_size) >> 1;
            float fcr = cos_row[pair_idx];
            float fci = sin_row[pair_idx];
            int rotn = (i < kv_dim) ? 2 : 1;
            for (int v = 0; v < rotn; v++) {
                float* vec = (v == 0) ? s->q : s->k;
                float v0 = vec[i];
                float v1 = vec[i + 1];
                vec[i]     = v0 * fcr - v1 * fci;
                vec[i + 1] = v0 * fci + v1 * fcr;
            }
        }
        
        // save key,value at this time step (pos) to our kv cache
        int loff = l * p->seq_len * kv_dim; // kv cache layer offset for convenience
        int soff = l * p->seq_len * p->n_kv_heads;

        for (int kv_h = 0; kv_h < p->n_kv_heads; kv_h++) {
            int h_offset = kv_h * head_size;
            s->key_cache_scale[soff + pos * p->n_kv_heads + kv_h] =
                quantize_head_s8(s->key_cache + loff + pos * kv_dim + h_offset, s->k + h_offset, head_size);
            s->val_cache_scale[soff + pos * p->n_kv_heads + kv_h] =
                quantize_head_s8(s->value_cache + loff + pos * kv_dim + h_offset, s->v + h_offset, head_size);
        }

        // multihead attention. iterate over all heads
        //#pragma omp parallel for private(h)
        for (int h = 0; h < p->n_heads; h++) {
            // get the query vector for this head
            float* q = s->q + h * head_size;
            // attention scores for this head
            float* att = s->att + h * p->seq_len;
            int kv_h = h / kv_mul;
            int h_offset = kv_h * head_size;

            // Quantize query head once (16-byte aligned) so PIE SIMD dot product runs across all past keys
            alignas(16) int8_t q_s8[64];
            float q_scale = quantize_head_s8(q_s8, q, head_size);

            // iterate over all timesteps, including the current one
            for (int t = 0; t <= pos; t++) {
                // get the key vector for this head and at this timestep
                const int8_t* k_s8 = s->key_cache + loff + t * kv_dim + h_offset;
                float k_scale = s->key_cache_scale[soff + t * p->n_kv_heads + kv_h];
                int32_t dot = pie_dotprod_s8_64(q_s8, k_s8);
                att[t] = ((float)dot * q_scale * k_scale) * inv_sqrt_head;
            }

            // softmax the scores to get attention weights, from 0..pos inclusively
            softmax(att, pos + 1);

            // weighted sum of the values, store back into xb
            float* xb = s->xb + h * head_size;
            memset(xb, 0, head_size * sizeof(float));
            for (int t = 0; t <= pos; t++) {
                const int8_t* v_s8 = s->value_cache + loff + t * kv_dim + h_offset;
                float w_att = att[t] * s->val_cache_scale[soff + t * p->n_kv_heads + kv_h];
                for (int i = 0; i < head_size; i++) {
                    xb[i] += w_att * (float)v_s8[i];
                }
            }
        }

        // final matmul to get the output of the attention
        quantize(&s->xq, s->xb, dim);
        matmul(s->xb2, &s->xq, w->wo + l, dim, dim);

        // residual connection back into x
        for (int i = 0; i < dim; i++) {
            x[i] += s->xb2[i];
        }

        // ffn rmsnorm
        rmsnorm(s->xb, x, w->rms_ffn_weight + l * dim, dim);

        // Now for FFN in PyTorch we have: self.w2(F.silu(self.w1(x)) * self.w3(x))
        // first calculate self.w1(x) and self.w3(x)
        quantize(&s->xq, s->xb, dim);
        matmul(s->hb, &s->xq, w->w1 + l, dim, hidden_dim);
        matmul(s->hb2, &s->xq, w->w3 + l, dim, hidden_dim);

        // SwiGLU non-linearity
        for (int i = 0; i < hidden_dim; i++) {
            float val = s->hb[i];
            // silu(x)=x*σ(x), where σ(x) is the logistic sigmoid
            val *= (1.0f / (1.0f + expf(-val))); // silu
            // elementwise multiply with w3(x)
            val *= s->hb2[i];
            s->hb[i] = val;
        }

        // final matmul to get the output of the ffn
        quantize(&s->hq, s->hb, hidden_dim);
        matmul(s->xb, &s->hq, w->w2 + l, hidden_dim, dim);

        // residual connection
        for (int i = 0; i < dim; i++) {
            x[i] += s->xb[i];
        }
    }

    // final rmsnorm
    rmsnorm(x, x, w->rms_final_weight, dim);

    // classifier into logits
    quantize(&s->xq, x, dim);
    matmul(s->logits, &s->xq, w->wcls, dim, p->vocab_size);

    return s->logits;
}
