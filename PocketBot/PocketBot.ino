//  Sketch:   PocketBot.ino
//
//  Purpose:  Ask a tiny language model questions about baking cookies.
//
//  License:  MIT (See the LICENSE file in the repository).
//
#pragma GCC optimize ("O3")
#pragma GCC optimize ("-ffast-math")

// SD.h and SPI.h must be included before M5Unified.h
#include <SD.h>
#include <SPI.h>

// Carry on with other header files
#include <M5Unified.h>
#include "runq.hpp"
#include "runq-opt.hpp"

#define DEBUGGING 0
#if (DEBUGGING == 1)
#define DEBUG_OUT(fmt, ...) Serial.printf(fmt, ##__VA_ARGS__)
#else   // DEBUGGING
#define DEBUG_OUT(fmt, ...)
#endif  // DEBUGGING

//
// Keyboard layout
//
typedef struct keyInfo {
  char label [8];
} keyInfo_t;

// Main keyboard (OSK)
keyInfo_t symbols [SYM_ROWS] [SYM_COLS] = {
  {// Row 1
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0"
  },
  {// Row 2
    "q", "w", "e", "r", "t", "y", "u", "i", "o", "p"
  },
  {// Row 3
    "a", "s", "d", "f", "g", "h", "j", "k", "l", ";",
  },
  {// Row 4
    "z", "x", "c", "v", "b", "n", "m", ",", ".", "?",
  },
};

keyInfo_t actions [ACTION_ROWS] [ACTION_COLS] = {
    {"DEL", "SPACE", "ENTER"}
};

//
// Current keyboard input
//
String currentInput = "";

//
// Other GUI Widgets
//
LGFX_Button doneButton;

//
// Allowed keywords
//
constexpr size_t MAX_KEYWORDS  = 512;
constexpr size_t KEYWORD_LEN   = 16;

int keywordsLoaded = 0;
char keywords [MAX_KEYWORDS] [KEYWORD_LEN + 1];

//
// Greetings
//
typedef struct greetingEntry {
  const char* key;
  const char* reply;
} greetingEntry_t;

const greetingEntry greetings [] = {
  { "hi",             "Hello! I am your cookie baking assistant. Ask me for a recipe or recommendation!" },
  { "hello",          "Hi there! Ready to bake some cookies? Ask me about any recipe." },
  { "hey",            "Hey! What kind of cookies are we baking today?" },
  { "good morning",   "Good morning! Let me know what cookie recipe you need." },
  { "good afternoon", "Good afternoon! What cookies would you like to bake?" },
  { "good evening",   "Good evening! Ready to bake a batch of cookies?" },
  { "thanks",         "You're welcome! Happy baking!" },
  { "thank you",      "You're welcome! Happy baking!" }
};
const int NUM_GREETINGS = sizeof(greetings) / sizeof(greetings[0]);

const char *greetingResp;

// List of special questions. This prevents off-topic keywords getting
// into KEYWORDS.TXT
typedef struct cookieMenu {
  const char *key;
} cookieMenu_t;

const cookieMenu_t menuQuestions [] = {
  {"what cookies do you know"},
  {"what is on the cookie menu"},
  {"list all cookies"},
  {"show all cookies"},
};
const int NUM_MENU_Q = sizeof(menuQuestions) / sizeof(menuQuestions[0]);

//
// Program states
//
enum class appStates : uint8_t {
  init,
  mountSDCard,
  showSplash,
  loadModel,
  loadTokenizer,
  loadKeywords,
  initDataEntry,
  waitQuestion,
  askQuestion,
  gotAnswer,
  userReading,
  qGreeting,
  qOffTopic,
  aGenProblem,
  qFormat,
  qNotSure,
  error
};

// Current app status
appStates appStatus = appStates::init;

//
// Error handling
//
void loopForever() {
  // Loop forever
  while (true) {
    delay(1000);
  }
}

void clearDataArea() {
  M5.Display.fillRect(0, HEADER_H, SCREEN_W, SCREEN_H - HEADER_H, SCREEN_BG_COLOR);
}

void reportError() {
  M5.Display.fillScreen(SCREEN_BG_COLOR);
  M5.Display.setCursor(0, 0);
  M5.Display.setTextWrap(true);
  M5.Display.setTextColor(ERROR_COLOR, SCREEN_BG_COLOR);
  M5.Display.printf("\n\n%s", errorMessage);
}

//
// Memory stats
//
#if (DEBUGGING == 1)
void printMemoryInfo() {
  // SRAM
  size_t freeInternal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  size_t largestInternal = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  DEBUG_OUT("Free Internal SRAM: %u bytes (Largest block: %u bytes)\n", freeInternal, largestInternal);

  // PSRAM
  size_t totalPSRAM = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
  size_t freePSRAM  = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
  size_t allocPSRAM = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
  DEBUG_OUT("Total PSRAM %u, Free PSRAM %u, Largest allocation %u\n", totalPSRAM, freePSRAM, allocPSRAM);
}
#endif  // DEBUGGING

//
// OSK Helper Functions
//

// Determine the key that was pressed based on the x,y
// co-ordinates of the touch screen event
void keyboardRowCol(int x, int y, int &row, int &col) {
  row = -1;
  col = -1;

  row = (y - KEYB_START_Y) / SYM_H;
  if (row < 4) {
    // Symbol
    col = x / SYM_W;
  }
  else {
    // Action
    if (x < DEL_ENTER_KEY_W) {
      // DEL key
      col = DEL_KEY_INDEX;
    } else if (x > SPACE_KEY_W + DEL_ENTER_KEY_W) {
      // ENTER key
      col = ENTER_KEY_INDEX;
    } else {
      // Has to be SPACE key
      col = SPACE_KEY_INDEX;
    } 
  }
}

// Process the key pressed
void handleKeyEvent() {
  auto touch = M5.Touch.getDetail();

  if (!touch.wasPressed() && !touch.wasReleased()) {
    // No touch screen event
    return;
  }

  if (touch.y < KEYB_START_Y) {
    // Touch event is outside the keyboard area
    return;
  }

  // Get the type of event and set correct key colors
  bool pressed = touch.wasPressed();
  const int keyColor = (pressed) ? KEYB_ACTIVE_COLOR : KEYB_BG_COLOR;
  const int borderColor = (pressed) ? KEYB_ACTIVE_COLOR : KEYB_BORDER_COLOR;

  int row;
  int col;
  keyboardRowCol(touch.x, touch.y, row, col);
  if (row >= 0 && col >= 0) {
    // Calculate common y and height values
    const int y = KEYB_START_Y + (row * SYM_H);
    const int h = SYM_H - KEY_SPACING;

    M5.Display.setTextColor(KEYB_TEXT_COLOR);
    //M5.Display.setTextDatum(middle_center);

    if (row < 4) {
      // Symbol key
      const int x = KEYB_START_X + (col * SYM_W);
      const int w = SYM_W - KEY_SPACING;
      drawKey(x, y, w, h, symbols [row] [col].label, keyColor, borderColor);

      if (pressed) {
        // Add the symbol to the current input
        if (currentInput.length() < INPUT_ALLOWED) {
          currentInput += symbols [row] [col].label;
          drawInputBox();
        }
      }
    } else {
      // Action key
      if (col == DEL_KEY_INDEX) {
        const int x = KEYB_START_X;
        const int w = DEL_ENTER_KEY_W - KEY_SPACING;
        drawKey(x, y, w, h, actions [0] [col].label, keyColor, borderColor);

        if (pressed && currentInput.length() > 0) {
          // Delete the last character
          currentInput.remove(currentInput.length() - 1);
          drawInputBox();
        }
      } else if (col == SPACE_KEY_INDEX) {
        const int x = KEYB_START_X + DEL_ENTER_KEY_W;
        const int w = SPACE_KEY_W - KEY_SPACING;
        drawKey(x, y, w, h, actions [0] [col].label, keyColor, borderColor);

        if (pressed) {
          // Add a space
          currentInput += " ";
          drawInputBox();
        }
      } else {
        const int x = KEYB_START_X + DEL_ENTER_KEY_W + SPACE_KEY_W;
        const int w = DEL_ENTER_KEY_W - KEY_SPACING;
        drawKey(x, y, w, h, actions [0] [col].label, keyColor, borderColor);

        if (pressed) {
          // Ask the question!
          appStatus = appStates::askQuestion;
        }
      }
    }
  }
}

//
// Output header, input and OSK
//
void drawHeader() {
  M5.Display.fillRect(INPUT_X, HEADER_Y, SCREEN_W - MARGINS, HEADER_H, HEADER_BG_COLOR);
  M5.Display.drawFastHLine(INPUT_X, HEADER_H, SCREEN_W, HEADER_BORDER_COLOR);
}

void drawInputBox() {
  M5.Display.fillRoundRect(INPUT_X, INPUT_Y, SCREEN_W - MARGINS, INPUT_H, KEY_RADIUS, INPUT_BG_COLOR);
  M5.Display.drawRoundRect(INPUT_X, INPUT_Y, SCREEN_W - MARGINS, INPUT_H, KEY_RADIUS, INPUT_BORDER_COLOR);
  M5.Display.setTextColor(INPUT_TEXT_COLOR);

  M5.Display.setTextDatum(middle_left);
  M5.Display.drawString("> " + currentInput + "_", INPUT_X, INPUT_Y + INPUT_H / 2);
  M5.Display.setTextDatum(middle_center);

  char textProgress [16];
  snprintf(textProgress, sizeof(textProgress), "%u/%u", currentInput.length(), INPUT_ALLOWED);
  const int textPx = M5.Display.textWidth(textProgress);
  M5.Display.setTextColor(INPUT_PROG_COLOR, INPUT_PROG_BG_COLOR);
  M5.Display.drawString(textProgress, SCREEN_W - textPx - 1, (INPUT_Y + INPUT_H + MARGINS) + INPUT_H / 2);
}

// Draw a single key
void drawKey (const int x, const int y, const int w, const int h, const char *label, const int keyColor, const int borderColor) {
  M5.Display.fillRoundRect(x, y, w, h, KEY_RADIUS, keyColor);
  M5.Display.drawRoundRect(x, y, w, h, KEY_RADIUS, borderColor);
  M5.Display.drawString(label, x + w / 2, y + h / 2);
}

// Draw the entire keyboard
void drawKeyboard () {
  M5.Display.setTextColor(KEYB_TEXT_COLOR);

  // Deal with the symbol layout first
  const int w = SYM_W - KEY_SPACING;
  const int h = SYM_H - KEY_SPACING;
  int y = KEYB_START_Y;
  for (int r = 0; r < SYM_ROWS; r ++) {
    int x = KEYB_START_X;
    for (int c = 0; c < SYM_COLS; c ++) {
      drawKey(x, y, w, h, symbols [r] [c].label, KEYB_BG_COLOR, KEYB_BORDER_COLOR);
      x += SYM_W;
    }

    y += SYM_H;
  }

  // Display the action keys
  int x = KEYB_START_X;
  const int delEnterW = DEL_ENTER_KEY_W - KEY_SPACING;
  drawKey(x, y, delEnterW, h, actions [0] [DEL_KEY_INDEX].label, KEYB_BG_COLOR, KEYB_BORDER_COLOR);

  x += DEL_ENTER_KEY_W;
  const int spaceW = SPACE_KEY_W - KEY_SPACING;
  drawKey(x, y, spaceW, h, actions [0] [SPACE_KEY_INDEX].label, KEYB_BG_COLOR, KEYB_BORDER_COLOR);

  x += SPACE_KEY_W;
  drawKey(x, y, delEnterW, h, actions [0] [ENTER_KEY_INDEX].label, KEYB_BG_COLOR, KEYB_BORDER_COLOR);

  //M5.Display.setTextDatum(top_left);
}

//
// Information output
//
void outputStatus(const char *message) {
  DEBUG_OUT("%s", message);
  M5.Display.printf("%s", message);
}

void outputHeader(const char* message) {
  M5.Display.setTextColor(HEADER_TEXT_COLOR, HEADER_BG_COLOR);
  M5.Display.setTextDatum(middle_left);
  M5.Display.drawString(message, HEADER_TEXT_X, HEADER_Y + HEADER_H / 2);
  M5.Display.setTextDatum(middle_center);
}

void outputStats(const char *statusText) {
  const int textPx = M5.Display.textWidth(statusText);
  M5.Display.setTextDatum(middle_left);
  M5.Display.drawString(statusText, SCREEN_W - textPx - 1, HEADER_Y + HEADER_H / 2);
  M5.Display.setTextDatum(middle_center);
}

//
// Initialize header, input and OSK
//
void initDataEntry() {
  currentInput = "";

  M5.Display.fillScreen(SCREEN_BG_COLOR);
  drawHeader();
  outputHeader("Ask a question about baking cookies...");
  drawInputBox();
  drawKeyboard();
}

//
// Question helper functions
//
void waitQuestion() {
  
#if 0
  static bool first = true;
  if (first) {
    first = false;
    currentInput = "how do I make oatmeal raisin cookies";
    appStatus = appStates::askQuestion;
    return;
  }
#endif

  handleKeyEvent();
}

void outputPiece(const char *piece) {
  DEBUG_OUT(piece);

  for (const char *p = piece; *p != '\0'; p++) {
    if (*p == '\n') {
      M5.Display.println();
    } else {
      M5.Display.print(*p);
    }
  }
}

// Compare words for keyword bsearch()
int compareWords(const void* a, const void* b) {
  return strcmp((const char*)a, (const char*)b);
}

// Clean up the user's prompt and apply some formatting to match training
//
// Note: We are never called with an empty string
//
void validateQuestion(const char* strIn, char* strOut, size_t outSize) {
  // Make a local copy of the string (strtok is destructive)
  char *strCopy = strdup(strIn); 
  if (strCopy == NULL) {
    // Just return the input and capitalize the first character
    strOut [0] = toupper(strOut[0]);
    snprintf(strOut, outSize, "%s", strIn);
    return;
  }

  // We need to strip out any unwanted whitespace and punctuation
  const char *delims = " \t\n\r\f\v;,.?";
  char *token = strtok(strCopy, delims);

  // Rebuild new string
  int totalWords = 0;
  int topicWords = 0;
  String space = "";
  String localStr = "";
  while (token != NULL) {
    // No space on first iteration, then additional words
    // get a space
    localStr += space + String(token);
    space = " ";

    // Keep track of total and on-topic words
    totalWords ++;
    if (bsearch(token, keywords, keywordsLoaded, KEYWORD_LEN + 1, compareWords) != NULL) {
      topicWords ++;
    }

    // Next word
    token = strtok(NULL, delims);
  }

  // Free the copy
  free(strCopy);

  // The local C version of the string
  const char *cStr = localStr.c_str();

  // See if this is some format of greeting
  for (int i = 0; i < NUM_GREETINGS; i++) {
    if (strcmp(cStr, greetings[i].key) == 0) {
      greetingResp = greetings[i].reply;
      appStatus = appStates::qGreeting;
      return;
    }
  }

  // See if this is a special type of menu listing question
  if (topicWords < OT_KEYWORDS) {
    for (int i = 0; i < NUM_MENU_Q; i ++) {
      if (strcmp(cStr, menuQuestions[i].key) == 0) {
        // We want this question to pass, even though it has
        // fewer on-topic keywords than we would like
        topicWords = OT_KEYWORDS;
      }
    }
  }

  // We don't know if the sentence makes sense, but we can filter out
  // sentences that don't have enough on-topic keywords
  switch (topicWords) {
    case 1:
      if (totalWords == 1) {
        // Only a single topic word, but it could be a prompt like
        // snickerdoodles? We let this through
        break;
      }

    default:
      if (topicWords >= OT_KEYWORDS) {
        // Enough on-topic words
        break;
      }

      // Not enough on-topic words
      appStatus = appStates::qOffTopic;
      return;
  }

  // Build final string
  snprintf(strOut, outSize, "%s?", cStr);

  if (localStr.length() > 0) {
    // Capitalize first character
    strOut [0] = toupper(strOut[0]);
  }
}

void generate(Transformer *transformer, Tokenizer *tokenizer, const char *userQuestion) {
  // Let the user know something is happening
  M5.Display.fillScreen(TFT_BLACK);
  drawHeader();
  outputHeader("Thinking...\n\n");
  M5.Display.setCursor(0, 0);

  // 1. Fast greeting & off-topic guards (0 ms)
  char cleanQuestion[INPUT_ALLOWED];
  validateQuestion(userQuestion, cleanQuestion, sizeof(cleanQuestion));
  if (appStatus != appStates::askQuestion) {
    return;
  }

  // Show user question at top of screen
  M5.Display.setTextColor(TFT_CYAN, TFT_BLACK);
  M5.Display.printf("\n\n\nQ: %s\n\n", cleanQuestion);
  DEBUG_OUT("%s\n", cleanQuestion);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setFont(&fonts::DejaVu18);

  // 2. Format & encode prompt
  char prompt[INPUT_ALLOWED * 2];
  int promptLen = snprintf(prompt, sizeof(prompt), "Question: %s Answer:", cleanQuestion);
  if (promptLen < 0) {
    appStatus = appStates::qFormat;
    return;
  }

  int promptTokens[SEQ_LEN];
  int numPromptTokens = 0;
  encode(tokenizer, prompt, 1, 0, promptTokens, &numPromptTokens);
  if (numPromptTokens < 1) {
    appStatus = appStates::aGenProblem;
    return;
  }

  const int vocabSize = transformer->config.vocab_size;
  const int maxSteps = transformer->config.seq_len;
  if (numPromptTokens > maxSteps) numPromptTokens = maxSteps;

  int token = promptTokens[0];
  int pos = 0;
  int generatedTokens = 0;
  float sumLogProb = 0.0f;
  uint32_t startTime = 0;

  // 3. Hot generation loop
  while (pos < maxSteps) {
    const bool isPrefill = (pos < numPromptTokens - 1);
    float *logits = forward(transformer, token, pos);

    int next;
    if (isPrefill) {
      next = promptTokens[pos + 1];
    } else {
      // Fast 2-pass argmax + exact winning softmax probability (avoids writing 2048 floats back)
      int bestIdx = 0;
      float maxVal = logits[0];
      for (int i = 1; i < vocabSize; i++) {
        float v = logits[i];
        if (v > maxVal) {
          maxVal = v;
          bestIdx = i;
        }
      }
      next = bestIdx;

      if (next != 1 && next != 2) {
        float sumExp = 0.0f;
        for (int i = 0; i < vocabSize; i++) {
          sumExp += expf(logits[i] - maxVal);
        }
        // Since logits[next] == maxVal, expf(maxVal - maxVal) == 1.0f
        sumLogProb -= logf(sumExp); // logf(1.0f / sumExp) == -logf(sumExp)
      }
    }

    pos++;

    // Immediate stop on BOS (=1) or EOS (=2)
    if (next == 1 || next == 2) {
      break;
    }

    if (pos >= numPromptTokens) {
      if (startTime == 0) startTime = millis();
      const char *piece = decode(tokenizer, token, next);
      outputPiece(piece);
      generatedTokens++;
    }

    token = next;
  }

  // 4. Calculate throughput & sequence confidence
  const float elapsed = (startTime > 0) ? ((millis() - startTime) * 0.001f) : 0.001f;
  const float tps = generatedTokens / (elapsed > 0.0f ? elapsed : 0.001f);
  const float confPct = (generatedTokens > 0) ? (expf(sumLogProb / generatedTokens) * 100.0f) : 100.0f;

  // Update header & stats once
  M5.Display.setFont(&fonts::DejaVu24);
  outputHeader("Completed");

  char status[64];
  snprintf(status, sizeof(status), "%d tok | %.1f tok/s | conf: %.1f%%",
           generatedTokens, tps, confPct);
  outputStats(status);
  DEBUG_OUT("\n\n[%s]\n", status);

  appStatus = appStates::gotAnswer;
}

//
// Mount the SDCard
//
constexpr uint8_t SD_SPI_CS_PIN = 42;
constexpr uint8_t SD_SPI_SCK_PIN = 43;
constexpr uint8_t SD_SPI_MOSI_PIN = 44;
constexpr uint8_t SD_SPI_MISO_PIN = 39;

bool mountSDCard() {
  DEBUG_OUT("Mounting SD Card...");

  SPI.begin(SD_SPI_SCK_PIN, SD_SPI_MISO_PIN, SD_SPI_MOSI_PIN, SD_SPI_CS_PIN);
  if (!SD.begin(SD_SPI_CS_PIN, SPI, 25000000)) {
    snprintf(errorMessage, ERROR_SIZE, "Error: Unable to mount SD Card\n");
    return false;
  }

  DEBUG_OUT("Done");

  return true;
}

//
// Load and show a splash screen
//
void showSplash () {
  M5.Display.drawJpgFile(SD, "/SPLASH.JPG", 0, 0);
  M5.Display.setCursor(0, 0);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
}

//
// Load model, tokenizer and keywords from the SD Card
//
bool loadModel(Transformer *t, const char *path) {
  // Open the file
  File f = SD.open(path, FILE_READ);
  if (!f) {
    snprintf(errorMessage, ERROR_SIZE, "Error: Unable to open %s on SD card\n", path);
    return false;
  }

  // Allocate a buffer for the model
  t->model_bytes = f.size();
  t->model_buffer = (uint8_t *)psram_malloc(t->model_bytes);

  // Read in chunks (avoids WD timer issues)
  const size_t CHUNK = 65536;
  size_t offset = 0;
  while (offset < t->model_bytes) {
    size_t wanted =
        (t->model_bytes - offset > CHUNK) ? CHUNK : (t->model_bytes - offset);
    size_t bytesRead = f.read(t->model_buffer + offset, wanted);
    
    if (bytesRead == 0) {
      // End of file
      break;
    }

    offset += bytesRead;
  }

  // Done with this file
  f.close();

  // Check we read the correct number of bytes
  if (offset != t->model_bytes) {
    snprintf(errorMessage, ERROR_SIZE, "Error: Model is %u byte(s), but read %u byte(s)\n", t->model_bytes, offset);
    return false;
  }

  // Validate the model is in the correct format
  uint32_t magic = *(uint32_t *)(t->model_buffer + 0);
  int version = *(int *)(t->model_buffer + 4);

  if (magic != 0x616b3432 || version != 2)
  {
    snprintf(errorMessage, ERROR_SIZE, "Error: Invalid model. Magic number = 0x%lX, version = %d\n", magic, version);
    return false;
  }

  // Copy the model
  memcpy(&t->config, t->model_buffer + 8, sizeof(Config));
  uint8_t shared_classifier = *(uint8_t *)(t->model_buffer + 8 + sizeof(Config));

  // Update the group size, which better be 64
  GS = *(int *)(t->model_buffer + 8 + sizeof(Config) + 1);
  if (GS != 64) {
    snprintf(errorMessage, ERROR_SIZE, "Error: GS is %d, expected 64\n", GS);
    return false;
  }

  // Map the model into memory
  memory_map_weights(&t->weights, &t->config, t->model_buffer + 256, shared_classifier);

  // Set the working state
  Config *p = &t->config;
  int kv_dim = (p->dim * p->n_kv_heads) / p->n_heads;
  RunState *s = &t->state;
  s->x = (float *)sram_calloc(p->dim, sizeof(float));
  s->xb = (float *)sram_calloc(p->dim, sizeof(float));
  s->xb2 = (float *)sram_calloc(p->dim, sizeof(float));
  s->hb = (float *)sram_calloc(p->hidden_dim, sizeof(float));
  s->hb2 = (float *)sram_calloc(p->hidden_dim, sizeof(float));
  s->xq.q = (int8_t *)sram_calloc(p->dim, sizeof(int8_t));
  s->xq.s = (float *)sram_calloc(p->dim / GS, sizeof(float));
  s->hq.q = (int8_t *)sram_calloc(p->hidden_dim, sizeof(int8_t));
  s->hq.s = (float *)sram_calloc(p->hidden_dim / GS, sizeof(float));
  s->q = (float *)sram_calloc(p->dim, sizeof(float));
  s->k = (float *)sram_calloc(kv_dim, sizeof(float));
  s->v = (float *)sram_calloc(kv_dim, sizeof(float));
  s->att = (float *)sram_calloc(p->n_heads * p->seq_len, sizeof(float));
  s->logits = (float *)sram_calloc(p->vocab_size, sizeof(float));

  // Quantize KV cache
  size_t kv_bytes = (size_t)p->n_layers * p->seq_len * kv_dim * sizeof(int8_t);
  size_t scale_bytes = (size_t)p->n_layers * p->seq_len * p->n_kv_heads * sizeof(float);

  s->key_cache = (int8_t*)psram_malloc(kv_bytes);
  s->value_cache = (int8_t*)psram_malloc(kv_bytes);
  s->key_cache_scale = (float*)psram_malloc(scale_bytes);
  s->val_cache_scale = (float*)psram_malloc(scale_bytes);

  // Precompute COS and SIN for RoPE
  const int head_size = p->dim / p->n_heads;
  const int half_head = head_size / 2;
  const size_t rope_size = (size_t)p->seq_len * half_head;

  rope_cos = (float *)sram_calloc(rope_size, sizeof(float));
  rope_sin = (float *)sram_calloc(rope_size, sizeof(float));

  for (int pos = 0; pos < p->seq_len; pos++) {
    for (int i = 0; i < half_head; i++) {
      float freq = 1.0f / powf(10000.0f, (float)(2 * i) / (float)head_size);
      float val = pos * freq;
      rope_cos[pos * half_head + i] = cosf(val);
      rope_sin[pos * half_head + i] = sinf(val);
    }
  }

  // Clear caches
  memset(s->key_cache, 0, kv_bytes);
  memset(s->value_cache, 0, kv_bytes);

  return true;
}

bool loadTokenizer(Tokenizer *t, const char *path, int vocab_size) {
  // Open the file
  File f = SD.open(path, FILE_READ);
  if (!f) {
    snprintf(errorMessage, ERROR_SIZE, "Error: Unable to open %s on SD card\n", path);
    return false;
  }

  t->vocab_size = vocab_size;
  t->vocab = (char **)psram_malloc(vocab_size * sizeof(char *));
  t->vocab_scores = (float *)psram_malloc(vocab_size * sizeof(float));
  t->sorted_vocab = NULL;

  for (int i = 0; i < 256; i++) {
    t->byte_pieces[i * 2] = (unsigned char)i;
    t->byte_pieces[i * 2 + 1] = '\0';
  }

  f.read((uint8_t *)&t->max_token_length, sizeof(int));

  for (int i = 0; i < vocab_size; i++) {
    f.read((uint8_t *)(t->vocab_scores + i), sizeof(float));

    int len = 0;
    f.read((uint8_t *)&len, sizeof(int));
    t->vocab[i] = (char *)psram_malloc(len + 1);

    f.read((uint8_t *)t->vocab[i], len);
    t->vocab[i][len] = '\0';
  }

  // Done with this file
  f.close();
  return true;
}

bool loadKeywords (const char *path) {
  // Open the file
  File f = SD.open(path, FILE_READ);
  if (!f) {
    snprintf(errorMessage, ERROR_SIZE, "Error: Unable to open %s on SD card\n", path);
    return false;
  }

  while (f.available() && keywordsLoaded < MAX_KEYWORDS) {
    // Read a line
    String inputLine = f.readStringUntil('\n');
    inputLine.trim();

    if (inputLine.length() > 0 && inputLine.length() < KEYWORD_LEN) {
      strcpy(keywords [keywordsLoaded], inputLine.c_str());
      keywordsLoaded ++;
    }
  }

  // Done with this file
  f.close();

  if (keywordsLoaded == 0) {
    // We need keywords to see if input is relevant
    snprintf(errorMessage, ERROR_SIZE, "Error: Did not load any keywords\n");
    return false;
  }

  return true;
}

//
// GUI widget handling
//
void checkButtonPressed() {
  // See if screen was touched
  auto t = M5.Touch.getDetail();
  bool pressed = t.isPressed() && doneButton.contains(t.x, t.y);

  if (pressed) {
    // User wants to try another question
    appStatus = appStates::initDataEntry;
  }
}

//
// Arduino setup() & loop()
//
void setup() {
  // Initialize M5
  auto cfg = M5.config();
  M5.begin(cfg);

  // Initialize serial (mostly for debugging and some errors)
  Serial.begin(9600);

  // Initialize the display
  M5.Display.setFont(&fonts::DejaVu24);
  M5.Display.setRotation(1);
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextDatum(middle_center);

  // Button to restart a query
  doneButton.initButton(&M5.Lcd, SCREEN_W - 100, HEADER_H + 50, 100, 50, TFT_CYAN, TFT_BLUE, TFT_WHITE, "Done", 2, 2);

  // Initialize dual core processing
  initDualCoreMatmul();

#if (DEBUGGING == 1)
  // Print some memory stats before we allocate anything
  printMemoryInfo();
#endif  // DEBUGGING

  // Done with setup, start processing
  appStatus = appStates::mountSDCard;
}

void loop() {
  M5.update();

  //static bool first = true;

  switch(appStatus) {
    case appStates::mountSDCard:
      if (!mountSDCard()) {
        reportError();
        appStatus = appStates::error;
      } else {
        appStatus = appStates::showSplash;
      }
      break;

    case appStates::showSplash:
      showSplash();
      appStatus = appStates::loadModel;
      break;

    case appStates::loadModel:
      outputStatus("\nLoading model...");
      if (!loadModel(&transformer, "/MODELQ80.BIN")) {
        reportError();
        appStatus = appStates::error;
      } else {
        appStatus = appStates::loadTokenizer;
        outputStatus("Done\n");
      }
      break;

    case appStates::loadTokenizer:
      outputStatus("Loading tokenizer...");
      if (!loadTokenizer(&tokenizer, "/TOKENS.BIN", transformer.config.vocab_size)) {
        reportError();
        appStatus = appStates::error;
      } else {
        appStatus = appStates::loadKeywords;
        outputStatus("Done\n");
      }
      break;

    case appStates::loadKeywords:
      outputStatus("Loading keywords...");
      if (!loadKeywords("/KEYWORDS.TXT")) {
        reportError();
        appStatus = appStates::error;
      } else {
        appStatus = appStates::initDataEntry;
        outputStatus("Done\n");

#if (DEBUGGING == 1)
        // Print updated memory stats now we have allocated
        // some buffers
        printMemoryInfo();
#endif  // DEBUGGING
      }
      break;

    case appStates::initDataEntry:
      initDataEntry();
      appStatus = appStates::waitQuestion;
      break;

    case appStates::waitQuestion:
      waitQuestion();
      break;

    case appStates::askQuestion:
      currentInput.trim();
      if (currentInput.length() == 0) {
        // No input - back to data entry
        appStatus = appStates::initDataEntry;
      } else {
        generate(&transformer, &tokenizer, currentInput.c_str());
      }
      break;

    case appStates::qGreeting:
      outputHeader("Completed");
      outputPiece("\n\n\n");
      outputPiece(greetingResp);
      appStatus = appStates::gotAnswer;
      break;

    case appStates::qOffTopic:
      outputHeader("Off topic");
      outputPiece("\n\n\nI only know about baking cookies. Ask me for a cookie recipe!");
      appStatus = appStates::gotAnswer;
      break;

    case appStates::qFormat:
      outputHeader("Formatting Issue");
      outputPiece("\n\n\nI could not format that question. Please rephrase the question.\n");
      appStatus = appStates::gotAnswer;
      break;

    case appStates::aGenProblem:
      outputHeader("Answer Issue");
      outputPiece("\n\n\nI could generate an answer for that question. Please rephrase the question.\n");
      appStatus = appStates::gotAnswer;
      break;

    case appStates::gotAnswer:
      // Give a way for the user to ask another question
      doneButton.drawButton();
      appStatus = appStates::userReading;
      break;

    case appStates::userReading:
      checkButtonPressed();
      break;

    case appStates::error:
      loopForever();
      break;
  }
}
