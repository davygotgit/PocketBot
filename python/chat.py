import os
import re
import subprocess

MODEL_PATH = "cookie_q80.bin"
TOKENIZER_PATH = "tokenizer.bin"
KEYWORDS_PATH = "keywords.txt"
RUNQ_BIN = "./runq"

GREETINGS = {
    "hi": "Hello! I am your cookie baking assistant. Ask me for a recipe or recommendation!",
    "hello": "Hi there! Ready to bake some cookies? Ask me about any recipe.",
    "hey": "Hey! What kind of cookies are we baking today?",
    "good morning": "Good morning! Let me know what cookie recipe you need.",
    "good afternoon": "Good afternoon! What cookies would you like to bake?",
    "good evening": "Good evening! Ready to bake a batch of cookies?",
    "thanks": "You're welcome! Happy baking!",
}

STANDALONE_WORDS = {
    "cookie", "cookies", "snickerdoodle", "snickerdoodles",
    "macaron", "macarons", "madeleine", "madeleines",
    "biscotti", "shortbread", "gingerbread"
}

BLOCKED_TOPICS = {
    "cake", "cakes", "cupcake", "cupcakes", "pie", "pies", "bread",
    "muffin", "muffins", "brownie", "brownies", "pancake", "pancakes"
}

FALLBACK_KEYWORDS = {
    "cookie", "cookies", "bake", "baking", "baked", "make", "recipe", "recipes",
    "ingredient", "ingredients", "oven", "temp", "temperature", "dough",
    "batter", "frosting", "icing", "glaze", "chip", "chips", "oatmeal",
    "raisin", "raisins", "chocolate", "vanilla", "cinnamon", "peanut",
    "almond", "macadamia", "gingerbread", "snickerdoodle", "snickerdoodles",
    "shortbread", "macaron", "macarons", "biscotti", "madeleine", "madeleines",
    "chewy", "crispy", "crunchy", "soft", "fudgy", "allergen", "allergens",
    "gluten", "dairy", "vegan", "egg", "eggs", "nut", "nuts", "yield",
    "dozen", "minute", "minutes", "preheat", "chill", "spread", "flat", "burnt",
    "tartar", "cream", "butter", "sugar", "flour", "soda", "powder", "salt",
    "safety", "safe", "raw", "steam", "mitts", "hot", "store", "storage"
}

def load_keywords(path=KEYWORDS_PATH):
    if os.path.exists(path):
        with open(path, "r", encoding="utf-8") as f:
            words = {line.strip().lower() for line in f if line.strip()}
            if words:
                return words
    return set(FALLBACK_KEYWORDS)


ALLOWED_WORDS = load_keywords()


def normalize_question(raw_text):
    # Take first line only and clean whitespace
    text = raw_text.strip().splitlines()[0].strip() if raw_text.strip() else ""
    if not text:
        return ""

    # Force to lower case
    text = text.lower()

    # Fix common spelling slips
    text = re.sub(r"\bglutt[eo]n\b", "gluten", text, flags=re.IGNORECASE)

    # Capitalize first character to match prepare_data.py's format_qa()
    text = text[0].upper() + text[1:]

    # Ensure trailing punctuation
    if text[-1] not in ("?", ".", "!"):
        text += "?"
    return text

def is_on_topic(text):
    words = set(re.findall(r"[a-z]+", text.lower()))
    # Only block cake/brownie/pie/etc. when it's not explicitly a cookie or Russian Tea Cake
    if (words & BLOCKED_TOPICS) and not (words & {"cookie", "cookies", "russian", "snowballs"}):
        return False
    matched = words & ALLOWED_WORDS
    return len(matched) >= 2 or bool(matched & STANDALONE_WORDS)

def ask_cookie_model(user_input, return_confidence=False):
    raw = user_input.strip()
    if not raw:
        return ("", 100.0) if return_confidence else ""

    # 1. Instant greeting check
    greeting_key = re.sub(r"[!?.,]+$", "", raw.lower()).strip()
    if greeting_key in GREETINGS:
        reply = GREETINGS[greeting_key]
        return (reply, 100.0) if return_confidence else reply

    # 2. Normalize question phrasing
    clean_q = normalize_question(raw)

    # 3. Topic guard (>= 2 unique keywords or standalone cookie word)
    if not is_on_topic(clean_q):
        reply = "I only know about baking cookies. Ask me for a cookie recipe!"
        return (reply, 100.0) if return_confidence else reply

    # 4. Run quantized llama2.c C binary
    prompt = f"Question: {clean_q} Answer:"
    cmd = [
        RUNQ_BIN,
        MODEL_PATH,
        "-z", TOKENIZER_PATH,
        "-t", "0.0",
        "-n", "384",
        "-i", prompt,
    ]

    result = subprocess.run(cmd, capture_output=True, text=True, check=False)

    if result.returncode != 0:
        raise RuntimeError(f"runq failed (exit {result.returncode}): {result.stderr.strip()}")

    # Parse confidence percentage from runq stderr (None if unmodified runq is used)
    conf_match = re.search(r"confidence:\s*(\d+(?:\.\d+)?)%", result.stderr, re.IGNORECASE)
    confidence = float(conf_match.group(1)) if conf_match else None

    # Clean output: strip echoed prompt, answer prefix, and EOS token
    output = result.stdout.strip()
    if output.startswith(prompt):
        output = output[len(prompt):]
    elif "Answer:" in output:
        output = output.split("Answer:", 1)[1]

    output = output.replace("</s>", "").strip()

    return (output, confidence) if return_confidence else output

def main():
    print("Cookie Assistant Ready! (Type 'exit' or 'quit' to stop)\n")
    while True:
        try:
            user_input = input("You: ").strip()
        except (EOFError, KeyboardInterrupt):
            print("\nGoodbye!")
            break

        if not user_input:
            continue
        if user_input.lower() in ("exit", "quit"):
            print("Happy baking!")
            break

        reply, confidence = ask_cookie_model(user_input, return_confidence=True)
        print(f"\nCookie Bot: {reply}")
        print(f"[Confidence: {confidence:.1f}%]\n")

if __name__ == "__main__":
    main()


