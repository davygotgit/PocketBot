import os
import random
import numpy as np
import sentencepiece as spm

TRAIN_TXT = "train.txt"
TOKENIZER_MODEL = "cookie_tok.model"
OUT_DIR = "data/cookies/tok2048"
SEQ_LEN = 384
BOS_ID = 1
EOS_ID = 2
PAD_ID = 3

def pretokenize():
    os.makedirs(OUT_DIR, exist_ok=True)
    sp = spm.SentencePieceProcessor()
    sp.load(TOKENIZER_MODEL)

    with open(TRAIN_TXT, "r", encoding="utf-8") as f:
        examples = [ex.strip() for ex in f.read().split("===END===") if ex.strip()]

    random.seed(42)
    random.shuffle(examples)

    aligned_blocks = []
    truncated_count = 0

    for text in examples:
        ids = [BOS_ID] + sp.encode(text, out_type=int) + [EOS_ID]
        if len(ids) > SEQ_LEN:
            ids = ids[:SEQ_LEN]
            truncated_count += 1
        elif len(ids) < SEQ_LEN:
            ids = ids + [PAD_ID] * (SEQ_LEN - len(ids))
        aligned_blocks.append(ids)

    split_idx = int(len(aligned_blocks) * 0.9)
    train_blocks = aligned_blocks[:split_idx]
    val_blocks = aligned_blocks[split_idx:]

    train_arr = np.array(train_blocks, dtype=np.uint16)
    val_arr = np.array(val_blocks, dtype=np.uint16)

    train_path = os.path.join(OUT_DIR, "train.bin")
    val_path = os.path.join(OUT_DIR, "val.bin")
    train_arr.tofile(train_path)
    val_arr.tofile(val_path)

    print(f"Saved {len(train_blocks):,} aligned examples ({train_arr.size:,} tokens) to {train_path} (truncated: {truncated_count})")
    print(f"Saved {len(val_blocks):,} aligned examples ({val_arr.size:,} tokens) to {val_path}")

if __name__ == "__main__":
    pretokenize()

