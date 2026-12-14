/* Snake and Ladder - raylib (Ultimate Edition: Themed Home, Exit Screen, Error Screen, Sandbox Editor, BGM, Weather, Stats)
 *
 * Windows (MinGW):  gcc hello.c -o snake.exe -lraylib -lopengl32 -lgdi32 -lwinmm
 * Linux:            gcc hello.c -o snake -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
 *
 * Controls:
 * - Menu:    Click player slots to edit names / toggle Human vs CPU, click EXIT or press ESC
 * - Map:     LEFT/RIGHT, 1-5 or click, E = edit Sandbox map, ENTER/SPACE = start
 * - Sandbox: Click 2 squares (low->high = Ladder, high->low = Snake, click existing = delete)
 * - Game:    SPACE or click ROLL, TAB = 1x/2x speed, M = mute SFX, B = toggle BGM, ESC/P = pause, F9 = test error screen
 */
#include "raylib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

#define WINDOW_W     1920
#define WINDOW_H     1080
#define SCREEN_W     1280
#define SCREEN_H     720

#define MAX_PLAYERS  4
#define BOARD_SIZE   100
#define CELL         64
#define BOARD_X      20
#define BOARD_Y      20
#define NUM_MAPS     5
#define PANEL_X      (BOARD_X + 10 * CELL + 40)
#define MAX_PART     600
#define MAX_FLOATERS 24
#define LOG_LINES    3

/* ---------- data types ---------- */
struct Player {
    char name[24];
    int position;
    int turnStartPos;
    int rolls;
    int isAI;
    int skipNextTurn;
    int snakesBitten;
    int laddersClimbed;
    int longestLadder;
    int squaresTraveled;
};

typedef enum {
    STATE_MENU,
    STATE_HIGHSCORES,
    STATE_EXIT_CONFIRM,
    STATE_ERROR,
    STATE_MAP_SELECT,
    STATE_SANDBOX_EDIT,
    STATE_WAIT_ROLL,
    STATE_DICE_ROLLING,
    STATE_MOVING,
    STATE_HITSTOP,
    STATE_SLIDING,
    STATE_GAME_OVER
} GameState;

typedef enum {
    SPEC_NONE = 0,
    SPEC_BOOST,
    SPEC_FREEZE,
    SPEC_MIRAGE,
    SPEC_LUCKY
} SpecialType;

struct MapDef {
    const char *name;
    const char *desc;
    Color bg, tileA, tileB, grid;
    int nLadders;
    int ladders[12][2];
    int nSnakes;
    int snakes[12][2];
    SpecialType specType;
    int nSpecials;
    int specials[4];
};

struct MapDef maps[NUM_MAPS] = {
    {   "Classic", "Balanced & familiar.\nSpecial: Lucky Tiles (+3).",
        { 235, 245, 255, 255 }, { 245, 235, 200, 255 }, { 225, 210, 160, 255 }, { 150, 130, 90, 255 },
        11, { {2,38},{7,14},{8,31},{15,26},{21,42},{28,84},{36,44},{51,67},{71,91},{78,98},{87,94} },
        10, { {16,6},{46,25},{49,11},{62,19},{64,60},{74,53},{89,68},{92,88},{95,75},{99,80} },
        SPEC_LUCKY, 3, { 19, 43, 69 }
    },
    {   "Jungle", "Snakes everywhere!\nSpecial: Vine Boost (+2).",
        { 215, 238, 210, 255 }, { 200, 230, 170, 255 }, { 165, 205, 135, 255 }, { 75, 115, 65, 255 },
        8,  { {4,25},{9,31},{20,41},{33,54},{40,59},{52,73},{63,82},{71,90} },
        10, { {27,5},{35,8},{48,13},{56,22},{67,30},{77,44},{85,51},{93,60},{97,65},{99,58} },
        SPEC_BOOST, 3, { 14, 38, 61 }
    },
    {   "Ice Land", "Lots of ladders, fast pace.\nSpecial: Freeze Tiles (Skip).",
        { 218, 236, 252, 255 }, { 225, 242, 252, 255 }, { 185, 220, 240, 255 }, { 85, 135, 175, 255 },
        11, { {3,22},{5,27},{11,34},{17,38},{26,58},{32,51},{41,62},{49,69},{55,76},{66,87},{72,93} },
        5,  { {30,10},{59,23},{74,45},{88,67},{96,77} },
        SPEC_FREEZE, 3, { 24, 46, 79 }
    },
    {   "Desert", "Long ladders & snakes.\nSpecial: Mirage (+/- 3).",
        { 248, 230, 198, 255 }, { 250, 230, 180, 255 }, { 232, 200, 140, 255 }, { 160, 110, 60, 255 },
        7,  { {6,45},{14,35},{24,63},{38,79},{46,68},{57,88},{61,83} },
        8,  { {32,
