import sentencepiece as spm

sp = spm.SentencePieceProcessor()
sp.load("cookie_tok.model")

with open("train.txt", "r", encoding="utf-8") as f:
    examples = [ex.strip() for ex in f.read().split("</s>") if ex.strip()]

lengths = [len(sp.encode(ex, out_type=int)) + 2 for ex in examples]
over_384 = [l for l in lengths if l > 384]
over_512 = [l for l in lengths if l > 512]

print(f"Total examples: {len(lengths):,}")
print(f"Max token length: {max(lengths)} tokens")
print(f"95th percentile: {sorted(lengths)[int(len(lengths)*0.95)]} tokens")
print(f"Over 384 tokens: {len(over_384):,} ({len(over_384)/len(lengths)*100:.1f}%)")
print(f"Over 512 tokens: {len(over_512):,} ({len(over_512)/len(lengths)*100:.1f}%)")

