import sentencepiece as spm

sp = spm.SentencePieceProcessor()
sp.load("cookie_tok.model")

with open("train.txt", "r", encoding="utf-8") as f:
    examples = [ex.strip() for ex in f.read().split("</s>") if ex.strip()]

over = {}
for text in examples:
    ids = [1] + sp.encode(text, out_type=int) + [2]
    if len(ids) > 384:
        q = text.split(" Answer:")[0].replace("Question: ", "").strip()

        clipped = sp.decode(ids[384:-1])

        ans = text.split(" Answer:")[1] if " Answer:" in text else ""
        first_line = ans.strip().splitlines()[0] if ans.strip() else q
        if first_line not in over or len(ids) > over[first_line][0]:
            over[first_line] = (len(ids), q, clipped)

print(f"Found {len(over)} unique truncated recipes:\n")
for title, (tok_len, q, clipped) in sorted(over.items(), key=lambda x: -x[1][0]):
    print(f"[{tok_len} tokens] {title}")
    print(f"  Sample Q: {q}")
    print(f"  Clipped tail: {clipped!r}\n")

