# PocketBot
Running an offline chatbot on an M5Stack Tab5.

# Overview
I am not an AI expert, and I am slowly working my way through this subject. After researching chatbots and getting a few running on PCs and SBC's (Orange Pi 5 and Radxa Dragon Q6A), I wanted to explore training a small chatbot from scratch for a microcontroller - and do some AI assisted coding along the way. I created a small AI chatbot that can answer questions about baking cookies.

# Quick Start
To run the project you need:
1. A PC running Windows, Linux or macOS.
2. The Arduino IDE.
3. An M5Stack Tab5.
4. A USB-A to USB-C cable to connect the PC to the Tab5.

To install and run the project:
1. Follow the instructions at https://docs.m5stack.com/en/arduino/m5tab5/program to install the Arduino IDE and prepare the environment. Here's a quick video showing how to flash the [![Tab5](https://youtu.be/O-susQoSzBw)](https://youtu.be/O-susQoSzBw).
2. Format an SDCard (8GB will be big enough) with FAT32.
3. Clone this repository or download it as a ZIP file. This will create a PocketBot directory in the current working directory.
4. Copy the following files, from the PocketBot directory to the SDCard:

    | File |
    | :---- |
    | images/SPLASH.JPG |
    | text/KEYWORDS.TXT |
    | model/TOKENS.BIN |
    | model/MODEOQ80.BIN |

4. Insert the SDCard into the Tab5.
5. Start the Arduino IDE and load the PocketBot.ino Sketch from the PocketBot/PocketBot subdirectory.
6. Build and flash the Sketch the to Tab5.
7. Press the power button on the Tab5 once to restart the device.
8. Start asking questions about baking cookies like "What cookies do you know how to make?" or "How do I make oatmeal raisin cookies?".

# Background
In early 2023, I came across nanoGPT (https://github.com/karpathy/nanogpt) which could create Shakespeare like language. I just checked this link (December 2026) and it suggests using https://github.com/karpathy/nanochat instead. My employer (a legacy mainframe manufacturer), at the time, was putting a lot of work into AI and chatbots. We were all tasked with finding use cases for AI in our organization. I ran nanoGPT to see what it could do. It worked as advertised.

The nanoGPT page has a section about reproducing GPT2 and fine-tuning a model. I ran the GPT2 training and then I naively took one of our programming manuals (ALGOL-68 to be exact) and ran through the fine-tuning instructions. The results were pretty bad. Asking a chatbot running this model to describe a particular ALGOL statement, output a sequence of formatting characters like "-", "|" etc. which I had not removed from tables with the manual sections. Even after cleaning up the text, results were not great.

If you have never trained a model before, data quality is by far the most important aspect of the process. Garbage in, garbage out, as they say.

Since then, I have been researching local LLMs using PC's, Orange Pi 5 and Radxa Dragon Q6A boards. I ran a number of experiments with Qwen3.8-27B and SmolLM2-135M-Instruct. I either used the models directly or fine-tuned with domain specific information, and the results were quite good.

I decided I would like try training my own model from scratch, and to deploy the model on a microcontroller. Part challenge and part education for myself. I discovered the following projects:

&emsp; https://github.com/slvDev/esp32-ai \
&emsp; https://github.com/therezor/cardputer-ai \
&emsp; https://github.com/doryiii/esp32-llm \
&emsp; https://github.com/wladimiravila/esp32s3-distributed-ai \
&emsp; https://github.com/cyfrit/p-for-llm \
&emsp; https://github.com/jake-g/micro-llm

There are probably more. Most of these projects are for ESP32 S3 boards, and use some pretty ingenious methods to host the chatbot. Some split the model between flash and memory, and some use multiple ESP32 S3 devices. 

I wanted to see if I could create a small project for the ESP32-P4 as this has dual 400MHz RISC-V processors, 768KB SRAM and 32MB PSRAM. I landed on using an M5Stack Tab5 for the project has this has a good touch screen (1280 x 720 resolution) and an SDCard reader. The RISC-V processor in the M5Stack Tab5 is limited to 360MHz, but this is still pretty good when compared to other microcontrollers.

I decided to build a chatbot that could answer questions about baking cookies, as I thought this was a narrow enough subject. The chatbot only supports single turn chat, but that seemed like a good starting point to see what was possible.

# The Project
The M5Stack Tab5 is shown below:

<img width="50%" height="50%" alt="tab5" src="https://github.com/user-attachments/assets/19721936-b698-4bd7-97d3-9b7e8fd63d0d" />

<br>The project has a boot screen:

<img width="50%" height="50%" alt="splash" src="https://github.com/user-attachments/assets/f646394b-e061-4808-abd5-27ffa0c34bcb" />


<br>The interface to the chatbot is shown below:

<img width="50%" height="50%" alt="project" src="https://github.com/user-attachments/assets/fcbb3731-8f32-46f6-93f6-dee28647fd49" />


<br>The chatbot has a status line, user input and on screen keyboard. The Tab5 has an optional keyboard:


<img width="50%" height="50%" alt="tab5keyb" src="https://github.com/user-attachments/assets/898a54ec-b1a8-4541-bb9a-5a6d4246b2d8" />


<br>However, the keyboard attachment hides the SDCard slot and feels a bit awkward to use. Here's an example of an on-topic question:

<img width="50%" height="50%" alt="goodq" src="https://github.com/user-attachments/assets/c670090a-5998-4851-a854-053322fa797e" />

<br>Here's an example of an off-topic question:

<img width="50%" height="50%" alt="otq" src="https://github.com/user-attachments/assets/f2af5f44-9c18-4cfd-b6a2-e3c842ad20bf" />


<br>Here's a quick [![project video](https://youtu.be/93aZ01z5-vw)](https://youtu.be/93aZ01z5-vw).

The project is not perfect, and the model can get confused. The training pipeline creates a keywords.txt file which is copied to an SDCard along with a splash screen graphic, the model and tokens. The keywords are used to validate whether a question is on-topic. Here's an example of a question that passes keyword validation, but gives the wrong answer:

<img width="50%" height="50%" alt="confused" src="https://github.com/user-attachments/assets/9791fdbd-4d87-4a29-b1f6-59dfc2b8dfda" />

<br>The chatbot has some upfront processing to try and filter greetings and questions that might be off-topic.

# Project Details

When I decided to create a chatbot of my own, most of the research I did pushed me to fine-tune against one of the larger models like Qwen3.8-27B. The rationale behind this was due to the model already having a good grasp of language and would accommodate domain specific information. This is fine if you have a system with 32GB RAM. I knew I wanted to run the chatbot on a system with 32MB RAM, so this was a non-starter.

There are smaller models like SmolLM2-135M-Instruct, but that needs ~140MB RAM. That's much better, but still too big for the target platform. I could attempt, as some projects have done, to split the model between multiple controllers, but this option added a lot of complexity to the infrastructure.

There is a project called Colibri (https://github.com/JustVugg/colibri) which can stream parts of a model from storage. There might be a way to streamline Colibri, but it needs ~8GB RAM.

Note that the model sizes quoted here have already been quantized to Q8_0 (8-bit values), which saves a considerable amount of space. While researching this project, I evaluated some chatbots that used SmolLM2-135M without quantization (32-bit floating point), quantized to Q8_0 and then Q4 (4-bit values). Although the Q4 model worked, it did not work as well as the full 32-bit float or Q8_0 models.

In order to use a an ESP32-P4 microcontroller, I needed a model that would fit comfortably in 32MB PSRAM. I decided training a model from scratch without any fine-tuning would be the best approach. Initially, I started with a classic ChatML format where there is a system, user and assistant prompt (JSON format):

	[
		"messages":
		{
  			{"role": "system", "content": "You are a concise and helpful assistant."},
  			{"role": "user", "content": "How are you?"},
  			{"role": "assistant", "content": "Doing well—what can I help with?"}
		}
	]

All questions need to be in this format, and require slight variations, so the training learns how to answer different forms of the question:

	[
		"messages":
		{
  			{"role": "system", "content": "You are a concise and helpful assistant."},
  			{"role": "user", "content": "How are you?"},
  			{"role": "assistant", "content": "Doing well—what can I help with?"}
		}
	],
	[
		"messages":
		{
  			{"role": "system", "content": "You are a concise and helpful assistant."},
  			{"role": "user", "content": "Good day! Are you well?"},
  			{"role": "assistant", "content": "Doing well—what can I help with?"}
		}
	]
	
To train this dataset, the JSON file has to be converted into a JSONL format:

	{"messages": [{"role": "system", "content": "You are a concise and helpful assistant."}, {"role": "user", "content": "How are you?"}, {"role": "assistant", "content": "Doing well—what can I help with?"}]}
	{"messages": [{"role": "system", "content": "You are a concise and helpful assistant."}, {"role": "user", "content": "Good day! Are you well?"}, {"role": "assistant", "content": "Doing well—what can I help with?"}]}

Each question now occupies one line. This format is a single-turn. A lot of chatbots are multi-turn. This means related questions are bundled together. Here's an example of a multi-turn ChatML (JSON format):

	[
  		{
    		"messages": [
      		{"role": "system", "content": "You are a helpful baking assistant."},
      		{"role": "user", "content": "How do I keep chocolate chip cookies chewy?"},
      		{"role": "assistant", "content": "Use more brown sugar than white sugar and pull them from the oven while the centers still look slightly underbaked."},
      		{"role": "user", "content": "What temperature should I bake them at?"},
      		{"role": "assistant", "content": "Bake at 350°F (175°C) for 9 to 11 minutes."}
    		]
  		},
  		{
    		"messages": [
      		{"role": "system", "content": "You are a helpful baking assistant."},
      		{"role": "user", "content": "Can I freeze cookie dough?"},
      		{"role": "assistant", "content": "Yes! Scoop the dough onto a tray, freeze until solid, then store in a zip-top bag for up to 3 months."},
      		{"role": "user", "content": "Do I need to thaw it before baking?"},
      		{"role": "assistant", "content": "No—bake straight from frozen and just add 1 to 2 extra minutes to the bake time."}
    		]
  		}
	]

Here's the JSONL version:

	{"messages": [{"role": "system", "content": "You are a helpful baking assistant."}, {"role": "user", "content": "How do I keep chocolate chip cookies chewy?"}, {"role": "assistant", "content": "Use more brown sugar than white sugar and pull them from the oven while the centers still look slightly underbaked."}, {"role": "user", "content": "What temperature should I bake them at?"}, {"role": "assistant", "content": "Bake at 350°F (175°C) for 9 to 11 minutes."}]}
	{"messages": [{"role": "system", "content": "You are a helpful baking assistant."}, {"role": "user", "content": "Can I freeze cookie dough?"}, {"role": "assistant", "content": "Yes! Scoop the dough onto a tray, freeze until solid, then store in a zip-top bag for up to 3 months."}, {"role": "user", "content": "Do I need to thaw it before baking?"}, {"role": "assistant", "content": "No—bake straight from frozen and just add 1 to 2 extra minutes to the bake time."}]}

I decided to stick with a single-turn chatbot as this made the task a little easier. I created a central JSON file (recipes.json) that holds information about cookies and how they were made. Here's a sample entry:

  {<br>
&emsp;"id": "classic-chocolate-chip",<br>
&emsp;"name": "Classic Chocolate Chip",<br>
&emsp;"weight": 6,<br>
&emsp;"tags": [ "chocolate chip cookies", "classic cookies", "baking", "dessert", "sweet", "homemade", "comfort food",<br>
&emsp;"drop cookies", "chewy", "crispy edges", "chocolate", "brown sugar", "vanilla", "easy recipe", "kid friendly",<br>
&emsp;"party food", "snack", "vegetarian", "american" ],<br>
&emsp;"default_yield_dozen": 2,<br>
&emsp;"oven_temp_f": 375,<br>
&emsp;"bake_time_minutes": { "min": 9, "max": 11 },<br>
&emsp;"allergens": [ "dairy", "eggs", "gluten", "soy" ],<br>
&emsp;"ingredients": [<br>
&emsp;&emsp;{ "name": "butter", "amount": 1, "unit": "cup", "notes": "unsalted, softened" },<br>
&emsp;&emsp;{ "name": "white sugar", "amount": 0.75, "unit": "cup", "notes": null },<br>
&emsp;&emsp;{ "name": "brown sugar", "amount": 0.75, "unit": "cup", "notes": "packed" },<br>
&emsp;&emsp;{ "name": "eggs", "amount": 2, "unit": null, "notes": "large" },<br>
&emsp;&emsp;{ "name": "vanilla extract", "amount": 2, "unit": "tsp", "notes": null },<br>
&emsp;&emsp;{ "name": "all-purpose flour", "amount": 2.25, "unit": "cup", "notes": null },<br>
&emsp;&emsp;{ "name": "baking soda", "amount": 1, "unit": "tsp", "notes": null },<br>
&emsp;&emsp;{ "name": "salt", "amount": 0.5, "unit": "tsp", "notes": null },<br>
&emsp;&emsp;{ "name": "chocolate chips", "amount": 2, "unit": "cup", "notes": null }<br>
&emsp;],<br>
&emsp;"steps": [<br>
&emsp;&emsp;"Cream butter and sugars until fluffy. Beat in eggs and vanilla.",<br>
&emsp;&emsp;"Whisk flour, baking soda, and salt; mix into wet ingredients.",<br>
&emsp;&emsp;"Fold in chocolate chips. Scoop onto a parchment-lined baking sheet.",<br>
&emsp;&emsp;"Bake 9-11 minutes until edges are golden."<br>
&emsp;],<br>
&emsp;"troubleshooting": [<br>
&emsp;&emsp;{<br>
&emsp;&emsp;"question": "Why did my cookies spread out super flat?",<br>
&emsp;&emsp;"answer": "Flat cookies usually happen when the butter was too warm or melted, or the baking sheet was still<br>
&emsp;&emsp;hot from a previous batch. Chill your dough for 30 minutes before baking and always use cool pans."<br>
&emsp;&emsp;}<br>
&emsp;],<br>
&emsp;"safety": [<br>
&emsp;{<br>
&emsp;&emsp;"hazard": "Heat",<br>
&emsp;&emsp;"guidance": "Ovens and baking sheets are hot. Wear oven mitts when handling baking sheets."<br>
&emsp;}<br>
&emsp;]<br>
  }<br>

The JSON file contains 59 cookie recipes. The following table explains the fields:

| Field | Description |
| :--- | :--- |
| id | An internal id for the cookie. |
| name | The official name of the cookie. | 
| weight | Controls the number of variations of the cookie recipe and steps used during training. This allows different forms of questions in the training data like "How do I make..." and "How do I bake...". This can help recipes with similar words in the title, for example, by boosting the frequency that the recipes appear in the training data. |
| tags | Metadata tags so users can ask questions like "recommend a chewy cookie". |
| default_yield_dozen	| How many cookies the recipe makes. |
| oven_temp_f	| The oven temperature required to bake the cookies. |
| bake_time_minutes | The range of baking times. |
| allergens	| Allergens in the cookies e.g. peanuts etc. |
| ingredients | A list of ingredients. |
| steps | The steps to make the cookies. |
| troubleshooting	| Tips on how to correct baking issues. There can be multiple tips. |
| safety | Safety tips. There can be multiple tips. |

This core JSON file allows some flexibility. It is processed through a Python script called prepare_data.py which creates a text file (train.txt) in the correct format, and with variations on questions that might be asked. There are some core questions like "How do I make..." and "How do I bake..." as well as ~150 other questions that are used randomly. The question variants are in a file called recipe_templates.txt, and here are a couple of examples:

	Bake a {cookie} please.
	Can you advise me how to bake a batch of {cookie}?

The {cookie} tag is replaced with the content of the name field in the recipes.json file. A mixture of upper and lower case names are used. Again, this strengthens and reinforces training. Here are a couple of examples:

	How do I bake Oatmeal Raisin cookies?
	How do I bake oatmeal raisin cookies?

I wanted to make sure the chatbot could only answer questions about cookies. There is a file called off_topic.txt that contains ~2860 off-topic questions like the following:

	Can cuttlefish see colors?
	Can dragonflies fly in every direction?

A percentage of these questions get mixed into the training data to teach the model what is on-topic and what is off-topic. Using text files for templates and off-topic questions allows additional versions to be added easily.

I tried the standard system|user|assistant format, but this did not work too well. After some additional search I settled on the following JSONL format:

	Question: I need to know any allergy safety tips for baking cookies? Answer: Safety tip: Ensure guests are aware these contain wheat, dairy, eggs, and soy (often found in chocolate chips). 
	===END===

This format is smaller and fits better with concise questions and answers. Each entry in the JSONL file has:

| Field | Description |
| :--- | :--- |
| Question: | The question being asked. |
| Answer: | The answer to the question. |
| ===END=== | A marker to indicate the question/answer boundary. |

Here's the entry for Classic Chocolate Chip cookies:

	Question: How do I make Classic Chocolate Chip? Answer: Here is the recipe for Classic Chocolate Chip Cookies (makes 2 dozen):
	Preheat oven to 375°F.

	Ingredients:
	- 1 cup butter (unsalted, softened)
	- 0.75 cup white sugar
	- 0.75 cup brown sugar (packed)
	- 2 eggs (large)
	- 2 tsp vanilla extract
	- 2.25 cup all-purpose flour
	- 1 tsp baking soda
	- 0.5 tsp salt
	- 2 cup chocolate chips
 
	Instructions:
	1. Cream butter and sugars until fluffy. Beat in eggs and vanilla.
	2. Whisk flour, baking soda, and salt; mix into wet ingredients.
	3. Fold in chocolate chips. Scoop onto a parchment-lined baking sheet.
	4. Bake 9-11 minutes until edges are golden.
    ===END===

Here's an example of an off-topic question:

	Question: How does Wi-Fi transmit data through the air? Answer: I only know about baking cookies. Ask me for a cookie recipe!
    ===END===

I tried to keep the answers as concise as possible. This is another aspect of trying to fit the model into the memory provided by an ESP32-P4. Each entry must fit into 384 (seq_len) tokens (250-300 words) as this saves ~1.5MB RAM over a seq_len length of 512. The current model uses ~28MB of PSRAM and adding another 1.5MB to that pushes the system uncomfortable close to the 31MB maximum. Although the ESP32-P4 has 32MB PSRAM, not all of it is available for user programs. Around 31.46MB is available for usage. The current model leaves ~3MB PSRAM available, once everything is loaded into memory.

Source data should also be spell checked, as typos will transfer to the trained model. I had a couple of places where "Allergy" had been typed as "Allgery". Running recipes.json through a spell check caught that mistake, and a few others.

# Training Pipeline
This project leverages Karpathy's llama2.c repository. This gave me a way to use a trusted training mechanism and utilities, like train.py and export.py. The model can be validated by using the runq.c utility, and runq.c can also be reused in the Arduino Sketch to provide inference on the Tab5. Here's an overview of the training pipeline:

| Step | Notes |
| :--- | :--- |
| prepare_data.py | Takes recipes.json, outputs cookie recommendations, recipes, baking steps, troubleshooting and safety tips, and off-topic questions into a file called train.txt in the correct format for consumption by train.py. |
| build_keywords.py | Reads recipes.json to create a list of valid keywords. This file in used by the Arduino sketch to detect off-topic questions without running the question through the model. |
| train_tokenizer.py | Creates a custom 2048 token vocabulary for the model. |
| pretokenize.py | Improves training performance by pre-tokenizing input that can then be streamed by train.py. |
| train.py | Trains the model. |
| export.py | Converts the trained model from 32-bit floating point (F32) to Q8_0 (8-bit quantized) which significantly reduces the size of the model to ~19MB. |

# How to Train the Model
Use the following instructions to install and configure the Arduino IDE for use with the M5Stack Tab5:

| |
| - |
| https://docs.m5stack.com/en/arduino/m5tab5/program |

Using your preferred method (command shell or other tool), download the PocketBot repository. An example using a command shell follows:

| |
| - |
| git clone https://github.com/davygotgit/PocketBot.git |

This will create a subdirectory, in the current working directory, called PocketBot.

Using your preferred method (command shell or other tool), download the llama2.c repository. An example using a command shell follows:

| |
| - |
| git clone https://github.com/karpathy/llama2.c.git |

All the following steps will be carried out in the llama2.c subdirectory:

| |
| - |
| cd llama2.c |

The runq.c file was modified to include a confidence percentage. This feature is optional, and can be added as follows:

| OS | Command | Notes |
| :--- | :--- | :--- |
| Windows | git apply changes.patch | If Git for Windows is installed |
| Linux/macOS | patch -p1 < ../PocketBot/patches/runq.patch |  Use runq.c as the file to patch when asked |

Build the run and runq utilities:

| |
| - |
| make run |

Modify model.py at line 263 from:

| |
| - |
| self.last_loss = F.cross_entropy(logits.view(-1, logits.size(-1)), targets.view(-1), ignore_index=-1) |

To:

| |
| - |
| self.last_loss = F.cross_entropy(logits.view(-1, logits.size(-1)), targets.view(-1), ignore_index=3) |

This prevents the padding token (PAD_ID = 3) from being included in weight and loss calculations. During the training pipeline, sequences are padded to the sequence length (seq_len) to prevent different question and answer from blocks leaking into one another.

Modify tinystories.py and modify:

| |
| - |
| DATA_CACHE_DIR = "data" |

To:

| |
| - |
| DATA_CACHE_DIR = "data/cookies" |

Make sure the subdirectory data/cookies/tok2048 exists:

| OS | Command |
| :--- | :--- |
| Windows | mkdir data\cookies\tok2048 |
| Linux/macOS | mkdir -p data/cookies/tok2048 |

From the PocketBot subdirectory, copy the json/recipes.json file, all the Python scripts in python/*.py, and text/*.txt files to the llama2.c subdirectory. Here's an example:

| OS | Command |
| :--- | :--- |
| Windows | copy ..\PocketBot\json\recipes.json .<br>copy ..\PocketBot\python\*.py .<br>copy ..\PocketBot\text\*.txt . |
|	Linux/macOS | cp ../PocketBot/json/recipes.json .<br>cp ../PocketBot/python/*.py .<br>cp ../PocketBot/text/*.txt . |

The first time, a Python virtual environment needs to be created, activated and requirements installed:

| OS | Command |
| :--- | :--- |
| Windows | python -m venv pocketbot<br>pocketbot\bin\activate.bat<br>pip install numpy pytest Requests sentencepiece torch tqdm wandb |
|	Linux/macOS | python -m venv pocketbot<br>source pocketbot/bin/activate<br>pip install numpy pytest Requests sentencepiece torch tqdm wandb |

After the initial install, only the virtual environment needs to be activated:

| OS | Command |
| :--- | :--- |
| Windows | pocketbot\bin\activate.bat |
| Linux/macOS |  source pocketbot/bin/activate |

Run the following python scripts to prepare and train the content of recipes.json:

| |
| - |
| python prepare_data.py |

Output will be similar to:

| |
| - |
| Loaded 150 recipe templates.<br>Loaded 2863 off-topic questions.<br>Loaded 51 hazard templates across 21 hazards.<br>Generated 18,297 focused Q&A examples in train.txt.<br>Generated 18,297 <br>Q&A examples in train.txt (positive: 15,326, refusals: 2,971 [16.2%]). |

Run:

| |
| - |
| python build_keywords.py |

Output will be similar to:

| |
| - |
| Wrote 452 sorted keywords to keywords.txt. |

Run:

| |
| - |
| python train_tokenizer.py |

Output will be several lines similar to:

| |
| - |
| I0000 00:00:1797822484.307236   40506 trainer_interface.cc:461] Adding meta_piece: <0xFF> |

Followed by:

| |
| - |
| I0000 00:00:1797822484.387296   40506 trainer_interface.cc:755] Saving model: cookie_tok.model<br>I0000 00:00:1797822484.387870   40506 trainer_interface.cc:767] Saving vocabs: <nr>cookie_tok.vocab<br>Successfully created cookie_tok.model and tokenizer.bin (vocab_size=2048). |

Run:

| |
| - |
| python pretokenize.py |

Output will be similar to:

| |
| - |
| Saved 16,467 aligned examples (6,323,328 tokens) to data/cookies/tok2048/train.bin (truncated: 223)<br>Saved 1,830 aligned examples (702,720 tokens) to data/cookies/tok2048/val.bin |

Ensure there are no errors before running the training script (CPU):

| |
| - |
| python train.py --init_from="scratch" --out_dir="out_cookies" --always_save_checkpoint=True --device="cpu" --compile=False --dtype="float32" --vocab_source="custom" --vocab_size=2048 --dim=512 --n_layers=6 --n_heads=8 --n_kv_heads=4 --multiple_of=32 --max_seq_len=384 --batch_size=8 --gradient_accumulation_steps=2 --learning_rate=4e-4 --dropout=0.0 --weight_decay=0.01 --max_iters=3600 --warmup_iters=100 --eval_interval=200 --eval_iters=20 |

If training on a CUDA based GPU use:

| OS | Option |
| :--- | :--- |
|	Windows | --device="cuda" --dtype="bfloat16" --compile=False |
| Linux | --device="cuda" --dtype="bfloat16" --compile=True |
| macOS with Apple Silicon | --device="mps" --dtype="float32" --compile=False |

Training time on an AMD Ryzen 3 PRO 7330U (4 cores/4 threads), 4.3GHz turbo (3.8GHz actual) and 64GB RAM is ~213 minutes (~3 hours 33 minutes).

At the end of training run the following Python script to quantize the model:

| OS | Option |
| :--- | :--- |
| python export.py cookie_q80.bin --version 2 --checkpoint out_cookies/ckpt.pt |

This takes the trained model from ~71MB to ~19MB. At the end of the training process, run the following Python script to validate the model:

| OS | Option |
| :--- | :--- |
| python check.py |

There is also a chat.py script that can be run to do some additional spot checks against the model.

The training process creates the following files:

| File | Description |
| :--- | :--- |
| keywords.txt	| On-topic baking keywords. |
| tokenizer.bin	| The custom tokenizer. |
| cookie_q80.bin |  The quantized model. |

Format an SDCard to FAT32 (8GB will be large enough). The SDCard should be formatted with the largest allocation unit possible (32K, 64K or 128K) as this helps performance:

| OS | Instructions |
| :--- | :--- |
| Windows | https://www.aomeitech.com/pa-tips/format-sd-card-to-fat32-windows-10-1503-ri.html |
| Linux | https://wiki.hacks.guide/wiki/Formatting_an_SD_card/Linux |
| macOS | https://wiki.hacks.guide/wiki/Formatting_an_SD_card/Mac |

Once the SDCard has been formatted, and recognized by the OS, the following files need to be copied to the root directory of the SDCard:

| Host | Location | SDCard Name |
| :--- | :--- | :--- |
| PocketBot/images/SPLASH.JPG | SPLASH.JPG |
| llama2.c/keywords.txt | KEYWORDS.TXT |
| llama2.c/tokenizer.bin | TOKENS.BIN |
| llama2.c/cookie_q80.bin | MODELQ80.BIN |

The strict 8.3 format name prevents the filename taking too much space in the FAT. However, at 4 files, this really does not impact space at all.

After copying, the root directory of the SDCard should contain the following files:

| |
| - |
| -rw-r--r-- 1 user user 3.4K Dec 15 14:50 KEYWORDS.TXT<br>-rw-r--r-- 1 user user  19M Dec 15 14:51 MODELQ80.BIN<br>-rw-r--r-- 1 user user 154K Dec 11 19:29 SPLASH.JPG<br>-rw-r--r-- 1 user user  26K Dec 15 14:50 TOKENS.BIN |

Eject the SDCard and insert it into the M5Stack Tab5. 

Start the Arduino IDE and open the PocketBot.ino Sketch in the PocketBot/PocketBot subdirectory. Flash the Sketch to the Tab5 and start asking questions. Depending on the question, the Tab5 can reach ~6.9 tokens/second.

# Model Information

Here's some information about the model:

| Parameter / Metric | Value | Notes |
| :--- | :--- | :--- |
| **Architecture** | Llama-2 Transformer | RMSNorm, RoPE, SwiGLU, Grouped-Query Attention (GQA) |
| **Total Parameters** | **`17.12M`** | ~`19.38 MB` quantized (`Q8_0`, `GS=64`) |
| **Embedding Dimension (`dim`)** | `512` | Shared token embedding & output classifier weights |
| **Transformer Layers (`n_layers`)** | `6` | Decoder blocks |
| **Query Attention Heads (`n_heads`)** | `8` | `head_size = 64` |
| **Key/Value Heads (`n_kv_heads`)** | `4` | 2:1 Grouped-Query Attention (cuts KV cache by 50%) |
| **FFN Hidden Dimension (`hidden_dim`)** | `1,376` | SwiGLU (`multiple_of = 32` for SIMD alignment) |
| **Context Length (`max_seq_len`)** | `384` tokens | Covers full recipes & 59-cookie 2-column menu |
| **Vocabulary Size (`vocab_size`)** | `2,048` tokens | Custom SentencePiece BPE (`unk=0`, `bos=1`, `eos=2`) |
| **Weight Quantization** | `Q8_0` (`GS=64`) | **`19.38 MB`** (`cookie_q80.bin`) in 16-byte aligned PSRAM |
| **KV Cache Precision** | Symmetric `int8` | **`1.25 MB`** in PSRAM (73.5% smaller than `float32`) |
| **Training Dataset** | `18,474` Q&A pairs | `16,626` train / `1,848` val (`16.1%` off-topic refusals) |
| **Training Hyperparameters** | `3,600` steps | Effective batch `16` (`8 × 2`), `lr = 4e-4`, `float32` |
| **Target Hardware** | M5Stack Tab5 | ESP32-P4 dual-core RISC-V @ 360 MHz, 32 MB PSRAM |
| **On-Device Inference Speed** | **`~6.9 tok/s`** | Dual-core ESP32-P4 128-bit PIE SIMD |

# Project Files
The project has the following file structure:

| File | Description |
| :--- | :--- |
| json/recipes.json	| A list of recipes and baking instructions in JSON format. This is the source material for the training phase. |
| text/recipe_templates.txt	| A list of questions in different formats. |
| text/off_topic.txt | A list of off-topic questions. |
| text/KEYWORDS.TXT | A list of on-topic keywords. |
| images/SPLASH.JPG	| A splash screen for the Sketch UI. |
| python/prepare_data.py | Reads the recipes.json file and creates train.txt which is used by train.py to train the model. The train.txt file is in the correct format with variations of each recipe, troubleshooting and safety tips and off-topic questions. |
| python/build_keywords.py | Reads recipes.json and creates a list of baking related keywords, sorts the keywords, and writes the results to keywords.txt. The keywords.txt is used by the PocketBot sketch to determine if a question is on-topic or off-topic. |
| python/train_tokenizer.py | This script reads train.txt and creates the custom tokens file tokenizer.bin which contains a 2048 token domain specific (cookie baking) vocabulary. |
| python/pretokenize.py	| This script reads train.txt and creates the files data/cookies/tok2048/train.bin and data/cookies/tok2048/val.bin which contain fixed binary arrays of token IDs. These files are used by train.py during training to improve performance. |
| python/check.py	| This script validates uses recipes.json to validate each cookie returns a valid recipe and instructions. The script also checks some recommendations, troubleshooting and safety tips. This gives an overall idea of the accuracy of the model. |
| python/truncated.py	| This script shows recipes that have been truncated. After running prepare_data.py, some recipes are slightly longer than 384 tokens, only by a couple of words. This script can be used to find the recipes and adjust wording to produce shorter entries. |
| python/chat.py | A script that works like an interactive chatbot. The script calls into runq to asks single questions and outputs the result. |
| python/validate_train_data.py | This script validates the contains of train.txt against recipes.json to make sure all recipes and steps are correct. This can be helpful when determining whether there is any mismatch between the source recipe and the recipe trained. |
| PocketBot/PocketBot.ino | This file contains the main sketch, with the UI and some modified llama2.c/runq.c code to load the model (transformer), tokens and generate an answer. |
| PocketBot/runq.hpp | This file contains most of the code from the llama2.c/runq.c utility. There are some minor changes to memory allocation functions. |
| PocketBot/runq-opt.hpp | This file contains optimized version of the matmul() function which splits processing between both ESP32-P4 cores and uses RISC-V PIE instructions to multiply the Q8_0 matrices. An optimized version of the forward() function uses precomputed values and a quantized KV cache. |
| PocketBot/common.h | This file contains common configuration values, mostly for the UI, for the sketch. |
| model/MODELQ80.bin | The completed trained model. |
| model/TOKENS.BIN | The custom tokenizer. |
| model/cookie_tok.vocab | The model's vocabulary. |
| model/cookie_tok.model | A binary file containing the mathematical model, rules and merge tables for the tokenizer. |

All python scripts were coded with an AI assistant, as were some optimizations for matmul() and forward() functions.

# What if I Want to Train a Different Domain?

The PocketBot framework could be used to train other domain specific models. The main items to consider are:

1. Create concise source material. Each question and answer should be kept under 384 tokens (250-300 words).
2. A different prepare_data.py script would have to created to read the new source material and create a train.txt file in the the correct format.
3. Use common anchor questions like "How do I..." and "How would I..." as well as variations on the questions, like "Is it possible to...", to widen the model.
4. Include off-topic questions so the model learns what is on-topic and what is not.
5. Use a domain relevant SPLASH.JPG for the boot screen.
6. Look into strengthening the PocketBot script to avoid sending greetings and off-topic questions through the model. It's much faster.
7. The ESP32-P4 should be able to support a 21M parameter model. The current example is ~17M parameters. However, keep an eye on PSRAM usage.


