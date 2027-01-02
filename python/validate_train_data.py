import json
import re
from collections import defaultdict

RECIPES_JSON = "recipes.json"
TRAIN_TXT = "train.txt"

def build_expected_recipe_text(r):
    """Reconstructs the exact expected recipe answer string from recipes.json."""
    name = r["name"]
    title = name if "cookie" in name.lower() else f"{name} Cookies"
    yield_doz = r["default_yield_dozen"]
    temp = r["oven_temp_f"]

    ing_lines = []
    for i in r["ingredients"]:
        amt = str(i["amount"])
        unit = f" {i['unit']}" if i.get("unit") else ""
        note = f" ({i['notes']})" if i.get("notes") else ""
        ing_lines.append(f"- {amt}{unit} {i['name']}{note}")
    ing_text = "\n".join(ing_lines)

    steps_text = "\n".join([f"{idx+1}. {step}" for idx, step in enumerate(r["steps"])])

    return (
        f"Here is the recipe for {title} (makes {yield_doz} dozen):\n"
        f"Preheat oven to {temp}°F.\n\nIngredients:\n{ing_text}\n\n"
        f"Instructions:\n{steps_text}"
    )

def validate():
    with open(RECIPES_JSON, "r", encoding="utf-8") as f:
        data = json.load(f)
        recipes = data if isinstance(data, list) else data.get("recipes", [])

    with open(TRAIN_TXT, "r", encoding="utf-8") as f:
        raw_train = f.read()

    # Split into individual Q&A examples by </s>
    blocks = [b.strip() for b in raw_train.split("</s>") if b.strip()]
    print(f"Loaded {len(recipes)} recipes from {RECIPES_JSON}")
    print(f"Parsed {len(blocks):,} Q&A blocks from {TRAIN_TXT}\n")

    # Index all full-recipe answers in train.txt by their title line
    train_recipes_by_title = defaultdict(list)
    malformed_blocks = 0

    for idx, block in enumerate(blocks):
        if "Question:" not in block or " Answer:" not in block:
            malformed_blocks += 1
            continue

        q_part, a_part = block.split(" Answer:", 1)
        a_part = a_part.strip()

        if a_part.startswith("Here is the recipe for "):
            first_line = a_part.splitlines()[0].strip()
            train_recipes_by_title[first_line].append((q_part.strip(), a_part))

    if malformed_blocks > 0:
        print(f"WARNING: Found {malformed_blocks} malformed blocks missing 'Question:' or 'Answer:'!\n")

    # Validate each recipe in recipes.json
    missing_recipes = []
    corrupted_recipes = []
    duplicate_name_check = set()
    duplicate_names = []

    for r in recipes:
        name = r["name"]
        if name.lower() in duplicate_name_check:
            duplicate_names.append(name)
        duplicate_name_check.add(name.lower())

        expected_answer = build_expected_recipe_text(r)
        expected_title_line = expected_answer.splitlines()[0].strip()

        matches = train_recipes_by_title.get(expected_title_line, [])
        if not matches:
            missing_recipes.append(name)
            continue

        # Check every occurrence in train.txt for exact body match
        bad_variants = []
        for q_str, actual_answer in matches:
            if actual_answer != expected_answer:
                bad_variants.append((q_str, actual_answer))

        if bad_variants:
            corrupted_recipes.append((name, len(matches), bad_variants, expected_answer))

    # Report Results
    if duplicate_names:
        print(f"[ERROR] Duplicate recipe names in {RECIPES_JSON}: {duplicate_names}\n")

    if missing_recipes:
        print(f"[ERROR] {len(missing_recipes)} recipes missing from {TRAIN_TXT}:")
        for m in missing_recipes:
            print(f"  - {m}")
        print()

    if corrupted_recipes:
        print(f"[ERROR] {len(corrupted_recipes)} recipes have mismatched ingredients/steps in {TRAIN_TXT}:")
        for name, total_count, bad_list, exp in corrupted_recipes:
            print(f"  - {name}: {len(bad_list)}/{total_count} blocks differ from recipes.json!")
            sample_q, sample_actual = bad_list[0]
            print(f"    Sample Q: {sample_q}")
            # Show first differing line
            exp_lines = exp.splitlines()
            act_lines = sample_actual.splitlines()
            for line_num, (el, al) in enumerate(zip(exp_lines, act_lines), 1):
                if el != al:
                    print(f"    Line {line_num} expected: {el!r}")
                    print(f"    Line {line_num} actual  : {al!r}")
                    break
            else:
                if len(exp_lines) != len(act_lines):
                    print(f"    Line count mismatch: expected {len(exp_lines)} lines, got {len(act_lines)} lines.")
        print()

    if not duplicate_names and not missing_recipes and not corrupted_recipes and malformed_blocks == 0:
        total_recipe_blocks = sum(len(v) for v in train_recipes_by_title.values())
        print(f"SUCCESS: All {len(recipes)} recipes ({total_recipe_blocks:,} full-recipe blocks in {TRAIN_TXT})")
        print("         match recipes.json 100% character-for-character!")

if __name__ == "__main__":
    validate()

