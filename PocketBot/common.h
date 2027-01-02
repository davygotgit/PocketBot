#ifndef COMMON_H
#define COMMON_H

//
// Error message
//
#define ERROR_SIZE BUFSIZ
char errorMessage [BUFSIZ];

//
// Sequence length in tokens (seq_len)
//
constexpr int SEQ_LEN = 384;

//
// Ideal number of on-topic keywords in user prompts
//
constexpr int OT_KEYWORDS = 2;
//
// Common screen dimensions for M5Stack Tab5
//
constexpr int SCREEN_W  = 1280;
constexpr int SCREEN_H  = 720;
constexpr int MARGINS   = 5;

//
// Header dimensions
//
constexpr int HEADER_X      = MARGINS;
constexpr int HEADER_Y      = 0;
constexpr int HEADER_TEXT_X = (MARGINS * 2);
constexpr int HEADER_H      = (SCREEN_H / 16);

//
// Input area
//
constexpr int INPUT_X       = 0;
constexpr int INPUT_Y       = ((SCREEN_H / 8) * 2); 
constexpr int INPUT_TEXT_X  = (MARGINS * 2);
constexpr int INPUT_H       = (SCREEN_H / 16);
constexpr int INPUT_ALLOWED = 128;

//
// Response
//
constexpr int RESP_X        = 0;
constexpr int RESP_Y        = 10;

//
// OSK configuration
//
constexpr int SYM_ROWS          = 4;
constexpr int SYM_COLS          = 10;

constexpr int ACTION_ROWS       = 1;
constexpr int ACTION_COLS       = 3;

constexpr int KEYB_H            = (SCREEN_H / 2);
constexpr int KEYB_W            = (SCREEN_W - (MARGINS * 2));
constexpr int KEYB_START_X      = MARGINS;
constexpr int KEYB_START_Y      = (SCREEN_H / 2);

constexpr int SYM_W             = (KEYB_W / SYM_COLS);
constexpr int SYM_H             = (KEYB_H / (SYM_ROWS + ACTION_ROWS));

constexpr int KEY_SPACING       = 8;
constexpr int KEY_RADIUS        = 8;

constexpr int DEL_KEY_INDEX     = 0;
constexpr int SPACE_KEY_INDEX   = 1;
constexpr int ENTER_KEY_INDEX   = 2;

constexpr int SPACE_KEY_W       = (KEYB_W / 2);
constexpr int DEL_ENTER_KEY_W   = (SPACE_KEY_W / 2);

//
// Color configuration
//
// Note:  Sometimes, the TFT_xxxx colors don't look quite right, so we define
//        explicit colors here
//

constexpr int SCREEN_BG_COLOR     = TFT_BLACK;
constexpr int ERROR_COLOR         = TFT_RED;

constexpr int HEADER_TEXT_COLOR   = TFT_LIGHTGREY;
constexpr int HEADER_BG_COLOR     = TFT_NAVY;
constexpr int HEADER_BORDER_COLOR = TFT_BLUE;

constexpr int INPUT_TEXT_COLOR    = TFT_WHITE;
constexpr int INPUT_BG_COLOR      = TFT_DARKGREEN;
constexpr int INPUT_BORDER_COLOR  = TFT_AQUAMARINE;
constexpr int INPUT_PROG_COLOR    = TFT_WHITE;
constexpr int INPUT_PROG_BG_COLOR = TFT_BLACK;

constexpr int KEYB_TEXT_COLOR     = TFT_WHITE;
constexpr int KEYB_BG_COLOR       = TFT_DARKGREY;
constexpr int KEYB_BORDER_COLOR   = TFT_LIGHTGREY;
constexpr int KEYB_ACTIVE_COLOR   = TFT_GREEN;

//
// Function prototypes
//
void reportError (void);
void loopForever (void);
#endif  // COMMON_H