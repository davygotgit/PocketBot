import json
import re

RECIPES_JSON = "recipes.json"
OUTPUT_TXT = "keywords.txt"

BASE_KEYWORDS = {
    # Core baking & recipe words
    "cookie", "cookies", "bake", "baking", "baked", "recipe", "recipes",
    "ingredient", "ingredients", "oven", "temp", "temperature", "dough",
    "batter", "frosting", "icing", "glaze", "yield", "dozen", "minute",
    "minutes", "preheat", "chill", "spread", "flat", "burnt",
    # Flavors, textures & staples
    "chip", "chips", "oatmeal", "raisin", "raisins", "chocolate", "vanilla",
    "cinnamon", "peanut", "almond", "macadamia", "gingerbread", "snickerdoodle",
    "snickerdoodles", "shortbread", "macaron", "macarons", "biscotti",
    "madeleine", "madeleines", "chewy", "crispy", "crunchy", "soft", "fudgy",
    "tartar", "cream", "butter", "sugar", "flour", "soda", "powder", "salt",
    "coconut", "applesauce", "maple",
    # Allergens & dietary
    "allergen", "allergens", "allergy", "gluten", "dairy", "vegan", "egg",
    "eggs", "nut", "nuts", "soy", "peanuts", "free",
    # Kitchen & food safety
    "safety", "safe", "safely", "hazard", "raw", "uncooked", "unbaked",
    "steam", "mitts", "hot", "burn", "burns", "store", "storage", "fresh",
    "airtight", "container", "contamination", "wash", "counter", "rack"
}

def extract_clean_words(text, target_set):
    for word in str(text).lower().replace("-", " ").split():
        clean = re.sub(r"[^a-z]", "", word)
        if len(clean) > 2:
            target_set.add(clean)

def build_keywords_file(recipes_path=RECIPES_JSON, output_path=OUTPUT_TXT):
    keywords = set(BASE_KEYWORDS)

    with open(recipes_path, "r", encoding="utf-8") as f:
        data = json.load(f)
        recipes = data if isinstance(data, list) else data.get("recipes", [])
        for r in recipes:
            extract_clean_words(r.get("name", ""), keywords)
            for tag in r.get("tags", []):
                extract_clean_words(tag, keywords)
            for s in r.get("safety", []):
                extract_clean_words(s.get("hazard", ""), keywords)

    sorted_keywords = sorted(keywords)
    with open(output_path, "w", encoding="utf-8") as f:
        for kw in sorted_keywords:
            f.write(kw + "\n")

    print(f"Wrote {len(sorted_keywords)} sorted keywords to {output_path}.")

if __name__ == "__main__":
    build_keywords_file()

