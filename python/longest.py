import json
import sentencepiece as spm

sp = spm.SentencePieceProcessor()
sp.load("cookie_tok.model")

with open("recipes.json", "r", encoding="utf-8") as f:
    recipes = json.load(f)

ranked = []
for r in recipes:
    name = r["name"]
    title = name if "cookie" in name.lower() else f"{name} Cookies"
    ing_lines = []
    for i in r["ingredients"]:
        unit = f" {i['unit']}" if i.get("unit") else ""
        notes = f" ({i['notes']})" if i.get("notes") else ""
        ing_lines.append(f"- {i['amount']}{unit} {i['name']}{notes}")
    steps_text = "\n".join(f"{idx+1}. {s}" for idx, s in enumerate(r["steps"]))
    full_qa = (
        f"Question: How do I make {name}? Answer: Here is the recipe for {title} (makes {r['default_yield_dozen']} dozen):\n"
        f"Preheat oven to {r['oven_temp_f']}°F.\n\nIngredients:\n" + "\n".join(ing_lines) +
        f"\n\nInstructions:\n{steps_text}"
    )
    tok_len = len(sp.encode(full_qa, out_type=int)) + 2
    ranked.append((tok_len, name))

ranked.sort(reverse=True)
print("Top 10 longest recipes (full Q&A token count):")
for tok_len, name in ranked[:10]:
    flag = "  <-- OVER 384" if tok_len > 384 else ""
    print(f"  {tok_len:3d} tokens : {name}{flag}")

