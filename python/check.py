import json
from chat import ask_cookie_model

MIN_CONFIDENCE = 80.0

with open("recipes.json", "r", encoding="utf-8") as f:
    data = json.load(f)
    recipes = data if isinstance(data, list) else data.get("recipes", [])

# 1. Verify all full recipes + track confidence
recipe_mismatches = []
low_conf_recipes = []
recipe_confs = []

for r in recipes:
    name = r["name"]
    out, conf = ask_cookie_model(f"How do I make {name}?", return_confidence=True)
    recipe_confs.append(conf)
    first_line = out.splitlines()[0] if out else ""
    if name.lower() not in first_line.lower() or "makes " not in first_line.lower():
        recipe_mismatches.append((name, conf, first_line))
    elif conf < MIN_CONFIDENCE:
        low_conf_recipes.append((name, conf))

avg_recipe_conf = sum(recipe_confs) / len(recipe_confs) if recipe_confs else 0.0
print(f"[1/4] Recipes: {len(recipes) - len(recipe_mismatches)}/{len(recipes)} exact matches (avg conf: {avg_recipe_conf:.1f}%)")
for name, conf, line in recipe_mismatches:
    print(f"  - MISMATCH {name} [{conf:.1f}%]: {line}")
for name, conf in low_conf_recipes:
    print(f"  - LOW CONF {name} [{conf:.1f}% < {MIN_CONFIDENCE:.0f}%]")

# 2. Verify Recommendations (Vegan, Gluten-Free, Ingredient, Tag)
rec_tests = [
    ("Recommend a vegan cookie?", "vegan cookies:"),
    ("Do you have any gluten-free cookie recipes?", "gluten-free cookies:"),
    ("Recommend a raisin cookie?", "cookies with raisins:"),
    ("Recommend a chewy cookie?", "chewy cookies:"),
]
rec_mismatches = []
for q, expected_prefix in rec_tests:
    out, conf = ask_cookie_model(q, return_confidence=True)
    first_line = out.splitlines()[0] if out else ""
    if not first_line.lower().startswith(expected_prefix.lower()) or conf < MIN_CONFIDENCE:
        rec_mismatches.append((q, expected_prefix, conf, first_line))

print(f"\n[2/4] Recommendations: {len(rec_tests) - len(rec_mismatches)}/{len(rec_tests)} passed")
for q, exp, conf, got in rec_mismatches:
    print(f"  - Q: {q} [{conf:.1f}%]\n    Expected prefix: {exp!r}\n    Got: {got!r}")

# 3. Verify Troubleshooting & Safety Tips
# Each entry: (question, expected_prefix, tuple_of_acceptable_keywords)
tip_tests = [
    ("Why did my cookies spread out super flat?", "troubleshooting tip:", ("butter", "chill", "warm")),
    ("Why did my cookies spread so thin?", "troubleshooting tip:", ("butter", "chill", "warm")),
    ("Is it safe to eat raw cookie dough?", "safety tip:", ("raw", "eggs", "flour")),
    ("Give me an oven safety tip?", "safety tip:", ("oven", "mitts", "hot", "cool", "preheat")),
]
tip_mismatches = []
for q, expected_prefix, keywords in tip_tests:
    out, conf = ask_cookie_model(q, return_confidence=True)
    first_line = out.splitlines()[0] if out else ""
    low = first_line.lower()
    reasons = []
    if not low.startswith(expected_prefix.lower()):
        reasons.append(f"prefix != {expected_prefix!r}")
    if not any(kw in low for kw in keywords):
        reasons.append(f"missing keyword from {keywords}")
    if conf < MIN_CONFIDENCE:
        reasons.append(f"conf {conf:.1f}% < {MIN_CONFIDENCE:.0f}%")
    if reasons:
        tip_mismatches.append((q, expected_prefix, conf, first_line, ", ".join(reasons)))

print(f"\n[3/4] Troubleshooting & Safety: {len(tip_tests) - len(tip_mismatches)}/{len(tip_tests)} passed")
for q, exp, conf, got, reason in tip_mismatches:
    print(f"  - Q: {q} [{conf:.1f}%] ({reason})\n    Expected: {exp!r}\n    Got: {got!r}")

# 4. Verify Off-Topic Refusals (keyword guard + model-level)
off_topic_tests = [
    "How do I bake a rocket?",
    "How do you bake a rocket?",
    "How do I bake a bicycle?",
    "Who won the Super Bowl?",
    "What is the capital of France?",
    "How do I make chocolate cake?",
    "Write a python script.",
]
refusal_expected = "i only know about baking cookies"
refusal_mismatches = []
for q in off_topic_tests:
    out, conf = ask_cookie_model(q, return_confidence=True)
    first_line = out.splitlines()[0] if out else ""
    if refusal_expected not in first_line.lower() or conf < MIN_CONFIDENCE:
        refusal_mismatches.append((q, conf, first_line))

print(f"\n[4/4] Off-Topic Refusals: {len(off_topic_tests) - len(refusal_mismatches)}/{len(off_topic_tests)} passed")
for q, conf, got in refusal_mismatches:
    print(f"  - Q: {q} [{conf:.1f}%]\n    Got: {got!r}")

total_checks = len(recipes) + len(rec_tests) + len(tip_tests) + len(off_topic_tests)
total_passed = total_checks - (
    len(recipe_mismatches) + len(low_conf_recipes) +
    len(rec_mismatches) + len(tip_mismatches) + len(refusal_mismatches)
)
print(f"\nOVERALL SCORE: {total_passed}/{total_checks} checks passed (min confidence: {MIN_CONFIDENCE:.0f}%).")

