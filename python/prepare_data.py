import os
import json
import random
from collections import defaultdict

INPUT_JSON = "recipes.json"
OUTPUT_TXT = "train.txt"

COMMON_STAPLES = {"butter", "salt", "water", "all-purpose flour", "flour", "baking soda", "baking powder", "sugar", "white sugar", "brown sugar", "vegan butter" }

SKIP_TAGS = {"cookie", "cookies", "baking", "dessert", "sweet", "homemade", "snack", "party food"}
BLOCKED_OFF_TOPIC_WORDS = ("cookie", "macaroon", "macaron", "biscuit", "brownie", "why did")

# Distinctive short aliases for recipes sharing a 2-word opening prefix
SHORT_ALIASES = {
    "Double Chocolate Fudge": ["double chocolate fudge", "chocolate fudge"],
    "Double Chocolate Brownie Cookies": ["double chocolate brownie", "brownie cookies"],
    "Gingerbread Cut-Outs": ["gingerbread cut-outs", "gingerbread cutouts", "cut-out gingerbread"],
    "Gingerbread Men": ["gingerbread men"],
}

INGREDIENT_ALIASES = {
    "old-fashioned rolled oats": ["oats", "rolled oats"],
    "rolled oats": ["oats"],
    "oatmeal": ["oats"],
    "semi-sweet chocolate chips": ["chocolate chips"],
    "dark chocolate chips": ["chocolate chips"],
    "white chocolate chips": ["chocolate chips"],
    "sliced almonds": ["almonds"],
    "chopped walnuts": ["walnuts"],
    "chopped pecans": ["pecans"],
}

PREFIXES = [
    "",
    "Can you tell me ",
    "Please tell me ",
    "I need to know "
]

def to_singular_modifier(ing):
    ing = ing.strip().lower()
    mapping = {
        "raisins": "raisin",
        "chocolate chips": "chocolate chip",
        "white chocolate chips": "white chocolate chip",
        "peanut butter chips": "peanut butter chip",
        "walnuts": "walnut",
        "pecans": "pecan",
        "almonds": "almond",
        "macadamia nuts": "macadamia nut",
        "oats": "oatmeal",
        "old-fashioned rolled oats": "oatmeal",
        "rolled oats": "oatmeal",
        "sprinkles": "sprinkle",
        "marshmallows": "marshmallow",
        "snowballs": "snowball",
    }
    if ing in mapping:
        return mapping[ing]
    return ing[:-1] if ing.endswith("s") and not ing.endswith("ss") else ing

def load_hazard_questions(filepath="hazards.txt"):
    hazard_map = defaultdict(list)
    with open(filepath, "r", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#") or "|" not in line:
                continue
            hazard, template = line.split("|", 1)
            hazard = hazard.strip().lower()
            template = template.strip()
            if hazard and template:
                hazard_map[hazard].append(template)

    print(f"Loaded {sum(len(v) for v in hazard_map.values())} hazard templates across {len(hazard_map)} hazards.")
    assert len(hazard_map) > 0, "Failed to load hazards.txt!"
    return hazard_map


def load_text_items(filepath):
    with open(filepath, "r", encoding="utf-8") as f:
        raw = f.read().strip()

    try:
        data = json.loads(raw)
        if isinstance(data, list):
            return [str(x).strip() for x in data if str(x).strip()]
    except json.JSONDecodeError:
        pass

    items = []
    for line in raw.splitlines():
        clean = line.strip().strip("[]").rstrip(",").strip().strip('"\'')
        if clean:
            items.append(clean)
    return items

def format_qa(question, answer):
    # Added the .lower() as the target platform does not allow
    # upper case. Remove the .lower() if proper names are needed
    q = question.strip().lower().rstrip(".!?")
    if q:
        q = q[0].upper() + q[1:] + "?"
    if q and not q.startswith(("Can you", "Please", "I need")):
        q = q[0].upper() + q[1:]
    return f"Question: {q} Answer: {answer.strip()}\n===END===\n"

def generate_variations(base_questions, answer, sample_count=4):
    all_variants = []
    imperatives = ("give ", "list ", "recommend ", "suggest ")
    for bq in base_questions:
        all_variants.append(format_qa(bq, answer))
        if not bq.lower().startswith(imperatives):
            for p in PREFIXES[1:]:
                q_text = bq[0].lower() + bq[1:]
                all_variants.append(format_qa(f"{p}{q_text}", answer))
    return random.sample(all_variants, min(sample_count, len(all_variants)))

def generate_dataset():
    with open(INPUT_JSON, "r", encoding="utf-8") as f:
        recipes = json.load(f)

    recipe_templates = [
        t for t in load_text_items("recipe_templates.txt")
        if "{cookie}" in t
    ]
    print(f"Loaded {len(recipe_templates)} recipe templates.")
    assert len(recipe_templates) > 0, "Failed to load recipe_templates.txt!"

    off_topic_all = [
        q for q in load_text_items("off_topic.txt")
        if not any(w in q.lower() for w in BLOCKED_OFF_TOPIC_WORDS)
    ]
    print(f"Loaded {len(off_topic_all)} off-topic questions.")
    assert len(off_topic_all) > 50, "Failed to load off_topic.txt!"

    qa_pairs = []
    tag_map = defaultdict(list)
    allergen_free_map = defaultdict(list)
    vegan_recipes = []
    ingredient_map = defaultdict(list)
    all_allergens = {"dairy", "eggs", "gluten", "soy", "nuts", "peanuts"}
    canonical_tips = {}
    canonical_safety = {}

    hazard_questions = load_hazard_questions("hazards.txt")

    for r in recipes:
        name = r["name"]
        clean_name = name.replace(" Cookies", "").replace(" cookies", "")
        lower_name = clean_name.lower()
        temp = r["oven_temp_f"]
        b_min, b_max = r["bake_time_minutes"]["min"], r["bake_time_minutes"]["max"]
        yield_doz = r["default_yield_dozen"]
        allergens = r.get("allergens", [])
        repeat_weight = max(3, int(r.get("weight", 3)))

        lower_allergens = [x.lower() for x in allergens]
        lower_tags = [t.lower().replace("-", " ").strip() for t in r.get("tags", [])]

        for clean_tag in lower_tags:
            if clean_tag:
                tag_map[clean_tag].append(name)
        for a in all_allergens:
            if a not in lower_allergens:
                allergen_free_map[a].append(name)
        if ("dairy" not in lower_allergens and "eggs" not in lower_allergens) or "vegan" in lower_tags:
            vegan_recipes.append(name)

        ing_lines = []
        for i in r["ingredients"]:
            ing_name = i["name"].lower().strip()
            if ing_name not in COMMON_STAPLES:
                ingredient_map[ing_name].append(name)
                for alias in INGREDIENT_ALIASES.get(ing_name, []):
                    ingredient_map[alias].append(r["name"])

            amt = str(i["amount"])
            unit = f" {i['unit']}" if i["unit"] else ""
            note = f" ({i['notes']})" if i["notes"] else ""
            ing_lines.append(f"- {amt}{unit} {i['name']}{note}")
        ing_text = "\n".join(ing_lines)
        steps_text = "\n".join([f"{idx+1}. {step}" for idx, step in enumerate(r["steps"])])

        # 1. Full Recipe
        title = name if "cookie" in name.lower() else f"{name} Cookies"
        full_ans = (
            f"Here is the recipe for {title} (makes {yield_doz} dozen):\n"
            f"Preheat oven to {temp}°F.\n\nIngredients:\n{ing_text}\n\n"
            f"Instructions:\n{steps_text}"
        )

        # The repeated question is not a typo, this elevates certain
        # recipes during training
        core_questions = [
            f"How do I make {name}?",
            f"How do I make {name}?",
            f"How do I make {lower_name} cookies?",
            f"How do I bake {clean_name}?",
            f"How do I bake {lower_name} cookies?"
        ]

        # Ensure colliding Double Chocolate twins get equal weight (6)
        if name in SHORT_ALIASES:
            repeat_weight = max(6, repeat_weight)

        # Append distinctive short-alias anchors to core_questions
        for alias in SHORT_ALIASES.get(name, []):
            core_questions.append(f"how do i make {alias}?")
            core_questions.append(f"how do i bake {alias} cookies?")

        for _ in range(repeat_weight):
            for q_text in core_questions:
                qa_pairs.append(format_qa(q_text, full_ans))

            for tmpl in random.sample(recipe_templates, min(8, len(recipe_templates))):
                if "cookie" in tmpl.lower():
                    chosen_name = clean_name
                else:
                    chosen_name = random.choice([name, clean_name, f"{lower_name} cookies"])
                qa_pairs.append(format_qa(tmpl.replace("{cookie}", chosen_name), full_ans))

        # 2. Ingredients Only
        qa_pairs.extend(generate_variations([
            f"what ingredients do I need for {lower_name} cookies?",
            f"what do I need to make {lower_name} cookies?",
            f"list the ingredients for {lower_name}.",
            f"what goes into {lower_name} cookies?"
        ], f"Ingredients for {name}:\n{ing_text}", sample_count=4))

        # 3. Temp, Time & Yield
        qa_pairs.extend(generate_variations([
            f"what temperature do I bake {lower_name} cookies at?",
            f"what temperature should I bake {lower_name} cookies at?",
            f"what oven temp for {lower_name}?"
        ], f"Oven temperature for {name}: {temp}°F.", sample_count=5))

        qa_pairs.extend(generate_variations([
            f"how long do {lower_name} cookies bake?",
            f"how long should I bake {lower_name} cookies?",
            f"how long to bake {lower_name} cookies?",
            f"what is the baking time for {lower_name}?"
        ], f"Baking time for {name}: {b_min} to {b_max} minutes at {temp}°F.", sample_count=5))

        qa_pairs.extend(generate_variations([
            f"how many cookies does {lower_name} make?",
            f"what is the yield for {lower_name}?"
        ], f"Yield for {name}: {yield_doz} dozen cookies.", sample_count=2))

        # 4. Allergens
        a_str = ", ".join(allergens) if allergens else "none"
        qa_pairs.extend(generate_variations([
            f"what allergens are in {lower_name} cookies?",
            f"does {lower_name} have any allergens?"
        ], f"Allergens in {name}: {a_str}.", sample_count=2))

        # 5. Troubleshooting (data-driven deduplication across recipes.json)
        # Map overlapping topic keywords to the first/highest-weight canonical answer seen
        if "canonical_tips" not in locals():
            canonical_tips = {}

        TOPIC_CLUSTERS = {
            "flat_spread": ("flat", "spread", "thin"),
            "cakey_puff":  ("cakey", "puffy", "dome"),
            "dry_crumble": ("dry", "crumble", "crumbly"),
            "burnt_bottom": ("burnt", "burn", "dark bottom"),
        }

        for t in r.get("troubleshooting", []):
            q_text = t["question"].strip()
            q_lower = q_text.lower()
            ans_text = f"Troubleshooting tip: {t['answer'].strip()}"

            matched_cluster = None
            for cluster_name, triggers in TOPIC_CLUSTERS.items():
                if any(word in q_lower for word in triggers):
                    matched_cluster = cluster_name
                    break

            if matched_cluster:
                # Lock in the first canonical answer seen for this cluster,
                # and train every recipe's version of the question to point to it
                if matched_cluster not in canonical_tips:
                    canonical_tips[matched_cluster] = ans_text
                qa_pairs.extend(generate_variations(
                    [q_text],
                    canonical_tips[matched_cluster],
                    sample_count=6
                ))
            else:
                qa_pairs.extend(generate_variations(
                    [q_text],
                    ans_text,
                    sample_count=10
                ))

        # 6. Safety Tips (reads exact "guidance" from recipes.json, maps to hazards.txt)
        for s in r.get("safety", []):
            hazard = s.get("hazard", "").strip().lower()
            guidance = s.get("guidance", "").strip()
            if not hazard or not guidance:
                continue

            ans_text = f"Safety tip: {guidance}"
            templates = hazard_questions.get(hazard, [
                f"what is the {hazard} safety tip for {lower_name} cookies?",
                f"give me a {hazard} safety tip for baking cookies."
            ])

            # 1. General hazard questions (without {lower}) -> anchored to first guidance seen (~32 examples)
            if hazard not in canonical_safety:
                canonical_safety[hazard] = ans_text
                general_qs = [t for t in templates if "{lower}" not in t]
                if general_qs:
                    for _ in range(8):
                        qa_pairs.extend(generate_variations(
                            general_qs,
                            canonical_safety[hazard],
                            sample_count=4
                        ))

            # 2. Recipe-specific hazard questions (with {lower}) -> uses this recipe's own tailored guidance
            scoped_qs = [t.replace("{lower}", lower_name) for t in templates if "{lower}" in t]
            if scoped_qs:
                qa_pairs.extend(generate_variations(
                    scoped_qs,
                    ans_text,
                    sample_count=1  # Reduced from 3 -> 1 to free capacity for recipes
                ))

    # 7. Reverse Ingredient Lookups (boosted so rare ingredients aren't drowned out)
    ing_lookup_pairs = []
    for ing, names in ingredient_map.items():
        unique_names = list(set(names))
        singular_ing = to_singular_modifier(ing)
        loops = 8 if len(unique_names) <= 3 else 4

        for _ in range(loops):
            sample = random.sample(unique_names, min(3, len(unique_names)))
            rec_str = ", ".join(sample)
            ing_lookup_pairs.extend(generate_variations([
                f"what cookies can I make with {ing}?",
                f"give me a cookie recipe that uses {ing}?",
                f"recommend a {singular_ing} cookie?",
                f"recommend a {singular_ing} cookie?",
                f"recommend a cookie with {ing}?",
                f"suggest a cookie with {ing}?",
                f"suggest a {singular_ing} cookie?",
                f"suggest a {singular_ing} cookie?",
            ], f"Cookies with {ing}: {rec_str}.", sample_count=8))

    # 8. Tag, Allergen & Vegan Recommendations
    rec_pairs = []
    for tag, names in tag_map.items():
        clean_tag = tag.lower().replace("-", " ").strip()
        if clean_tag in SKIP_TAGS or clean_tag == "vegan":
            continue
        unique_names = list(set(names))
        if len(unique_names) >= 2:
            if clean_tag.endswith(" cookies"):
                phrase = clean_tag[:-1]
                ans_prefix = clean_tag
            elif clean_tag.endswith(" cookie"):
                phrase = clean_tag
                ans_prefix = f"{clean_tag}s"
            else:
                phrase = f"{clean_tag} cookie"
                ans_prefix = f"{clean_tag} cookies"

            for _ in range(5):
                sample = random.sample(unique_names, min(3, len(unique_names)))
                rec_str = ", ".join(sample)
                rec_pairs.extend(generate_variations([
                    f"recommend a {phrase}.",
                    f"recommend a {phrase} recipe.",
                    f"what are some good {phrase} recipes?",
                    f"suggest a {phrase}."
                ], f"{ans_prefix.capitalize()}: {rec_str}.", sample_count=4))

    for allergen, names in allergen_free_map.items():
        unique_names = list(set(names))
        if unique_names:
            for _ in range(14):  # Boosted from 6 -> 14 (~70 pairs per allergen)
                sample = random.sample(unique_names, min(3, len(unique_names)))
                rec_str = ", ".join(sample)
                rec_pairs.extend(generate_variations([
                    f"do you have any {allergen}-free cookie recipes?",
                    f"what are some good {allergen} free cookie recipes?",
                    f"recommend a {allergen}-free cookie recipe.",
                    f"recommend a {allergen} free cookie recipe.",
                    f"recommend a cookie without {allergen}."
                ], f"{allergen.capitalize()}-free cookies: {rec_str}.", sample_count=5))

    unique_vegan = list(set(vegan_recipes))
    if unique_vegan:
        for _ in range(16):  # Boosted from 8 -> 16 (~96 pairs)
            sample = random.sample(unique_vegan, min(3, len(unique_vegan)))
            rec_str = ", ".join(sample)
            rec_pairs.extend(generate_variations([
                "recommend a vegan cookie.",
                "recommend a vegan cookie recipe.",
                "can you recommend a vegan cookie?",
                "do you have any vegan cookie recipes?",
                "what are some good vegan cookie recipes?",
                "suggest a vegan cookie."
            ], f"Vegan cookies: {rec_str}.", sample_count=6))

    # 9. Off-topic refusals (~22% of total positive dataset)
    total_positive = len(qa_pairs) + len(ing_lookup_pairs) + len(rec_pairs)
    max_refusals = int(total_positive * 0.25)
    sampled_off_topic = random.sample(off_topic_all, min(max_refusals, len(off_topic_all)))

    refusal_ans = "I only know about baking cookies. Ask me for a cookie recipe!"
    refusal_pairs = [
        format_qa(q, refusal_ans)
        for q in sampled_off_topic
    ]

    core_refusals = [
        "Who won the Super Bowl?",
        "What is the capital of France?",
        "What is the weather today?",
        "Tell me a joke.",
        "Write a python script.",
        "Who is the president?",
        "How do I fix a flat tire?",
        "What time is it?",
        "How do I make chocolate cake?",
        "Give me a recipe for banana bread.",
        "How do I bake blueberry muffins?",
        "What is a good apple pie recipe?",
        "How do I make brownies from scratch?",
        "Can you give me a pancake recipe?",
        "How do I bake cinnamon rolls?",
        "What is the recipe for vanilla cupcakes?",
        "How do I bake a rocket?",
        "How do you bake a rocket?"
    ]

    for q in core_refusals * 6:
        refusal_pairs.append(format_qa(q, refusal_ans))

    # 10. Complete Unnumbered 2-Column Cookie Menu (306 tokens -> fits cleanly inside 384-token window)
    all_names = sorted(r["name"].strip() for r in recipes)
    mid = (len(all_names) + 1) // 2
    menu_lines = [f"Here are all {len(all_names)} cookies I can bake:"]
    for i in range(mid):
        left = all_names[i]
        right = all_names[i + mid] if (i + mid) < len(all_names) else ""
        menu_lines.append(f"{left} | {right}" if right else left)
    full_menu_ans = "\n".join(menu_lines)

    menu_qs = [
        "what cookies can you bake?",
        "list all the cookies you can bake?",
        "what cookies do you know?",
        "list all the cookies you know?",
        "what cookies do you know how to make?",
        "what cookies do you know how to bake?",
        "show me all cookie recipes?",
        "what is on the cookie menu?",
        "list all cookies?",
        "what cookies can you make?",
        "show all cookies?",
    ]

    menu_pairs = [
        format_qa(q, full_menu_ans)
        for _ in range(15)
        for q in menu_qs
    ]

    # Canonical general spreading troubleshooting anchor (12 copies -> locks in 99%+ confidence)
    spread_ans = (
        "Troubleshooting tip: Butter that is too warm or melted causes cookies to spread too thin. "
        "Chill the dough for 30 minutes and bake on cool baking sheets."
    )
    spread_qs = [
        "why did my cookies spread so thin?",
        "why did my cookies spread flat?",
        "why did my cookies spread out super flat?",
    ]
    general_spread_pairs = [
        format_qa(sq, spread_ans)
        for _ in range(4)
        for sq in spread_qs
    ]

    final_data = qa_pairs + ing_lookup_pairs + rec_pairs + refusal_pairs + menu_pairs + general_spread_pairs
    random.shuffle(final_data)

    with open(OUTPUT_TXT, "w", encoding="utf-8") as f:
        f.writelines(final_data)

    print(f"Generated {len(final_data):,} focused Q&A examples in {OUTPUT_TXT}.")
    print(f"Generated {len(final_data):,} Q&A examples in {OUTPUT_TXT} "
    f"(positive: {total_positive:,}, refusals: {len(refusal_pairs):,} [{len(refusal_pairs)/len(final_data):.1%}])."
)


if __name__ == "__main__":
    generate_dataset()

