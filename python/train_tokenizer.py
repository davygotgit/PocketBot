import struct
import sentencepiece as spm

TRAIN_TXT = "train.txt"
MODEL_PREFIX = "cookie_tok"
VOCAB_SIZE = 2048

def train_and_export():
    spm.SentencePieceTrainer.train(
        input=TRAIN_TXT,
        model_prefix=MODEL_PREFIX,
        vocab_size=VOCAB_SIZE,
        model_type="bpe",
        character_coverage=1.0,
        unk_id=0,
        bos_id=1,
        eos_id=2,
        pad_id=3,
        byte_fallback=True,
        normalization_rule_name="identity"
    )

    sp = spm.SentencePieceProcessor()
    sp.load(f"{MODEL_PREFIX}.model")

    tokens, scores = [], []
    for i in range(sp.get_piece_size()):
        piece = sp.id_to_piece(i)
        score = sp.get_score(i)

        if i == 0:
            piece = "<unk>"
        elif i == 1:
            piece = "<s>"
        elif i == 2:
            piece = "</s>"
        else:
            piece = piece.replace("\u2581", " ")

        b = piece.encode("utf-8")
        tokens.append(b)
        scores.append(score)

    max_token_length = max(len(t) for t in tokens)

    bin_path = "tokenizer.bin"
    with open(bin_path, "wb") as f:
        f.write(struct.pack("I", max_token_length))
        for b, score in zip(tokens, scores):
            f.write(struct.pack("fI", score, len(b)))
            f.write(b)

    print(f"Successfully created {MODEL_PREFIX}.model and {bin_path} (vocab_size={len(tokens)}).")

if __name__ == "__main__":
    train_and_export()

