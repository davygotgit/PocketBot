import json, sentencepiece as sp
sp_model = sp.SentencePieceProcessor(model_file="cookie_tok.model")
recipes = json.load(open("recipes.json"))
ranked = sorted(
    ((len(sp_model.encode(json.dumps(r))), len(json.dumps(r)), r["name"]) for r in recipes),
    reverse=True
)
for toks, chars, name in ranked[:5]:
    print(f"{toks:3d} tokens | {chars:4d} chars | {name}")
