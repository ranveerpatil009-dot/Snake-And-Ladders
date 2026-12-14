/* Snake and Ladder - raylib (Complete Edition: Themed Home, Exit Screen, Error Screen, Sandbox Editor, BGM, Weather, Stats)
 *
 * Windows (MinGW):  gcc hello.c -o snake.exe -lraylib -lopengl32 -lgdi32 -lwinmm
 * Linux:            gcc hello.c -o snake -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
 *
 * Controls:
 * - Menu:    Click player slots to edit names / toggle Human vs CPU, click EXIT or press ESC
 * - Map:     LEFT/RIGHT, 1-5 or click, E = edit Sandbox map, ENTER/SPACE = start
 * - Sandbox: Click 2 squares (low->high = Ladder, high->low = Snake, click existing = delete)
 * - Game:    SPACE or click ROLL, TAB = 1x/2x speed, M = mute SFX, B = toggle BGM, ESC/P = pause
 */
#include "raylib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <time.h>

#define WINDOW_W     1280
#define WINDOW_H     720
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
#define MAX_CHARGES  2
#define REROLL_WINDOW 2.2f

/* ---------- data types ---------- */
struct Player {
    char name[24];
    int position;
    int turnStartPos;
    int rolls;
    int isAI;
    int skipNextTurn;
    int charges; /* Tactical charges for Reroll or Nudge (+/-1) */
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
    STATE_CONFIRM_ROLL,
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
        8,  { {32,4},{51,12},{66,28},{81,39},{91,53},{98,56},{94,72},{76,41} },
        SPEC_MIRAGE, 3, { 18, 42, 73 }
    },
    {   "Sandbox", "Custom Board Editor!\nClick squares to build your own.",
        { 232, 232, 248, 255 }, { 240, 240, 252, 255 }, { 212, 214, 238, 255 }, { 95, 100, 150, 255 },
        3,  { {5,26},{22,58},{44,85} },
        3,  { {34,12},{65,29},{93,48} },
        SPEC_LUCKY, 3, { 15, 50, 77 }
    }
};

/* ---------- global state ---------- */
int mapIndex = 0;
int board[BOARD_SIZE + 1];
int snakeIdAt[BOARD_SIZE + 1];
int sandboxFirstSq = -1;

struct Player players[MAX_PLAYERS];
int numPlayers = 2;
int cur = 0;
int consecutiveSixes = 0;
int editingNameIdx = -1;
GameState state = STATE_MENU;
GameState prevStateBeforeModal = STATE_MENU;
int shouldExitApp = 0;
int isPaused = 0;
float gameSpeed = 1.0f;

/* Error state data */
char errorCode[32] = "";
char errorTitle[64] = "";
char errorDetail[160] = "";
int  errorIsFatal = 0;

int   dice = 1, shownFace = 1, stepsLeft = 0;
float rollTimer = 0, faceTimer = 0, aiTimer = 0, hitStopTimer = 0, confirmTimer = 0;
int   stepFrom = 0, stepTo = 0;   float stepT = 0;
int   slideFrom = 0, slideTo = 0; float slideT = 0;
int   slidingSnakeId = -1;

float dicePop = 0, winnerT = 0, confT = 0, mapFade = 0, shakeTimer = 0;
float dispBar[MAX_PLAYERS];
float gTime = 0;
Vector2 gMouse = { 0, 0 };

char turnLogs[LOG_LINES][96];
Color logColors[LOG_LINES];

Color playerColors[MAX_PLAYERS] = {
    { 220, 45, 55, 255 },
    { 35, 110, 220, 255 },
    { 30, 155, 75, 255 },
    { 235, 135, 20, 255 }
};

Rectangle rollBtn       = { PANEL_X + 145.0f, 166.0f, 175.0f, 54.0f };
Rectangle rerollBtn     = { PANEL_X + 145.0f, 228.0f, 85.0f,  40.0f };
Rectangle nudgeMinusBtn = { PANEL_X + 236.0f, 228.0f, 40.0f,  40.0f };
Rectangle nudgePlusBtn  = { PANEL_X + 280.0f, 228.0f, 40.0f,  40.0f };
Rectangle speedBtn      = { PANEL_X + 334.0f, 166.0f, 90.0f,  48.0f };
Rectangle muteBtn       = { PANEL_X + 430.0f, 166.0f, 90.0f,  48.0f };
Rectangle bgmBtn        = { PANEL_X + 334.0f, 220.0f, 90.0f,  48.0f };
Rectangle pauseBtn      = { PANEL_X + 430.0f, 220.0f, 90.0f,  48.0f };
Rectangle mapStartBtn   = { PANEL_X + 176.0f, 572.0f, 344.0f, 54.0f };
Rectangle mapBackBtn    = { PANEL_X,          572.0f, 160.0f, 54.0f };
Rectangle playAgainBtn  = { SCREEN_W / 2.0f - 220.0f, SCREEN_H / 2.0f + 140.0f, 205.0f, 52.0f };
Rectangle winnerMenuBtn = { SCREEN_W / 2.0f + 15.0f,  SCREEN_H / 2.0f + 140.0f, 205.0f, 52.0f };

/* ---------- procedural audio + 8-bar chiptune BGM ---------- */
Sound sndClick, sndTick, sndHop, sndLadder, sndSnake, sndSpecial, sndWin;
Sound bgmLoop;
int audioReady = 0, isMuted = 0, isBgmMuted = 0;

void playSfx(Sound s)
{
    if (audioReady && !isMuted) PlaySound(s);
}

void triggerError(const char *code, const char *title, const char *detail, int fatal)
{
    FILE *fp = fopen("error_log.txt", "a");
    if (fp)
    {
        fprintf(fp, "[%s] %s: %s\n", code, title, detail);
        fclose(fp);
    }
    snprintf(errorCode, sizeof(errorCode), "%s", code);
    snprintf(errorTitle, sizeof(errorTitle), "%s", title);
    snprintf(errorDetail, sizeof(errorDetail), "%s", detail);
    errorIsFatal = fatal;
    if (state != STATE_ERROR)
        prevStateBeforeModal = state;
    state = STATE_ERROR;
    playSfx(sndSnake);
}

Sound makeSynthSound(float freqStart, float freqEnd, float duration, int isNoise, float vol)
{
    int sampleRate = 22050;
    int frameCount = (int)(sampleRate * duration);
    short *data = (short *)malloc(frameCount * sizeof(short));
    float phase = 0.0f;
    int i;
    for (i = 0; i < frameCount; i++)
    {
        float t = (float)i / frameCount;
        float env = (1.0f - t) * (t < 0.05f ? (t / 0.05f) : 1.0f);
        float f = freqStart + (freqEnd - freqStart) * t;
        float sample = 0.0f;
        if (isNoise)
            sample = ((float)rand() / RAND_MAX) * 2.0f - 1.0f;
        else
        {
            phase += 2.0f * PI * f / sampleRate;
            sample = sinf(phase) * 0.7f + sinf(phase * 2.0f) * 0.3f;
        }
        data[i] = (short)(sample * env * vol * 32767.0f);
    }
    Wave w = { (unsigned int)frameCount, (unsigned int)sampleRate, 16, 1, data };
    Sound s = LoadSoundFromWave(w);
    free(data);
    return s;
}

Sound makeWoodClackSound(void)
{
    int sampleRate = 22050;
    float duration = 0.048f;
    int frameCount = (int)(sampleRate * duration);
    short *data = (short *)malloc(frameCount * sizeof(short));
    float p1 = 0.0f, p2 = 0.0f;
    int i;
    for (i = 0; i < frameCount; i++)
    {
        float t = (float)i / frameCount;
        float attack = (t < 0.06f) ? (t / 0.06f) : 1.0f;
        float decay = expf(-t * 14.0f);
        float f1 = 360.0f - 90.0f * t;
        float f2 = 790.0f - 180.0f * t;
        p1 += 2.0f * PI * f1 / sampleRate;
        p2 += 2.0f * PI * f2 / sampleRate;
        float sample = (sinf(p1) * 0.72f + sinf(p2) * 0.28f) * attack * decay;
        data[i] = (short)(sample * 0.28f * 32767.0f);
    }
    Wave w = { (unsigned int)frameCount, (unsigned int)sampleRate, 16, 1, data };
    Sound s = LoadSoundFromWave(w);
    free(data);
    return s;
}

Sound makeChiptuneLoop(void)
{
    static const float melody[32] = {
        523.25f, 659.25f, 783.99f, 659.25f,  587.33f, 698.46f, 880.00f, 698.46f,
        659.25f, 783.99f, 1046.5f, 783.99f,  587.33f, 659.25f, 523.25f, 0.0f,
        440.00f, 523.25f, 659.25f, 523.25f,  392.00f, 493.88f, 587.33f, 493.88f,
        440.00f, 523.25f, 587.33f, 659.25f,  523.25f, 392.00f, 523.25f, 0.0f
    };
    static const float bass[32] = {
        130.81f, 0.0f, 196.00f, 0.0f,  146.83f, 0.0f, 220.00f, 0.0f,
        164.81f, 0.0f, 246.94f, 0.0f,  146.83f, 0.0f, 196.00f, 0.0f,
        110.00f, 0.0f, 164.81f, 0.0f,  98.00f,  0.0f, 146.83f, 0.0f,
        110.00f, 0.0f, 146.83f, 0.0f,  130.81f, 0.0f, 130.81f, 0.0f
    };
    int sampleRate = 22050;
    float noteDur = 0.26f;
    int noteSamples = (int)(sampleRate * noteDur);
    int totalSamples = noteSamples * 32;
    short *data = (short *)malloc(totalSamples * sizeof(short));
    float pMel = 0.0f, pBass = 0.0f;
    float curBass = 130.81f;
    int n, s;

    for (n = 0; n < 32; n++)
    {
        float fm = melody[n];
        if (bass[n] > 0.0f) curBass = bass[n];
        for (s = 0; s < noteSamples; s++)
        {
            float t = (float)s / noteSamples;
            float envM = (fm > 0.0f) ? ((t < 0.06f ? t / 0.06f : 1.0f) * expf(-t * 2.4f)) : 0.0f;
            float envB = expf(-t * 1.4f);
            float triM, triB, mix;

            if (fm > 0.0f) pMel += fm / sampleRate;
            pBass += curBass / sampleRate;
            if (pMel > 1.0f) pMel -= 1.0f;
            if (pBass > 1.0f) pBass -= 1.0f;

            triM = 4.0f * fabsf(pMel - 0.5f) - 1.0f;
            triB = 4.0f * fabsf(pBass - 0.5f) - 1.0f;
            mix = (triM * envM * 0.26f) + (triB * envB * 0.22f);
            if (mix > 1.0f) mix = 1.0f;
            if (mix < -1.0f) mix = -1.0f;
            data[n * noteSamples + s] = (short)(mix * 32767.0f);
        }
    }
    Wave w = { (unsigned int)totalSamples, (unsigned int)sampleRate, 16, 1, data };
    Sound snd = LoadSoundFromWave(w);
    free(data);
    return snd;
}

void initProceduralAudio(void)
{
    InitAudioDevice();
    if (IsAudioDeviceReady())
    {
        sndClick   = makeSynthSound(520.0f, 780.0f, 0.07f, 0, 0.35f);
        sndTick    = makeWoodClackSound();
        sndHop     = makeSynthSound(420.0f, 640.0f, 0.09f, 0, 0.30f);
        sndLadder  = makeSynthSound(330.0f, 990.0f, 0.55f, 0, 0.40f);
        sndSnake   = makeSynthSound(680.0f, 140.0f, 0.65f, 0, 0.45f);
        sndSpecial = makeSynthSound(600.0f, 1200.0f, 0.30f, 0, 0.35f);
        sndWin     = makeSynthSound(440.0f, 880.0f, 0.90f, 0, 0.50f);
        bgmLoop    = makeChiptuneLoop();
        audioReady = 1;
        SetSoundVolume(bgmLoop, 1.0f);
        PlaySound(bgmLoop);
    }
    else
    {
        triggerError("ERR_AUDIO_INIT", "Audio Device Unavailable",
                     "Could not initialize sound hardware. The game will continue in silent mode.", 0);
    }
}

void unloadProceduralAudio(void)
{
    if (!audioReady) return;
    UnloadSound(sndClick);
    UnloadSound(sndTick);
    UnloadSound(sndHop);
    UnloadSound(sndLadder);
    UnloadSound(sndSnake);
    UnloadSound(sndSpecial);
    UnloadSound(sndWin);
    UnloadSound(bgmLoop);
    CloseAudioDevice();
}

/* ---------- helpers: font, easing, random ---------- */
Font gFont;
int  gHasFont = 0;

void loadGameFont(void)
{
    const char *paths[] = {
        "font.ttf", "assets/font.ttf",
        "C:/Windows/Fonts/segoeuib.ttf", "C:/Windows/Fonts/arialbd.ttf", "C:/Windows/Fonts/arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
        "/System/Library/Fonts/Supplemental/Arial Bold.ttf"
    };
    int i, n = (int)(sizeof(paths) / sizeof(paths[0]));
    for (i = 0; i < n; i++)
    {
        if (FileExists(paths[i]))
        {
            gFont = LoadFontEx(paths[i], 48, NULL, 0);
            if (gFont.texture.id > 0)
            {
                GenTextureMipmaps(&gFont.texture);
                SetTextureFilter(gFont.texture, TEXTURE_FILTER_TRILINEAR);
                gHasFont = 1;
                return;
            }
        }
    }
}

void txt(const char *s, float x, float y, float size, Color c)
{
    if (gHasFont) DrawTextEx(gFont, s, (Vector2){ x, y }, size, size / 16.0f, c);
    else          DrawText(s, (int)x, (int)y, (int)size, c);
}
float txtW(const char *s, float size)
{
    if (gHasFont) return MeasureTextEx(gFont, s, size, size / 16.0f).x;
    return (float)MeasureText(s, (int)size);
}
void txtC(const char *s, float cx, float y, float size, Color c)
{
    txt(s, cx - txtW(s, size) / 2.0f, y, size, c);
}

float easeInOut(float t) { if (t < 0) t = 0; if (t > 1) t = 1; return t * t * (3.0f - 2.0f * t); }
float easeOutBack(float t)
{
    float c1 = 1.70158f, c3 = c1 + 1.0f;
    if (t < 0) t = 0; if (t > 1) t = 1;
    return 1.0f + c3 * powf(t - 1.0f, 3.0f) + c1 * powf(t - 1.0f, 2.0f);
}
float frand(float a, float b) { return a + (b - a) * ((float)GetRandomValue(0, 10000) / 10000.0f); }
Vector2 lerpV(Vector2 a, Vector2 b, float t) { return (Vector2){ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t }; }

/* ---------- logging & floating callouts ---------- */
void pushLog(const char *msg, Color col)
{
    int i;
    for (i = LOG_LINES - 1; i > 0; i--)
    {
        strcpy(turnLogs[i], turnLogs[i - 1]);
        logColors[i] = logColors[i - 1];
    }
    snprintf(turnLogs[0], sizeof(turnLogs[0]), "%s", msg);
    logColors[0] = col;
}

typedef struct {
    char text[32];
    Vector2 pos;
    float life, maxLife;
    Color color;
    int active;
} Floater;

Floater floaters[MAX_FLOATERS];

void spawnFloater(Vector2 pos, const char *text, Color col)
{
    int i;
    for (i = 0; i < MAX_FLOATERS; i++)
    {
        if (!floaters[i].active)
        {
            snprintf(floaters[i].text, sizeof(floaters[i].text), "%s", text);
            floaters[i].pos = pos;
            floaters[i].life = 1.25f;
            floaters[i].maxLife = 1.25f;
            floaters[i].color = col;
            floaters[i].active = 1;
            return;
        }
    }
}

void updateFloaters(float dt)
{
    int i;
    for (i = 0; i < MAX_FLOATERS; i++)
    {
        if (!floaters[i].active) continue;
        floaters[i].life -= dt;
        floaters[i].pos.y -= 36.0f * dt;
        if (floaters[i].life <= 0) floaters[i].active = 0;
    }
}

void drawFloaters(void)
{
    int i;
    for (i = 0; i < MAX_FLOATERS; i++)
    {
        float a;
        if (!floaters[i].active) continue;
        a = floaters[i].life / floaters[i].maxLife;
        txtC(floaters[i].text, floaters[i].pos.x + 1, floaters[i].pos.y + 1, 22, Fade(BLACK, a * 0.8f));
        txtC(floaters[i].text, floaters[i].pos.x, floaters[i].pos.y, 22, Fade(floaters[i].color, a));
    }
}

/* ---------- particles ---------- */
typedef struct {
    Vector2 pos, vel;
    float life, maxLife, size, rot, rotSpeed;
    Color color;
    int active, kind;
} Particle;

Particle parts[MAX_PART];

void spawnParticle(Vector2 pos, Vector2 vel, float life, float size, Color c, int kind)
{
    int i;
    for (i = 0; i < MAX_PART; i++)
    {
        if (!parts[i].active)
        {
            parts[i] = (Particle){ pos, vel, life, life, size, frand(0, 360), frand(-400, 400), c, 1, kind };
            return;
        }
    }
}

void burst(Vector2 c, int n, Color col, float speed)
{
    int i;
    for (i = 0; i < n; i++)
    {
        float a = frand(0, 2 * PI), sp = frand(speed * 0.3f, speed);
        spawnParticle(c, (Vector2){ cosf(a) * sp, sinf(a) * sp - speed * 0.3f }, frand(0.5f, 1.1f), frand(2, 5), col, 0);
    }
}

void confettiPiece(void)
{
    static const Color cols[7] = { RED, ORANGE, GOLD, GREEN, SKYBLUE, PURPLE, PINK };
    spawnParticle((Vector2){ frand(0, SCREEN_W), -10 }, (Vector2){ frand(-60, 60), frand(80, 200) },
                  3.5f, frand(4, 7), cols[GetRandomValue(0, 6)], 1);
}

void updateParticles(float dt)
{
    int i;
    for (i = 0; i < MAX_PART; i++)
    {
        Particle *p = &parts[i];
        if (!p->active) continue;
        p->life -= dt;
        if (p->life <= 0) { p->active = 0; continue; }
        p->vel.y += (p->kind == 1 ? 120.0f : 420.0f) * dt;
        if (p->kind == 1 && p->vel.y > 220.0f) p->vel.y = 220.0f;
        p->vel.x *= 0.99f;
        p->pos.x += p->vel.x * dt;
        p->pos.y += p->vel.y * dt;
        p->rot += p->rotSpeed * dt;
    }
}

void drawParticles(void)
{
    int i;
    for (i = 0; i < MAX_PART; i++)
    {
        Particle *p = &parts[i];
        float a;
        if (!p->active) continue;
        a = p->life / p->maxLife;
        if (p->kind == 1)
            DrawRectanglePro((Rectangle){ p->pos.x, p->pos.y, p->size * 2, p->size }, (Vector2){ p->size, p->size / 2 },
                             p->rot, Fade(p->color, a > 1 ? 1 : a));
        else
            DrawCircleV(p->pos, p->size * a + 1.0f, Fade(p->color, a));
    }
}

/* ---------- validation & game logic ---------- */
int isStringBlank(const char *s)
{
    int i;
    for (i = 0; s[i] != '\0'; i++)
    {
        if (!isspace((unsigned char)s[i])) return 0;
    }
    return 1;
}

int validatePlayersBeforeStart(void)
{
    int i, j;
    if (numPlayers < 2 || numPlayers > MAX_PLAYERS)
    {
        triggerError("ERR_PLAYER_COUNT", "Invalid Player Count",
                     "Player count must be between 2 and 4 players.", 0);
        return 0;
    }
    for (i = 0; i < numPlayers; i++)
    {
        if (isStringBlank(players[i].name))
        {
            editingNameIdx = i;
            triggerError("ERR_EMPTY_NAME", "Missing Player Name",
                         TextFormat("Player %d has no name! Please click their name box and enter a name.", i + 1), 0);
            return 0;
        }
    }
    for (i = 0; i < numPlayers; i++)
    {
        for (j = i + 1; j < numPlayers; j++)
        {
            if (strcmp(players[i].name, players[j].name) == 0)
            {
                editingNameIdx = j;
                triggerError("ERR_DUPLICATE_NAME", "Duplicate Player Names",
                             TextFormat("Player %d and Player %d cannot both be named \"%s\".", i + 1, j + 1, players[i].name), 0);
                return 0;
            }
        }
    }
    return 1;
}

void initDefaultPlayers(void)
{
    int i;
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        snprintf(players[i].name, sizeof(players[i].name), "Player %d", i + 1);
        players[i].isAI = (i == 1) ? 1 : 0;
        players[i].position = 0;
        players[i].turnStartPos = 0;
        players[i].rolls = 0;
        players[i].skipNextTurn = 0;
        players[i].charges = MAX_CHARGES;
        players[i].snakesBitten = 0;
        players[i].laddersClimbed = 0;
        players[i].longestLadder = 0;
        players[i].squaresTraveled = 0;
    }
}

void loadMap(int m)
{
    int i;
    if (m < 0 || m >= NUM_MAPS)
    {
        triggerError("ERR_MAP_INDEX", "Invalid Map Selected",
                     "Requested map index is out of range. Resetting to Classic.", 0);
        m = 0;
    }
    mapIndex = m;
    mapFade = 1.0f;
    for (i = 0; i <= BOARD_SIZE; i++) { board[i] = i; snakeIdAt[i] = -1; }
    for (i = 0; i < maps[m].nLadders; i++)
    {
        int a = maps[m].ladders[i][0], b = maps[m].ladders[i][1];
        if (a <= 1 || b >= BOARD_SIZE || a >= b)
        {
            triggerError("ERR_INVALID_BOARD", "Corrupt Ladder Data",
                         "A ladder had invalid start/end coordinates on the board.", 0);
            continue;
        }
        board[a] = b;
    }
    for (i = 0; i < maps[m].nSnakes; i++)
    {
        int head = maps[m].snakes[i][0], tail = maps[m].snakes[i][1];
        if (head <= 1 || head >= BOARD_SIZE || tail < 1 || tail >= head)
        {
            triggerError("ERR_INVALID_BOARD", "Corrupt Snake Data",
                         "A snake had invalid head/tail coordinates on the board.", 0);
            continue;
        }
        board[head] = tail;
        snakeIdAt[head] = i;
    }
}

int rollDice(void) { return (rand() % 6) + 1; }

void saveWinner(struct Player p)
{
    FILE *fp = fopen("winners.txt", "a");
    if (fp == NULL)
    {
        triggerError("ERR_FILE_WRITE", "Could Not Save Score",
                     "Unable to write to winners.txt. Check folder write permissions.", 0);
        return;
    }
    fprintf(fp, "%s (%s) | %d rolls | %s\n", p.name, p.isAI ? "CPU" : "Human", p.rolls, maps[mapIndex].name);
    fclose(fp);
}

void resetGame(void)
{
    int i;
    for (i = 0; i < numPlayers; i++)
    {
        players[i].position = 0;
        players[i].turnStartPos = 0;
        players[i].rolls = 0;
        players[i].skipNextTurn = 0;
        players[i].charges = MAX_CHARGES;
        players[i].snakesBitten = 0;
        players[i].laddersClimbed = 0;
        players[i].longestLadder = 0;
        players[i].squaresTraveled = 0;
        dispBar[i] = 0;
    }
    for (i = 0; i < LOG_LINES; i++) { turnLogs[i][0] = '\0'; logColors[i] = DARKGRAY; }
    cur = 0;
    consecutiveSixes = 0;
    aiTimer = 0.6f;
    players[cur].turnStartPos = 0;
    pushLog(TextFormat("%s starts! Roll the dice.", players[cur].name), playerColors[cur]);
}

void advanceToNextPlayer(void)
{
    char buf[96];
    consecutiveSixes = 0;
    cur = (cur + 1) % numPlayers;

    if (players[cur].skipNextTurn)
    {
        players[cur].skipNextTurn = 0;
        snprintf(buf, sizeof(buf), "%s is FROZEN and skips turn!", players[cur].name);
        pushLog(buf, SKYBLUE);
        cur = (cur + 1) % numPlayers;
    }

    players[cur].turnStartPos = players[cur].position;
    state = STATE_WAIT_ROLL;
    aiTimer = 0.65f;
    snprintf(buf, sizeof(buf), "%s's turn%s", players[cur].name, players[cur].isAI ? " (CPU)" : "");
    pushLog(buf, playerColors[cur]);
}

/* ---------- geometry & snake curve evaluation ---------- */
Vector2 squareToXY(int square)
{
    int idx = square - 1, row = idx / 10, col = idx % 10;
    if (row % 2 == 1) col = 9 - col;
    return (Vector2){ (float)(BOARD_X + col * CELL), (float)(BOARD_Y + (9 - row) * CELL) };
}

Vector2 squareCenter(int square)
{
    Vector2 p;
    if (square < 1) return (Vector2){ BOARD_X + CELL / 2.0f, BOARD_Y + 10 * CELL + 30.0f };
    p = squareToXY(square);
    return (Vector2){ p.x + CELL / 2.0f, p.y + CELL / 2.0f };
}

int xyToSquare(Vector2 pos)
{
    int col = (int)((pos.x - BOARD_X) / CELL);
    int rowFromTop = (int)((pos.y - BOARD_Y) / CELL);
    int row;
    if (pos.x < BOARD_X || pos.y < BOARD_Y || col < 0 || col > 9 || rowFromTop < 0 || rowFromTop > 9)
        return -1;
    row = 9 - rowFromTop;
    if (row % 2 == 1) col = 9 - col;
    return row * 10 + col + 1;
}

Vector2 evalSnakeCurve(Vector2 head, Vector2 tail, float u)
{
    float dx = head.x - tail.x, dy = head.y - tail.y;
    float len = sqrtf(dx * dx + dy * dy);
    float nx, ny, t, env, off;
    int halfWaves;
    if (len < 1.0f) return lerpV(head, tail, u);
    nx = -dy / len;
    ny = dx / len;
    halfWaves = (int)(len / 60.0f) + 2;
    t = 1.0f - u;
    env = powf(sinf(t * PI), 0.6f);
    off = sinf(t * PI * halfWaves - gTime * 3.0f) * 13.0f * env;
    return (Vector2){ tail.x + dx * t + nx * off, tail.y + dy * t + ny * off };
}

SpecialType getSpecialAt(int sq)
{
    int i;
    for (i = 0; i < maps[mapIndex].nSpecials; i++)
        if (maps[mapIndex].specials[i] == sq) return maps[mapIndex].specType;
    return SPEC_NONE;
}

void finishMove(void)
{
    char buf[96];
    if (players[cur].position == BOARD_SIZE)
    {
        saveWinner(players[cur]);
        snprintf(buf, sizeof(buf), "%s WINS in %d rolls!", players[cur].name, players[cur].rolls);
        pushLog(buf, GOLD);
        playSfx(sndWin);
        if (state != STATE_ERROR)
            state = STATE_GAME_OVER;
        winnerT = 0;
        confT = 0;
        burst(squareCenter(BOARD_SIZE), 80, GOLD, 420.0f);
        return;
    }

    if (dice == 6 && consecutiveSixes < 3)
    {
        players[cur].turnStartPos = players[cur].position;
        state = STATE_WAIT_ROLL;
        aiTimer = 0.65f;
        snprintf(buf, sizeof(buf), "%s rolled a 6! Bonus roll!", players[cur].name);
        pushLog(buf, GOLD);
        spawnFloater(squareCenter(players[cur].position), "BONUS ROLL!", GOLD);
    }
    else
    {
        advanceToNextPlayer();
    }
}

void resolveLandingTile(int allowWin)
{
    int pos = players[cur].position;
    SpecialType sp = getSpecialAt(pos);

    if (pos == BOARD_SIZE && allowWin)
    {
        finishMove();
        return;
    }

    if (board[pos] != pos)
    {
        char buf[96];
        slideFrom = pos;
        slideTo = board[pos];
        slideT = 0;
        slidingSnakeId = (slideTo < slideFrom) ? snakeIdAt[pos] : -1;

        if (slideTo > slideFrom)
        {
            int climb = slideTo - slideFrom;
            players[cur].laddersClimbed++;
            players[cur].squaresTraveled += climb;
            if (climb > players[cur].longestLadder) players[cur].longestLadder = climb;

            snprintf(buf, sizeof(buf), "LADDER! %s climbs %d -> %d", players[cur].name, slideFrom, slideTo);
            pushLog(buf, DARKGREEN);
            spawnFloater(squareCenter(slideFrom), TextFormat("+%d!", climb), GREEN);
            burst(squareCenter(slideFrom), 16, GOLD, 180.0f);
            playSfx(sndLadder);
            state = STATE_SLIDING;
        }
        else
        {
            players[cur].snakesBitten++;
            snprintf(buf, sizeof(buf), "SNAKE BITE! %s drops %d -> %d", players[cur].name, slideFrom, slideTo);
            pushLog(buf, RED);
            spawnFloater(squareCenter(slideFrom), "CHOMP!", RED);
            burst(squareCenter(slideFrom), 18, MAROON, 190.0f);
            shakeTimer = 0.22f;
            hitStopTimer = 0.25f;
            playSfx(sndSnake);
            state = STATE_HITSTOP;
        }
    }
    else if (sp != SPEC_NONE)
    {
        char buf[96];
        playSfx(sndSpecial);
        burst(squareCenter(pos), 18, SKYBLUE, 170.0f);
        if (sp == SPEC_FREEZE)
        {
            players[cur].skipNextTurn = 1;
            snprintf(buf, sizeof(buf), "ICE TRAP! %s will skip next turn!", players[cur].name);
            pushLog(buf, SKYBLUE);
            spawnFloater(squareCenter(pos), "FROZEN!", SKYBLUE);
            finishMove();
        }
        else
        {
            int delta = (sp == SPEC_BOOST) ? 2 : (sp == SPEC_LUCKY ? 3 : (GetRandomValue(0, 1) ? 3 : -3));
            int target = pos + delta;
            if (target > BOARD_SIZE) target = BOARD_SIZE;
            if (target < 1) target = 1;
            slideFrom = pos;
            slideTo = target;
            slideT = 0;
            slidingSnakeId = -1;
            snprintf(buf, sizeof(buf), "SPECIAL TILE! %s warps %d -> %d", players[cur].name, pos, target);
            pushLog(buf, PURPLE);
            spawnFloater(squareCenter(pos), delta > 0 ? TextFormat("+%d BOOST!", delta) : TextFormat("%d MIRAGE!", delta), PURPLE);
            state = STATE_SLIDING;
        }
    }
    else
    {
        finishMove();
    }
}

/* Executes a Tactical Nudge (+/-1 square) before rolling */
void triggerTacticalNudge(int delta)
{
    int pos = players[cur].position;
    int target = pos + delta;
    char buf[96];

    if (players[cur].charges <= 0 || pos <= 0 || target < 1 || target > BOARD_SIZE) return;

    players[cur].charges--;
    players[cur].position = target;
    players[cur].squaresTraveled++;
    dice = 0; /* Ensure nudge doesn't grant a 6-bonus roll */
    playSfx(sndSpecial);
    burst(squareCenter(target), 14, GOLD, 150.0f);
    snprintf(buf, sizeof(buf), "TACTICAL NUDGE! %s shifts %+d to %d (%d left)",
             players[cur].name, delta, target, players[cur].charges);
    pushLog(buf, DARKBLUE);
    spawnFloater(squareCenter(target), delta > 0 ? "NUDGE +1!" : "NUDGE -1!", GOLD);
    resolveLandingTile(1);
}

/* Begins step-by-step movement after a roll is committed */
void commitDiceRoll(void)
{
    char buf[96];
    if (dice == 6) consecutiveSixes++;
    else consecutiveSixes = 0;

    if (consecutiveSixes >= 3)
    {
        snprintf(buf, sizeof(buf), "Three 6s! %s resets to %d!", players[cur].name, players[cur].turnStartPos);
        pushLog(buf, RED);
        spawnFloater(squareCenter(players[cur].position), "3x SIXES!", RED);
        players[cur].position = players[cur].turnStartPos;
        playSfx(sndSnake);
        advanceToNextPlayer();
    }
    else if (players[cur].position + dice > BOARD_SIZE)
    {
        snprintf(buf, sizeof(buf), "%s rolled %d (Need exact %d)", players[cur].name, dice, BOARD_SIZE - players[cur].position);
        pushLog(buf, DARKGRAY);
        spawnFloater(squareCenter(players[cur].position), "OVERSHOT!", ORANGE);
        advanceToNextPlayer();
    }
    else
    {
        stepsLeft = dice;
        stepFrom = players[cur].position;
        stepTo = stepFrom + 1;
        stepT = 0;
        snprintf(buf, sizeof(buf), "%s rolled a %d", players[cur].name, dice);
        pushLog(buf, playerColors[cur]);
        state = STATE_MOVING;
    }
}

/* ---------- 3D-TUMBLING DICE ---------- */
void drawDie(float cx, float cy, float size0, int face)
{
    static const int pips[7][9] = {
        {0},
        {0,0,0, 0,1,0, 0,0,0},
        {1,0,0, 0,0,0, 0,0,1},
        {1,0,0, 0,1,0, 0,0,1},
        {1,0,1, 0,0,0, 1,0,1},
        {1,0,1, 0,1,0, 1,0,1},
        {1,0,1, 1,0,1, 1,0,1}
    };
    float bounce = 0, shake = 0, szX = size0, szY = size0, shrink, x, y;
    int i;

    if (state == STATE_DICE_ROLLING)
    {
        float k = 1.0f - rollTimer / 0.85f;
        if (k < 0) k = 0;
        bounce = fabsf(sinf(rollTimer * 16.0f)) * 24.0f * k + 4.0f;
        shake = sinf(rollTimer * 45.0f) * 5.0f * k;
        szX = size0 * (0.65f + 0.35f * fabsf(cosf(rollTimer * 24.0f)));
        szY = size0 * (0.75f + 0.25f * fabsf(sinf(rollTimer * 24.0f)));
    }
    if (dicePop > 0)
    {
        float p = 1.0f + 0.24f * sinf(dicePop * PI);
        szX *= p; szY *= p;
    }

    shrink = 1.0f - bounce / 60.0f;
    x = cx + shake - szX / 2.0f;
    y = cy - szY / 2.0f - bounce;

    DrawEllipse((int)cx, (int)(cy + size0 / 2 + 10), szX * 0.45f * shrink, 7.0f * shrink, Fade(BLACK, 0.25f));
    DrawRectangleRounded((Rectangle){ x - 2, y - 2, szX + 4, szY + 9 }, 0.25f, 16, (Color){ 60, 60, 70, 255 });
    DrawRectangleRounded((Rectangle){ x, y + 5, szX, szY }, 0.25f, 16, (Color){ 185, 185, 195, 255 });
    DrawRectangleRounded((Rectangle){ x, y, szX, szY }, 0.25f, 16, (Color){ 252, 250, 244, 255 });

    for (i = 0; i < 9; i++)
    {
        if (pips[face][i])
        {
            float px = x + szX * (0.25f + 0.25f * (i % 3));
            float py = y + szY * (0.25f + 0.25f * (i / 3));
            float r = fminf(szX, szY) / 10.0f;
            Color pc = (face == 1 || face == 6) ? (Color){ 200, 30, 40, 255 } : (Color){ 30, 30, 40, 255 };
            DrawCircleV((Vector2){ px, py + 1 }, r + 1, Fade(BLACK, 0.2f));
            DrawCircleV((Vector2){ px, py }, r, pc);
            DrawCircleV((Vector2){ px - r * 0.3f, py - r * 0.3f }, r * 0.3f, Fade(WHITE, 0.6f));
        }
    }
}

/* ---------- LADDER & SNAKE ---------- */
void drawLadder(Vector2 a, Vector2 b)
{
    float dx = b.x - a.x, dy = b.y - a.y;
    float len = sqrtf(dx * dx + dy * dy);
    float ux, uy, nx, ny;
    int rungs, r, s;
    Color woodDark = { 85, 50, 20, 255 }, wood = { 160, 105, 50, 255 }, woodLight = { 215, 165, 95, 255 };
    if (len < 1.0f) return;
    ux = dx / len; uy = dy / len;
    nx = -uy * 9.0f; ny = ux * 9.0f;
    rungs = (int)(len / 24.0f);

    for (s = -1; s <= 1; s += 2)
        DrawLineEx((Vector2){ a.x + nx * s + 3, a.y + ny * s + 4 },
                   (Vector2){ b.x + nx * s + 3, b.y + ny * s + 4 }, 7, Fade(BLACK, 0.25f));

    for (r = 0; r <= rungs; r++)
    {
        float t = (r + 0.5f) / (rungs + 1);
        Vector2 m = { a.x + dx * t, a.y + dy * t };
        DrawLineEx((Vector2){ m.x + nx, m.y + ny }, (Vector2){ m.x - nx, m.y - ny }, 6, woodDark);
        DrawLineEx((Vector2){ m.x + nx, m.y + ny }, (Vector2){ m.x - nx, m.y - ny }, 3, woodLight);
    }

    for (s = -1; s <= 1; s += 2)
    {
        Vector2 p1 = { a.x + nx * s, a.y + ny * s };
        Vector2 p2 = { b.x + nx * s, b.y + ny * s };
        DrawLineEx(p1, p2, 8, woodDark);
        DrawLineEx(p1, p2, 5, wood);
        DrawLineEx((Vector2){ p1.x - 1, p1.y - 1 }, (Vector2){ p2.x - 1, p2.y - 1 }, 1.5f, woodLight);
        DrawCircleV(p1, 4, woodDark);
        DrawCircleV(p2, 4, woodDark);
    }
}

void drawSnake(Vector2 head, Vector2 tail, int id)
{
    static const Color base[4]   = { {50,170,80,255},  {225,140,40,255}, {145,80,190,255}, {70,150,210,255} };
    static const Color stripe[4] = { {25,105,50,255},  {150,80,20,255},  {90,40,125,255},  {35,85,145,255} };
    static Vector2 pts[700];
    Color c1 = base[id % 4], c2 = stripe[id % 4];
    float dx = head.x - tail.x, dy = head.y - tail.y;
    float len = sqrtf(dx * dx + dy * dy);
    float ux, uy, hx, hy, hl, px, py;
    int n, k, s;
    Vector2 h, t1;
    if (len < 1.0f) return;
    ux = dx / len; uy = dy / len;
    n = (int)(len / 3.0f);
    if (n < 10) n = 10;
    if (n > 650) n = 650;

    for (k = 0; k <= n; k++)
    {
        float u = 1.0f - (float)k / n;
        pts[k] = evalSnakeCurve(head, tail, u);
    }

    for (k = 0; k <= n; k++)
        DrawCircleV((Vector2){ pts[k].x + 3, pts[k].y + 4 }, 3.0f + 6.0f * k / n, Fade(BLACK, 0.2f));
    for (k = 0; k <= n; k++)
        DrawCircleV(pts[k], 4.5f + 6.0f * k / n, c2);
    for (k = 0; k <= n; k++)
    {
        float r = 3.0f + 6.0f * k / n;
        Color c = ((k / 5) % 2 == 0) ? c1 : (Color){ (unsigned char)((c1.r + c2.r) / 2), (unsigned char)((c1.g + c2.g) / 2), (unsigned char)((c1.b + c2.b) / 2), 255 };
        DrawCircleV(pts[k], r, c);
        DrawCircleV((Vector2){ pts[k].x - r * 0.25f, pts[k].y - r * 0.3f }, r * 0.35f, Fade(WHITE, 0.22f));
    }

    hx = pts[n].x - pts[n - 3].x; hy = pts[n].y - pts[n - 3].y;
    hl = sqrtf(hx * hx + hy * hy);
    if (hl < 0.001f) { hx = ux; hy = uy; } else { hx /= hl; hy /= hl; }
    px = -hy; py = hx;
    h = pts[n];

    {
        float flick = 0.6f + 0.4f * sinf(gTime * 9.0f + id);
        t1 = (Vector2){ h.x + hx * 19 * flick, h.y + hy * 19 * flick };
        DrawLineEx((Vector2){ h.x + hx * 10, h.y + hy * 10 }, t1, 2, RED);
        DrawLineEx(t1, (Vector2){ t1.x + hx * 5 + px * 4, t1.y + hy * 5 + py * 4 }, 2, RED);
        DrawLineEx(t1, (Vector2){ t1.x + hx * 5 - px * 4, t1.y + hy * 5 - py * 4 }, 2, RED);
    }

    DrawCircleV((Vector2){ h.x + 2, h.y + 3 }, 12, Fade(BLACK, 0.2f));
    DrawCircleV(h, 13, c2);
    DrawCircleV(h, 11.5f, c1);
    DrawCircleV((Vector2){ h.x - 3, h.y - 4 }, 4, Fade(WHITE, 0.2f));

    for (s = -1; s <= 1; s += 2)
    {
        Vector2 e = { h.x + hx * 4 + px * 6 * s, h.y + hy * 4 + py * 6 * s };
        DrawCircleV(e, 4, WHITE);
        DrawCircleV((Vector2){ e.x + hx * 1.5f, e.y + hy * 1.5f }, 2, BLACK);
    }
}

/* ---------- MAP-SPECIFIC ANIMATED WEATHER & AMBIENCE ---------- */
void drawMapWeather(void)
{
    int i;
    if (mapIndex == 1)
    {
        for (i = 0; i < 26; i++)
        {
            float x = fmodf(i * 97.0f + sinf(gTime * 0.9f + i) * 45.0f + gTime * 12.0f, SCREEN_W);
            float y = fmodf(i * 61.0f + cosf(gTime * 1.2f + i * 1.7f) * 35.0f + SCREEN_H, SCREEN_H);
            float glow = 0.35f + 0.55f * fabsf(sinf(gTime * 2.5f + i * 2.1f));
            DrawCircleV((Vector2){ x, y }, 8.0f, Fade(LIME, glow * 0.25f));
            DrawCircleV((Vector2){ x, y }, 3.0f, Fade(YELLOW, glow));
        }
    }
    else if (mapIndex == 2)
    {
        for (i = 0; i < 38; i++)
        {
            float x = fmodf(i * 83.0f + sinf(gTime * 1.4f + i) * 28.0f + SCREEN_W, SCREEN_W);
            float y = fmodf(i * 47.0f + gTime * (38.0f + (i % 4) * 14.0f), SCREEN_H);
            float r = 2.5f + (i % 3) * 1.5f;
            DrawCircleV((Vector2){ x, y }, r, Fade(WHITE, 0.78f));
        }
    }
    else if (mapIndex == 3)
    {
        for (i = 0; i < 28; i++)
        {
            float x = fmodf(i * 113.0f + gTime * (160.0f + (i % 5) * 35.0f), SCREEN_W + 120.0f) - 60.0f;
            float y = fmodf(i * 59.0f + sinf(gTime * 1.8f + i) * 15.0f + gTime * 22.0f, SCREEN_H);
            DrawLineEx((Vector2){ x, y }, (Vector2){ x + 22.0f, y + 3.0f }, 2.0f, Fade((Color){ 210, 165, 95, 255 }, 0.45f));
        }
    }
    else
    {
        for (i = 0; i < 16; i++)
        {
            float x = fmodf(i * 137.0f + gTime * (10.0f + (i % 5) * 3.0f), SCREEN_W + 100.0f) - 50.0f;
            float y = 60.0f + (i * 53) % 620 + sinf(gTime * 0.7f + i) * 25.0f;
            DrawCircleV((Vector2){ x, y }, 8.0f + (i % 4) * 6.0f, Fade(WHITE, 0.30f));
        }
    }
}

/* ---------- BOARD ---------- */
void drawBoard(void)
{
    int sq, i;
    struct MapDef *m = &maps[mapIndex];
    Rectangle frame = { BOARD_X - 10, BOARD_Y - 10, 10 * CELL + 20, 10 * CELL + 20 };

    DrawRectangleRounded((Rectangle){ frame.x + 5, frame.y + 8, frame.width, frame.height }, 0.02f, 10, Fade(BLACK, 0.25f));
    DrawRectangleRounded(frame, 0.02f, 10, m->grid);

    for (sq = 1; sq <= BOARD_SIZE; sq++)
    {
        Vector2 p = squareToXY(sq);
        Color c = (sq % 2 == 0) ? m->tileA : m->tileB;
        SpecialType sp = getSpecialAt(sq);
        if (sq == BOARD_SIZE) c = (Color){ 255, 215, 80, 255 };
        DrawRectangle((int)p.x, (int)p.y, CELL, CELL, c);

        if (state == STATE_SANDBOX_EDIT && sq == sandboxFirstSq)
            DrawRectangle((int)p.x, (int)p.y, CELL, CELL, Fade(GOLD, 0.55f));

        if (sp != SPEC_NONE)
        {
            Color sc = (sp == SPEC_FREEZE) ? SKYBLUE : (sp == SPEC_MIRAGE ? PURPLE : (sp == SPEC_BOOST ? LIME : GOLD));
            const char *lbl = (sp == SPEC_FREEZE) ? "ICE" : (sp == SPEC_MIRAGE ? "MRG" : (sp == SPEC_BOOST) ? "+2" : "+3");
            DrawCircleV((Vector2){ p.x + CELL / 2.0f, p.y + CELL / 2.0f + 4 }, 18, Fade(sc, 0.35f));
            DrawRing((Vector2){ p.x + CELL / 2.0f, p.y + CELL / 2.0f + 4 }, 16, 18.5f, 0, 360, 24, Fade(sc, 0.85f));
            txtC(lbl, p.x + CELL / 2.0f, p.y + CELL / 2.0f - 4, 14, DARKGRAY);
        }

        DrawRectangleLines((int)p.x, (int)p.y, CELL, CELL, Fade(m->grid, 0.6f));
        txt(TextFormat("%d", sq), p.x + 5, p.y + 3, 16, Fade(m->grid, 0.9f));
    }
    txt("START", BOARD_X + 2, BOARD_Y + 10 * CELL + 36, 14, Fade(m->grid, 0.9f));

    for (i = 1; i < BOARD_SIZE; i++)
        if (board[i] > i) drawLadder(squareCenter(i), squareCenter(board[i]));
    for (i = 1; i < BOARD_SIZE; i++)
        if (board[i] < i) drawSnake(squareCenter(i), squareCenter(board[i]), snakeIdAt[i]);
}

/* ---------- TOKENS WITH DISTINCT SHAPES ---------- */
void drawTokenEmblem(Vector2 c, int idx)
{
    if (idx == 0)      DrawPoly(c, 3, 5.5f, -90.0f, WHITE);
    else if (idx == 1) DrawPoly(c, 4, 5.5f, 0.0f, WHITE);
    else if (idx == 2) DrawPoly(c, 5, 5.5f, -90.0f, WHITE);
    else               DrawCircleV(c, 4.0f, WHITE);
}

void drawToken(int i)
{
    Vector2 g;
    float lift = 0;
    int isCur = (i == cur);
    float ox = (i % 2 ? 11.0f : -11.0f), oy = (i / 2 ? 11.0f : -11.0f);

    if (state == STATE_SLIDING && isCur)
    {
        float e = easeInOut(slideT);
        if (slidingSnakeId >= 0)
            g = evalSnakeCurve(squareCenter(slideFrom), squareCenter(slideTo), e);
        else
            g = lerpV(squareCenter(slideFrom), squareCenter(slideTo), e);
        lift = sinf(slideT * PI) * 8.0f;
    }
    else if (state == STATE_MOVING && isCur)
    {
        float t = stepT > 1.0f ? 1.0f : stepT;
        g = lerpV(squareCenter(stepFrom), squareCenter(stepTo), easeInOut(t));
        lift = sinf(t * PI) * 22.0f;
    }
    else
    {
        g = squareCenter(players[i].position);
        if ((state == STATE_WAIT_ROLL || state == STATE_CONFIRM_ROLL || state == STATE_HITSTOP) && isCur)
            lift = fabsf(sinf(gTime * 5.0f)) * 7.0f;
    }
    g.x += ox; g.y += oy;

    DrawEllipse((int)g.x, (int)g.y + 9, 11.0f - lift * 0.15f, 5.0f - lift * 0.05f, Fade(BLACK, 0.3f));

    if (isCur && (state == STATE_WAIT_ROLL || state == STATE_CONFIRM_ROLL))
    {
        float pr = 17.0f + sinf(gTime * 6.0f) * 3.0f;
        DrawRing((Vector2){ g.x, g.y - lift - 4 }, pr, pr + 2.5f, 0, 360, 40, Fade(playerColors[i], 0.7f));
    }
    DrawCircleV((Vector2){ g.x, g.y - lift - 4 }, 13.5f, BLACK);
    DrawCircleV((Vector2){ g.x, g.y - lift - 4 }, 11.8f, playerColors[i]);
    drawTokenEmblem((Vector2){ g.x, g.y - lift - 4 }, i);

    if (players[i].skipNextTurn)
        DrawCircleLines((int)g.x, (int)(g.y - lift - 4), 16.0f, SKYBLUE);
}

void drawTokens(void)
{
    int i;
    for (i = 0; i < numPlayers; i++) if (i != cur) drawToken(i);
    drawToken(cur);
}

/* ---------- UI SCREENS ---------- */
Rectangle mapButtonRect(int i) { return (Rectangle){ (float)PANEL_X, 92.0f + i * 64.0f, 520.0f, 54.0f }; }

void drawCard(void)
{
    DrawRectangleRounded((Rectangle){ PANEL_X - 18, 12, 580, 696 }, 0.04f, 12, Fade(WHITE, 0.65f));
}

void drawRollAndTacticalButtons(void)
{
    int isHuman = !players[cur].isAI;
    int canRoll = (state == STATE_WAIT_ROLL && isHuman);
    int canConfirm = (state == STATE_CONFIRM_ROLL && isHuman);
    int canReroll = (canConfirm && players[cur].charges > 0);
    int canNudge = (canRoll && players[cur].charges > 0 && players[cur].position > 0);

    /* Main ROLL / MOVE NOW Button */
    {
        int active = canRoll || canConfirm;
        int hover = active && CheckCollisionPointRec(gMouse, rollBtn);
        int down = hover && IsMouseButtonDown(MOUSE_LEFT_BUTTON);
        float s = down ? 0.95f : (hover ? 1.05f : (active ? 1.0f + 0.035f * sinf(gTime * 6.0f) : 1.0f));
        Rectangle b = { rollBtn.x + rollBtn.width * (1 - s) / 2, rollBtn.y + rollBtn.height * (1 - s) / 2,
                        rollBtn.width * s, rollBtn.height * s };
        Color col = canConfirm ? (Color){ 25, 130, 215, 255 } :
                    (canRoll ? (hover ? (Color){ 40, 175, 85, 255 } : (Color){ 30, 140, 65, 255 }) : GRAY);

        DrawRectangleRounded((Rectangle){ b.x + 3, b.y + 5, b.width, b.height }, 0.35f, 16, Fade(BLACK, 0.25f));
        DrawRectangleRounded(b, 0.35f, 16, col);

        if (canConfirm)
        {
            float pct = confirmTimer / REROLL_WINDOW;
            if (pct < 0.0f) pct = 0.0f;
            DrawRectangleRounded((Rectangle){ b.x + 6, b.y + b.height - 8, (b.width - 12) * pct, 4 }, 0.5f, 4, GOLD);
            txtC("MOVE NOW", b.x + b.width / 2, b.y + b.height / 2 - 13, 22, WHITE);
        }
        else
        {
            txtC(players[cur].isAI ? "CPU..." : "ROLL", b.x + b.width / 2, b.y + b.height / 2 - 14, 27, WHITE);
        }
    }

    /* Tactical REROLL Button */
    {
        int hover = canReroll && CheckCollisionPointRec(gMouse, rerollBtn);
        Color col = canReroll ? (hover ? ORANGE : (Color){ 230, 130, 20, 255 }) : Fade(LIGHTGRAY, 0.7f);
        DrawRectangleRounded(rerollBtn, 0.3f, 8, col);
        txtC("REROLL", rerollBtn.x + rerollBtn.width / 2, rerollBtn.y + 11, 16, canReroll ? WHITE : GRAY);
    }

    /* Tactical NUDGE -1 / +1 Buttons */
    {
        int canMinus = canNudge && (players[cur].position > 1);
        int canPlus  = canNudge && (players[cur].position < BOARD_SIZE);
        int hovM = canMinus && CheckCollisionPointRec(gMouse, nudgeMinusBtn);
        int hovP = canPlus  && CheckCollisionPointRec(gMouse, nudgePlusBtn);

        DrawRectangleRounded(nudgeMinusBtn, 0.3f, 8, canMinus ? (hovM ? SKYBLUE : DARKBLUE) : Fade(LIGHTGRAY, 0.7f));
        txtC("-1", nudgeMinusBtn.x + nudgeMinusBtn.width / 2, nudgeMinusBtn.y + 10, 18, canMinus ? WHITE : GRAY);

        DrawRectangleRounded(nudgePlusBtn, 0.3f, 8, canPlus ? (hovP ? SKYBLUE : DARKBLUE) : Fade(LIGHTGRAY, 0.7f));
        txtC("+1", nudgePlusBtn.x + nudgePlusBtn.width / 2, nudgePlusBtn.y + 10, 18, canPlus ? WHITE : GRAY);
    }
}

void drawMapSelect(void)
{
    int i;
    struct MapDef *m = &maps[mapIndex];
    drawCard();
    txt("SELECT MAP", PANEL_X, 26, 38, DARKBLUE);

    for (i = 0; i < NUM_MAPS; i++)
    {
        Rectangle r = mapButtonRect(i);
        int sel = (i == mapIndex), hover = CheckCollisionPointRec(gMouse, r);
        if (hover && !sel) r.x += 6;
        DrawRectangleRounded(r, 0.25f, 12, sel ? maps[i].tileB : Fade(LIGHTGRAY, hover ? 0.9f : 0.6f));
        if (sel) DrawRectangleRoundedLines(r, 0.25f, 12, DARKBLUE);
        DrawRectangleRounded((Rectangle){ r.x + 10, r.y + 9, 36, 36 }, 0.25f, 8, maps[i].tileA);
        txt(TextFormat("%d.  %s", i + 1, maps[i].name), r.x + 60, r.y + 13, 25, BLACK);
    }

    txt(m->desc, PANEL_X, 415, 21, DARKGRAY);
    txt(TextFormat("Ladders: %d   |   Snakes: %d   |   Specials: %d", m->nLadders, m->nSnakes, m->nSpecials), PANEL_X, 476, 20, BLACK);

    if (mapIndex == 4)
    {
        Rectangle editBtn = { PANEL_X, 512, 250, 46 };
        DrawRectangleRounded(editBtn, 0.25f, 10, PURPLE);
        txtC("EDIT SANDBOX (E)", editBtn.x + editBtn.width / 2, editBtn.y + 12, 20, WHITE);
    }

    {
        int hovStart = CheckCollisionPointRec(gMouse, mapStartBtn);
        int hovBack  = CheckCollisionPointRec(gMouse, mapBackBtn);
        DrawRectangleRounded(mapBackBtn, 0.3f, 10, hovBack ? GRAY : DARKGRAY);
        txtC("< BACK", mapBackBtn.x + mapBackBtn.width / 2, mapBackBtn.y + 15, 22, WHITE);

        DrawRectangleRounded(mapStartBtn, 0.3f, 10, hovStart ? (Color){ 40, 175, 85, 255 } : (Color){ 30, 140, 65, 255 });
        txtC("START MATCH", mapStartBtn.x + mapStartBtn.width / 2, mapStartBtn.y + 15, 24, WHITE);
    }

    txt("Tap map to preview  |  Tap START MATCH (or ENTER)", PANEL_X, 646, 17, DARKGRAY);
}

void drawSandboxEditorPanel(void)
{
    drawCard();
    txt("SANDBOX EDITOR", PANEL_X, 28, 38, PURPLE);
    txt("Build your own custom board:", PANEL_X, 82, 22, BLACK);

    txt("1. Click FIRST square on the board.", PANEL_X, 130, 21, DARKGRAY);
    txt("2. Click SECOND square to connect:", PANEL_X, 165, 21, DARKGRAY);
    txt("   - Bottom -> Top creates a LADDER", PANEL_X, 200, 20, DARKGREEN);
    txt("   - Top -> Bottom creates a SNAKE", PANEL_X, 232, 20, RED);
    txt("   - Click an existing head/base to remove", PANEL_X, 264, 20, DARKGRAY);

    DrawRectangleRounded((Rectangle){ PANEL_X, 315, 500, 95 }, 0.2f, 10, Fade(PURPLE, 0.12f));
    if (sandboxFirstSq < 0)
        txt("Status: Waiting for 1st square click...", PANEL_X + 18, 348, 22, PURPLE);
    else
        txt(TextFormat("Selected Square #%d -> Click destination!", sandboxFirstSq), PANEL_X + 18, 348, 22, DARKBLUE);

    txt(TextFormat("Current Ladders: %d / 12", maps[4].nLadders), PANEL_X, 440, 22, DARKGREEN);
    txt(TextFormat("Current Snakes:  %d / 12", maps[4].nSnakes), PANEL_X, 474, 22, RED);

    {
        Rectangle clearBtn = { PANEL_X, 535, 220, 50 };
        Rectangle doneBtn  = { PANEL_X + 240, 535, 240, 50 };
        DrawRectangleRounded(clearBtn, 0.25f, 10, MAROON);
        txtC("CLEAR ALL", clearBtn.x + clearBtn.width / 2, clearBtn.y + 14, 21, WHITE);

        DrawRectangleRounded(doneBtn, 0.25f, 10, DARKGREEN);
        txtC("DONE (ENTER)", doneBtn.x + doneBtn.width / 2, doneBtn.y + 14, 21, WHITE);
    }
}

void drawPanel(void)
{
    int i, c;
    drawCard();
    txt("SNAKE & LADDER", PANEL_X, 22, 36, DARKBLUE);
    txt(TextFormat("Map: %s", maps[mapIndex].name), PANEL_X, 64, 19, DARKGRAY);
    txt(TextFormat("Turn: %s %s", players[cur].name, players[cur].isAI ? "[CPU]" : ""), PANEL_X, 94, 26, playerColors[cur]);
    txt(TextFormat("Tactical Charges: %d / %d  (Reroll or Nudge +/-1)", players[cur].charges, MAX_CHARGES),
        PANEL_X, 128, 17, DARKBLUE);

    drawDie(PANEL_X + 68, 218, 92, (state == STATE_DICE_ROLLING) ? shownFace : dice);
    drawRollAndTacticalButtons();

    DrawRectangleRounded(speedBtn, 0.3f, 8, gameSpeed > 1.5f ? ORANGE : Fade(LIGHTGRAY, 0.85f));
    txtC(gameSpeed > 1.5f ? "2x SPD" : "1x SPD", speedBtn.x + speedBtn.width / 2, speedBtn.y + 15, 16, BLACK);

    DrawRectangleRounded(muteBtn, 0.3f, 8, isMuted ? RED : Fade(LIGHTGRAY, 0.85f));
    txtC(isMuted ? "SFX OFF" : "SFX ON", muteBtn.x + muteBtn.width / 2, muteBtn.y + 15, 16, isMuted ? WHITE : BLACK);

    DrawRectangleRounded(bgmBtn, 0.3f, 8, isBgmMuted ? DARKGRAY : SKYBLUE);
    txtC(isBgmMuted ? "BGM OFF" : "BGM ON", bgmBtn.x + bgmBtn.width / 2, bgmBtn.y + 15, 16, isBgmMuted ? LIGHTGRAY : BLACK);

    DrawRectangleRounded(pauseBtn, 0.3f, 8, Fade(LIGHTGRAY, 0.85f));
    txtC("PAUSE", pauseBtn.x + pauseBtn.width / 2, pauseBtn.y + 15, 16, BLACK);

    for (i = 0; i < numPlayers; i++)
    {
        float y0 = 300.0f + i * 48.0f;
        float w = 135.0f * dispBar[i] / BOARD_SIZE;
        if (i == cur && state != STATE_GAME_OVER)
            DrawRectangleRounded((Rectangle){ PANEL_X - 10, y0 - 6, 540, 42 }, 0.3f, 10, Fade(playerColors[i], 0.16f));

        DrawCircleV((Vector2){ PANEL_X + 12, y0 + 14 }, 11, playerColors[i]);
        drawTokenEmblem((Vector2){ PANEL_X + 12, y0 + 14 }, i);

        txt(TextFormat("%s%s", players[i].name, players[i].isAI ? " (CPU)" : ""), PANEL_X + 32, y0 + 3, 19, BLACK);

        for (c = 0; c < MAX_CHARGES; c++)
        {
            Color pipCol = (c < players[i].charges) ? GOLD : Fade(GRAY, 0.35f);
            DrawCircle((int)(PANEL_X + 216 + c * 14), (int)(y0 + 14), 5.0f, pipCol);
        }

        DrawRectangleRounded((Rectangle){ PANEL_X + 250, y0 + 8, 135, 14 }, 0.5f, 8, Fade(GRAY, 0.4f));
        if (w > 6) DrawRectangleRounded((Rectangle){ PANEL_X + 250, y0 + 8, w, 14 }, 0.5f, 8, playerColors[i]);
        txt(TextFormat("%d", players[i].position), PANEL_X + 395, y0 + 2, 22, BLACK);
        txt(TextFormat("rolls %d", players[i].rolls), PANEL_X + 445, y0 + 4, 18, DARKGRAY);
    }

    DrawRectangleRounded((Rectangle){ PANEL_X - 10, 505, 540, 118 }, 0.18f, 10, Fade(WHITE, 0.85f));
    for (i = 0; i < LOG_LINES; i++)
    {
        if (turnLogs[i][0] != '\0')
            txt(turnLogs[i], PANEL_X + 6, 516 + i * 32.0f, i == 0 ? 21 : 18, Fade(logColors[i], i == 0 ? 1.0f : 0.65f));
    }

    txt("SPACE: roll | R: reroll | L/R: nudge | TAB: speed | ESC: pause", PANEL_X, 655, 16, DARKGRAY);
}

/* ---------- SNAKE & LADDER THEMED HOME SCREEN ---------- */
void drawMenuOverlay(void)
{
    int i, r, c;
    float cx = SCREEN_W / 2.0f;
    float cardW = 620.0f, cardH = 620.0f;
    float cardX = cx - cardW / 2.0f, cardY = 50.0f;

    for (r = 0; r < 12; r++)
    {
        for (c = 0; c < 20; c++)
        {
            Color tile = ((r + c) % 2 == 0) ? (Color){ 34, 88, 56, 255 } : (Color){ 44, 108, 68, 255 };
            DrawRectangle(c * 64, r * 64, 64, 64, tile);
        }
    }

    drawLadder((Vector2){ 120, 650 }, (Vector2){ 250, 90 });
    drawLadder((Vector2){ 1150, 640 }, (Vector2){ 1030, 110 });
    drawSnake((Vector2){ 265, 160 }, (Vector2){ 95, 560 }, 0);
    drawSnake((Vector2){ 1015, 170 }, (Vector2){ 1175, 570 }, 1);

    DrawRectangleRounded((Rectangle){ cardX + 6, cardY + 10, cardW, cardH }, 0.07f, 12, Fade(BLACK, 0.45f));
    DrawRectangleRounded((Rectangle){ cardX, cardY, cardW, cardH }, 0.07f, 12, (Color){ 248, 240, 215, 255 });
    DrawRectangleRoundedLines((Rectangle){ cardX, cardY, cardW, cardH }, 0.07f, 12, (Color){ 135, 85, 35, 255 });

    DrawRectangleRounded((Rectangle){ cardX + 24, cardY + 18, cardW - 48, 64 }, 0.25f, 10, (Color){ 32, 82, 52, 255 });
    txtC("SNAKE & LADDER", cx, cardY + 30 + sinf(gTime * 2.5f) * 3.0f, 38, GOLD);
    txtC("Choose Number of Players (2 - 4)", cx, cardY + 94, 20, (Color){ 90, 60, 25, 255 });

    for (i = 0; i < 3; i++)
    {
        Rectangle t = { cx - 135.0f + i * 95.0f, cardY + 124.0f, 75.0f, 46.0f };
        int sel = (numPlayers == i + 2);
        DrawRectangleRounded(t, 0.25f, 8, sel ? GOLD : (Color){ 225, 212, 175, 255 });
        if (sel) DrawRectangleRoundedLines(t, 0.25f, 8, (Color){ 135, 85, 35, 255 });
        txtC(TextFormat("%d", i + 2), t.x + t.width / 2, t.y + 9, 28, BLACK);
    }

    for (i = 0; i < numPlayers; i++)
    {
        float y = cardY + 188.0f + i * 58.0f;
        Rectangle nameBox = { cx - 180.0f, y, 250.0f, 44.0f };
        Rectangle aiBox   = { cx + 85.0f,  y, 125.0f, 44.0f };
        int blank = isStringBlank(players[i].name);

        DrawCircleV((Vector2){ cx - 208.0f, y + 22.0f }, 14, playerColors[i]);
        drawTokenEmblem((Vector2){ cx - 208.0f, y + 22.0f }, i);

        DrawRectangleRounded(nameBox, 0.2f, 8, (editingNameIdx == i) ? WHITE : (blank ? (Color){ 255, 225, 225, 255 } : (Color){ 235, 224, 192, 255 }));
        DrawRectangleRoundedLines(nameBox, 0.2f, 8, blank ? RED : ((editingNameIdx == i) ? ORANGE : (Color){ 165, 135, 90, 255 }));

        if (blank && editingNameIdx != i)
            txt("Enter name...", nameBox.x + 12, nameBox.y + 11, 20, Fade(RED, 0.7f));
        else
            txt(TextFormat("%s%s", players[i].name, (editingNameIdx == i && ((int)(gTime * 3) % 2)) ? "_" : ""),
                nameBox.x + 12, nameBox.y + 10, 22, BLACK);

        DrawRectangleRounded(aiBox, 0.2f, 8, players[i].isAI ? SKYBLUE : (Color){ 110, 205, 110, 255 });
        txtC(players[i].isAI ? "CPU" : "HUMAN", aiBox.x + aiBox.width / 2, aiBox.y + 11, 20, BLACK);
    }

    {
        Rectangle startBtn = { cx - 265.0f, cardY + 436.0f, 195.0f, 54.0f };
        Rectangle scoreBtn = { cx - 55.0f,  cardY + 436.0f, 185.0f, 54.0f };
        Rectangle exitBtn  = { cx + 145.0f, cardY + 436.0f, 120.0f, 54.0f };

        DrawRectangleRounded(startBtn, 0.3f, 10, (Color){ 35, 145, 70, 255 });
        txtC("SELECT MAP >", startBtn.x + startBtn.width / 2, startBtn.y + 15, 21, WHITE);

        DrawRectangleRounded(scoreBtn, 0.3f, 10, (Color){ 215, 125, 30, 255 });
        txtC("HALL OF FAME", scoreBtn.x + scoreBtn.width / 2, scoreBtn.y + 15, 20, WHITE);

        DrawRectangleRounded(exitBtn, 0.3f, 10, (Color){ 200, 45, 55, 255 });
        txtC("EXIT", exitBtn.x + exitBtn.width / 2, exitBtn.y + 15, 22, WHITE);
    }

    txtC("Click name to edit  |  ENTER: map  |  B: BGM  |  ESC: exit", cx, cardY + 506.0f, 17, DARKGRAY);
    DrawLineEx((Vector2){ cx - 210.0f, cardY + 542.0f }, (Vector2){ cx + 210.0f, cardY + 542.0f }, 1.5f, Fade((Color){ 135, 85, 35, 255 }, 0.45f));
    txtC("Project made by Ranveer, Sarthak & Vidhan", cx, cardY + 558.0f, 20, (Color){ 120, 70, 20, 255 });
}

void drawHighScoresOverlay(void)
{
    float cx = SCREEN_W / 2.0f;
    float cardW = 580.0f, cardH = 540.0f;
    float cardX = cx - cardW / 2.0f, cardY = 90.0f;
    char lines[10][96];
    int count = 0, i;
    FILE *fp = fopen("winners.txt", "r");

    DrawRectangle(-2000, -2000, 6000, 6000, Fade(BLACK, 0.50f));
    DrawRectangleRounded((Rectangle){ cardX, cardY, cardW, cardH }, 0.08f, 12, (Color){ 248, 240, 215, 255 });
    DrawRectangleRoundedLines((Rectangle){ cardX, cardY, cardW, cardH }, 0.08f, 12, (Color){ 135, 85, 35, 255 });
    txtC("HALL OF FAME", cx, cardY + 26, 36, (Color){ 140, 85, 20, 255 });

    if (fp)
    {
        char buf[96];
        while (fgets(buf, sizeof(buf), fp))
        {
            buf[strcspn(buf, "\r\n")] = 0;
            if (count < 10) strcpy(lines[count++], buf);
            else
            {
                for (i = 0; i < 9; i++) strcpy(lines[i], lines[i + 1]);
                strcpy(lines[9], buf);
            }
        }
        fclose(fp);
    }

    if (count == 0)
        txtC("No winners recorded yet!", cx, cardY + 225, 24, DARKGRAY);
    else
    {
        for (i = 0; i < count; i++)
            txt(TextFormat("%d. %s", i + 1, lines[count - 1 - i]), cardX + 40, cardY + 88.0f + i * 35.0f, 20, BLACK);
    }

    {
        Rectangle backBtn = { cx - 100.0f, cardY + 462.0f, 200.0f, 48.0f };
        DrawRectangleRounded(backBtn, 0.3f, 10, RED);
        txtC("BACK", cx, backBtn.y + 12, 24, WHITE);
    }
}

/* ---------- EXIT CONFIRMATION SCREEN ---------- */
void drawExitConfirmOverlay(void)
{
    float cx = SCREEN_W / 2.0f, cy = SCREEN_H / 2.0f;
    float cardW = 540.0f, cardH = 320.0f;
    float cardX = cx - cardW / 2.0f, cardY = cy - cardH / 2.0f;
    Rectangle yesBtn = { cx - 210.0f, cardY + 185.0f, 190.0f, 54.0f };
    Rectangle noBtn  = { cx + 20.0f,  cardY + 185.0f, 190.0f, 54.0f };
    int hoverYes = CheckCollisionPointRec(gMouse, yesBtn);
    int hoverNo  = CheckCollisionPointRec(gMouse, noBtn);

    DrawRectangle(-2000, -2000, 6000, 6000, Fade(BLACK, 0.62f));
    DrawRectangleRounded((Rectangle){ cardX + 6, cardY + 10, cardW, cardH }, 0.08f, 12, Fade(BLACK, 0.45f));
    DrawRectangleRounded((Rectangle){ cardX, cardY, cardW, cardH }, 0.08f, 12, (Color){ 248, 240, 215, 255 });
    DrawRectangleRoundedLines((Rectangle){ cardX, cardY, cardW, cardH }, 0.08f, 12, (Color){ 135, 85, 35, 255 });

    DrawRectangleRounded((Rectangle){ cardX + 24, cardY + 20, cardW - 48, 56 }, 0.25f, 10, (Color){ 32, 82, 52, 255 });
    txtC("EXIT GAME?", cx, cardY + 32, 32, GOLD);

    txtC("Are you sure you want to quit", cx, cardY + 102, 23, BLACK);
    txtC("Snake & Ladder?", cx, cardY + 132, 23, BLACK);

    DrawRectangleRounded(yesBtn, 0.3f, 10, hoverYes ? (Color){ 230, 55, 65, 255 } : (Color){ 195, 40, 50, 255 });
    txtC("YES, EXIT", yesBtn.x + yesBtn.width / 2, yesBtn.y + 15, 22, WHITE);

    DrawRectangleRounded(noBtn, 0.3f, 10, hoverNo ? (Color){ 45, 175, 85, 255 } : (Color){ 35, 145, 70, 255 });
    txtC("NO, STAY", noBtn.x + noBtn.width / 2, noBtn.y + 15, 22, WHITE);

    txtC("Project made by Ranveer, Sarthak & Vidhan", cx, cardY + 268.0f, 18, (Color){ 120, 70, 20, 255 });
}

/* ---------- ERROR SCREEN OVERLAY ---------- */
void drawErrorOverlay(void)
{
    float cx = SCREEN_W / 2.0f, cy = SCREEN_H / 2.0f;
    float cardW = 620.0f, cardH = 340.0f;
    float cardX = cx - cardW / 2.0f, cardY = cy - cardH / 2.0f;
    Rectangle okBtn = { cx - 125.0f, cardY + 245.0f, 250.0f, 52.0f };
    int hover = CheckCollisionPointRec(gMouse, okBtn);

    DrawRectangle(-2000, -2000, 6000, 6000, Fade(BLACK, 0.68f));
    DrawRectangleRounded((Rectangle){ cardX + 6, cardY + 10, cardW, cardH }, 0.08f, 12, Fade(BLACK, 0.5f));
    DrawRectangleRounded((Rectangle){ cardX, cardY, cardW, cardH }, 0.08f, 12, (Color){ 255, 242, 242, 255 });
    DrawRectangleRoundedLines((Rectangle){ cardX, cardY, cardW, cardH }, 0.08f, 12, RED);

    /* Red warning header */
    DrawRectangleRounded((Rectangle){ cardX + 20, cardY + 18, cardW - 40, 56 }, 0.25f, 10, (Color){ 185, 30, 40, 255 });
    txtC(TextFormat("ERROR  [%s]", errorCode), cx, cardY + 31, 28, WHITE);

    txtC(errorTitle, cx, cardY + 95, 26, MAROON);

    /* Word-wrapped / centered detail box */
    DrawRectangleRounded((Rectangle){ cardX + 28, cardY + 135, cardW - 56, 88 }, 0.2f, 8, Fade(RED, 0.08f));
    txt(errorDetail, cardX + 44, cardY + 150, 20, BLACK);

    DrawRectangleRounded(okBtn, 0.3f, 10, hover ? (Color){ 225, 50, 60, 255 } : (Color){ 185, 30, 40, 255 });
    txtC(errorIsFatal ? "EXIT GAME" : "OK, FIX IT", okBtn.x + okBtn.width / 2, okBtn.y + 14, 22, WHITE);
}

void drawPauseOverlay(void)
{
    float cx = SCREEN_W / 2.0f, cy = SCREEN_H / 2.0f;
    const char *opts[5] = { "RESUME", "RESTART MATCH", "CHANGE MAP", "MAIN MENU", "EXIT GAME" };
    int i;
    DrawRectangle(-2000, -2000, 6000, 6000, Fade(BLACK, 0.55f));
    DrawRectangleRounded((Rectangle){ cx - 220, cy - 205, 440, 415 }, 0.1f, 12, RAYWHITE);
    txtC("PAUSED", cx, cy - 180, 38, DARKBLUE);

    for (i = 0; i < 5; i++)
    {
        Rectangle r = { cx - 160, cy - 115 + i * 58.0f, 320, 46 };
        int hover = CheckCollisionPointRec(gMouse, r);
        Color btnCol = (i == 4) ? (hover ? RED : MAROON) : (hover ? SKYBLUE : LIGHTGRAY);
        DrawRectangleRounded(r, 0.25f, 10, btnCol);
        txtC(opts[i], cx, r.y + 11, 21, (i == 4) ? WHITE : BLACK);
    }
}

void drawWinnerOverlay(void)
{
    float s = easeOutBack(winnerT / 0.6f);
    float a = winnerT * 2.0f; if (a > 1) a = 1;
    float cx = SCREEN_W / 2.0f, cy = SCREEN_H / 2.0f;
    int i, mostSnakesIdx = 0, bestLadderIdx = 0, mostTravelIdx = 0;

    for (i = 1; i < numPlayers; i++)
    {
        if (players[i].snakesBitten > players[mostSnakesIdx].snakesBitten) mostSnakesIdx = i;
        if (players[i].longestLadder > players[bestLadderIdx].longestLadder) bestLadderIdx = i;
        if (players[i].squaresTraveled > players[mostTravelIdx].squaresTraveled) mostTravelIdx = i;
    }

    DrawRectangle(-2000, -2000, 6000, 6000, Fade(BLACK, 0.50f * a));
    DrawRectangleRounded((Rectangle){ cx - 350 * s, cy - 220 * s, 700 * s, 440 * s }, 0.1f, 14, Fade(RAYWHITE, 0.97f));
    txtC("WINNER!", cx, cy - 200 * s, 60 * s, GOLD);
    txtC(players[cur].name, cx, cy - 125 * s, 38 * s, playerColors[cur]);
    txtC(TextFormat("Reached 100 in %d rolls", players[cur].rolls), cx, cy - 78 * s, 23 * s, DARKGRAY);

    DrawRectangleRounded((Rectangle){ cx - 310 * s, cy - 35 * s, 620 * s, 155 * s }, 0.12f, 10, Fade(LIGHTGRAY, 0.45f));
    txtC("MATCH HIGHLIGHTS", cx, cy - 24 * s, 20 * s, DARKBLUE);
    txtC(TextFormat("Most Snakes Bitten: %s (%d)", players[mostSnakesIdx].name, players[mostSnakesIdx].snakesBitten),
         cx, cy + 8 * s, 19 * s, RED);
    txtC(TextFormat("Longest Ladder Climbed: %s (+%d sq)", players[bestLadderIdx].name, players[bestLadderIdx].longestLadder),
         cx, cy + 40 * s, 19 * s, DARKGREEN);
    txtC(TextFormat("Most Distance Traveled: %s (%d sq)", players[mostTravelIdx].name, players[mostTravelIdx].squaresTraveled),
         cx, cy + 72 * s, 19 * s, DARKBLUE);

    if (winnerT >= 0.5f)
    {
        int hovAgain = CheckCollisionPointRec(gMouse, playAgainBtn);
        int hovMenu  = CheckCollisionPointRec(gMouse, winnerMenuBtn);
        DrawRectangleRounded(playAgainBtn, 0.3f, 10, hovAgain ? (Color){ 40, 175, 85, 255 } : (Color){ 30, 140, 65, 255 });
        txtC("PLAY AGAIN", playAgainBtn.x + playAgainBtn.width / 2, playAgainBtn.y + 14, 22, WHITE);

        DrawRectangleRounded(winnerMenuBtn, 0.3f, 10, hovMenu ? SKYBLUE : DARKBLUE);
        txtC("MAIN MENU", winnerMenuBtn.x + winnerMenuBtn.width / 2, winnerMenuBtn.y + 14, 22, WHITE);
    }
    else
    {
        txtC("Press R / SPACE or tap buttons", cx, cy + 155 * s, 20 * s, GRAY);
    }
}

/* ---------- main loop ---------- */
int main(void)
{
    int i;
    Camera2D cam = { 0 };

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(WINDOW_W, WINDOW_H, "Snake and Ladder");
    SetExitKey(KEY_NULL);
    SetWindowMinSize(640, 360);
    SetTargetFPS(60);
    srand((unsigned int)time(NULL));

    initProceduralAudio();
    loadGameFont();
    initDefaultPlayers();
    loadMap(0);

    while (!WindowShouldClose() && !shouldExitApp)
    {
        float rawDt = GetFrameTime();
        float dt = rawDt * (state == STATE_GAME_OVER ? 1.0f : gameSpeed);
        float scale = fminf((float)GetScreenWidth() / SCREEN_W, (float)GetScreenHeight() / SCREEN_H);
        int clickedRoll;
        gTime = (float)GetTime();

        if (audioReady)
        {
            if (!isBgmMuted && !IsSoundPlaying(bgmLoop)) PlaySound(bgmLoop);
            else if (isBgmMuted && IsSoundPlaying(bgmLoop)) StopSound(bgmLoop);
        }

        cam.zoom = scale;
        cam.offset = (Vector2){ (GetScreenWidth() - SCREEN_W * scale) * 0.5f, (GetScreenHeight() - SCREEN_H * scale) * 0.5f };
        cam.target = (Vector2){ 0, 0 };
        cam.rotation = 0;

        if (shakeTimer > 0)
        {
            shakeTimer -= rawDt;
            cam.offset.x += frand(-8.0f, 8.0f);
            cam.offset.y += frand(-8.0f, 8.0f);
        }

        {
            Vector2 rawInput = (GetTouchPointCount() > 0) ? GetTouchPosition(0) : GetMousePosition();
            gMouse = GetScreenToWorld2D(rawInput, cam);
        }

        if (IsKeyPressed(KEY_F11)) ToggleFullscreen();
        if (IsKeyPressed(KEY_M)) isMuted = !isMuted;
        if (IsKeyPressed(KEY_B)) isBgmMuted = !isBgmMuted;
        if (IsKeyPressed(KEY_TAB)) gameSpeed = (gameSpeed > 1.5f) ? 1.0f : 2.0f;

        if ((IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P)) &&
            state >= STATE_WAIT_ROLL && state <= STATE_SLIDING)
        {
            isPaused = !isPaused;
            playSfx(sndClick);
        }

        if (isPaused)
        {
            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
            {
                float cx = SCREEN_W / 2.0f, cy = SCREEN_H / 2.0f;
                for (i = 0; i < 5; i++)
                {
                    Rectangle r = { cx - 160, cy - 115 + i * 58.0f, 320, 46 };
                    if (CheckCollisionPointRec(gMouse, r))
                    {
                        playSfx(sndClick);
                        isPaused = 0;
                        if (i == 1) { resetGame(); state = STATE_WAIT_ROLL; }
                        else if (i == 2) state = STATE_MAP_SELECT;
                        else if (i == 3) state = STATE_MENU;
                        else if (i == 4) { prevStateBeforeModal = STATE_WAIT_ROLL; state = STATE_EXIT_CONFIRM; }
                    }
                }
            }
            goto render_frame;
        }

        if (state >= STATE_WAIT_ROLL && state <= STATE_SLIDING && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        {
            if (CheckCollisionPointRec(gMouse, speedBtn)) { gameSpeed = (gameSpeed > 1.5f) ? 1.0f : 2.0f; playSfx(sndClick); }
            if (CheckCollisionPointRec(gMouse, muteBtn))  { isMuted = !isMuted; playSfx(sndClick); }
            if (CheckCollisionPointRec(gMouse, bgmBtn))   { isBgmMuted = !isBgmMuted; playSfx(sndClick); }
            if (CheckCollisionPointRec(gMouse, pauseBtn)) { isPaused = 1; playSfx(sndClick); }
        }

        clickedRoll = (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(gMouse, rollBtn));

        /* ----- update ----- */
        if (mapFade > 0) mapFade -= rawDt * 3.0f;
        if (dicePop > 0) { dicePop -= dt * 2.5f; if (dicePop < 0) dicePop = 0; }
        for (i = 0; i < numPlayers; i++)
            dispBar[i] += (players[i].position - dispBar[i]) * fminf(1.0f, dt * 6.0f);
        updateParticles(dt);
        updateFloaters(dt);

        switch (state)
        {
        case STATE_MENU:
        {
            float cx = SCREEN_W / 2.0f;
            float cardY = 50.0f;
            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
            {
                editingNameIdx = -1;
                for (i = 0; i < 3; i++)
                {
                    Rectangle t = { cx - 135.0f + i * 95.0f, cardY + 124.0f, 75.0f, 46.0f };
                    if (CheckCollisionPointRec(gMouse, t)) { numPlayers = i + 2; playSfx(sndClick); }
                }
                for (i = 0; i < numPlayers; i++)
                {
                    float y = cardY + 188.0f + i * 58.0f;
                    Rectangle nameBox = { cx - 180.0f, y, 250.0f, 44.0f };
                    Rectangle aiBox   = { cx + 85.0f,  y, 125.0f, 44.0f };
                    if (CheckCollisionPointRec(gMouse, nameBox)) { editingNameIdx = i; playSfx(sndClick); }
                    if (CheckCollisionPointRec(gMouse, aiBox))   { players[i].isAI = !players[i].isAI; playSfx(sndClick); }
                }
                if (CheckCollisionPointRec(gMouse, (Rectangle){ cx - 265.0f, cardY + 436.0f, 195.0f, 54.0f }))
                {
                    playSfx(sndClick);
                    if (validatePlayersBeforeStart())
                        state = STATE_MAP_SELECT;
                }
                if (CheckCollisionPointRec(gMouse, (Rectangle){ cx - 55.0f, cardY + 436.0f, 185.0f, 54.0f }))
                {
                    playSfx(sndClick);
                    state = STATE_HIGHSCORES;
                }
                if (CheckCollisionPointRec(gMouse, (Rectangle){ cx + 145.0f, cardY + 436.0f, 120.0f, 54.0f }))
                {
                    playSfx(sndClick);
                    prevStateBeforeModal = STATE_MENU;
                    state = STATE_EXIT_CONFIRM;
                }
            }

            if (editingNameIdx >= 0)
            {
                int key = GetCharPressed();
                int len = (int)strlen(players[editingNameIdx].name);
                while (key > 0)
                {
                    if ((key >= 32) && (key <= 125) && (len < 16))
                    {
                        players[editingNameIdx].name[len++] = (char)key;
                        players[editingNameIdx].name[len] = '\0';
                    }
                    key = GetCharPressed();
                }
                if (IsKeyPressed(KEY_BACKSPACE) && len > 0)
                    players[editingNameIdx].name[len - 1] = '\0';
                if (IsKeyPressed(KEY_ENTER)) editingNameIdx = -1;
            }
            else
            {
                if (IsKeyPressed(KEY_TWO))   numPlayers = 2;
                if (IsKeyPressed(KEY_THREE)) numPlayers = 3;
                if (IsKeyPressed(KEY_FOUR))  numPlayers = 4;
                if (IsKeyPressed(KEY_ENTER))
                {
                    playSfx(sndClick);
                    if (validatePlayersBeforeStart())
                        state = STATE_MAP_SELECT;
                }
                if (IsKeyPressed(KEY_ESCAPE))
                {
                    playSfx(sndClick);
                    prevStateBeforeModal = STATE_MENU;
                    state = STATE_EXIT_CONFIRM;
                }
            }
            break;
        }

        case STATE_HIGHSCORES:
            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE))
            {
                playSfx(sndClick);
                state = STATE_MENU;
            }
            break;

        case STATE_EXIT_CONFIRM:
        {
            float cx = SCREEN_W / 2.0f, cy = SCREEN_H / 2.0f;
            float cardY = cy - 160.0f;
            Rectangle yesBtn = { cx - 210.0f, cardY + 185.0f, 190.0f, 54.0f };
            Rectangle noBtn  = { cx + 20.0f,  cardY + 185.0f, 190.0f, 54.0f };

            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_Y) ||
                (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(gMouse, yesBtn)))
            {
                playSfx(sndClick);
                shouldExitApp = 1;
            }
            else if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_N) || IsKeyPressed(KEY_BACKSPACE) ||
                     (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(gMouse, noBtn)))
            {
                playSfx(sndClick);
                state = prevStateBeforeModal;
            }
            break;
        }

        case STATE_ERROR:
        {
            float cx = SCREEN_W / 2.0f, cy = SCREEN_H / 2.0f;
            float cardY = cy - 170.0f;
            Rectangle okBtn = { cx - 125.0f, cardY + 245.0f, 250.0f, 52.0f };

            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ESCAPE) ||
                (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(gMouse, okBtn)))
            {
                playSfx(sndClick);
                if (errorIsFatal) shouldExitApp = 1;
                else state = prevStateBeforeModal;
            }
            break;
        }

        case STATE_MAP_SELECT:
            if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) { loadMap((mapIndex + 1) % NUM_MAPS); playSfx(sndClick); }
            if (IsKeyPressed(KEY_LEFT)  || IsKeyPressed(KEY_A)) { loadMap((mapIndex + NUM_MAPS - 1) % NUM_MAPS); playSfx(sndClick); }
            for (i = 0; i < NUM_MAPS; i++)
            {
                if (IsKeyPressed(KEY_ONE + i)) { loadMap(i); playSfx(sndClick); }
                if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(gMouse, mapButtonRect(i)) && i != mapIndex)
                { loadMap(i); playSfx(sndClick); }
            }
            if (mapIndex == 4 && (IsKeyPressed(KEY_E) ||
                (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(gMouse, (Rectangle){ PANEL_X, 512, 250, 46 }))))
            {
                sandboxFirstSq = -1;
                playSfx(sndClick);
                state = STATE_SANDBOX_EDIT;
            }
            if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressed(KEY_ESCAPE) ||
                (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(gMouse, mapBackBtn)))
            { playSfx(sndClick); state = STATE_MENU; }
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(gMouse, mapStartBtn)))
            {
                playSfx(sndClick);
                resetGame();
                state = STATE_WAIT_ROLL;
            }
            break;

        case STATE_SANDBOX_EDIT:
            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
            {
                int clickedSq = xyToSquare(gMouse);
                if (clickedSq == 1 || clickedSq == BOARD_SIZE)
                {
                    triggerError("ERR_SANDBOX_TILE", "Protected Square",
                                 "Square 1 (START) and Square 100 (FINISH) cannot have snakes or ladders.", 0);
                }
                else if (clickedSq > 1 && clickedSq < BOARD_SIZE)
                {
                    if (sandboxFirstSq < 0)
                    {
                        int removed = 0;
                        for (i = 0; i < maps[4].nLadders; i++)
                        {
                            if (maps[4].ladders[i][0] == clickedSq)
                            {
                                maps[4].ladders[i][0] = maps[4].ladders[maps[4].nLadders - 1][0];
                                maps[4].ladders[i][1] = maps[4].ladders[maps[4].nLadders - 1][1];
                                maps[4].nLadders--;
                                removed = 1;
                                break;
                            }
                        }
                        for (i = 0; !removed && i < maps[4].nSnakes; i++)
                        {
                            if (maps[4].snakes[i][0] == clickedSq)
                            {
                                maps[4].snakes[i][0] = maps[4].snakes[maps[4].nSnakes - 1][0];
                                maps[4].snakes[i][1] = maps[4].snakes[maps[4].nSnakes - 1][1];
                                maps[4].nSnakes--;
                                removed = 1;
                                break;
                            }
                        }
                        if (removed) { loadMap(4); playSfx(sndSnake); }
                        else { sandboxFirstSq = clickedSq; playSfx(sndClick); }
                    }
                    else if (clickedSq != sandboxFirstSq)
                    {
                        if (clickedSq > sandboxFirstSq)
                        {
                            if (maps[4].nLadders >= 12)
                                triggerError("ERR_SANDBOX_LIMIT", "Max Ladders Reached",
                                             "A map can have at most 12 ladders. Remove an existing ladder first.", 0);
                            else
                            {
                                maps[4].ladders[maps[4].nLadders][0] = sandboxFirstSq;
                                maps[4].ladders[maps[4].nLadders][1] = clickedSq;
                                maps[4].nLadders++;
                                playSfx(sndLadder);
                            }
                        }
                        else if (clickedSq < sandboxFirstSq)
                        {
                            if (maps[4].nSnakes >= 12)
                                triggerError("ERR_SANDBOX_LIMIT", "Max Snakes Reached",
                                             "A map can have at most 12 snakes. Remove an existing snake first.", 0);
                            else
                            {
                                maps[4].snakes[maps[4].nSnakes][0] = sandboxFirstSq;
                                maps[4].snakes[maps[4].nSnakes][1] = clickedSq;
                                maps[4].nSnakes++;
                                playSfx(sndSnake);
                            }
                        }
                        sandboxFirstSq = -1;
                        loadMap(4);
                    }
                    else
                    {
                        sandboxFirstSq = -1;
                    }
                }
                if (CheckCollisionPointRec(gMouse, (Rectangle){ PANEL_X, 535, 220, 50 }))
                {
                    maps[4].nLadders = 0;
                    maps[4].nSnakes = 0;
                    sandboxFirstSq = -1;
                    loadMap(4);
                    playSfx(sndClick);
                }
                if (CheckCollisionPointRec(gMouse, (Rectangle){ PANEL_X + 240, 535, 240, 50 }))
                {
                    playSfx(sndClick);
                    state = STATE_MAP_SELECT;
                }
            }
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE))
            {
                playSfx(sndClick);
                state = STATE_MAP_SELECT;
            }
            break;

        case STATE_WAIT_ROLL:
            if (players[cur].isAI)
            {
                aiTimer -= dt;
                if (aiTimer <= 0)
                {
                    int pos = players[cur].position;
                    if (players[cur].charges > 0 && pos > 0 && pos < BOARD_SIZE &&
                        (board[pos + 1] > pos + 1 || pos + 1 == BOARD_SIZE))
                    {
                        triggerTacticalNudge(1);
                    }
                    else
                    {
                        rollTimer = 0; faceTimer = 0;
                        state = STATE_DICE_ROLLING;
                    }
                }
            }
            else
            {
                int pos = players[cur].position;
                if (players[cur].charges > 0 && pos > 0)
                {
                    if ((IsKeyPressed(KEY_LEFT) || (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(gMouse, nudgeMinusBtn))) && pos > 1)
                    {
                        triggerTacticalNudge(-1);
                        break;
                    }
                    if ((IsKeyPressed(KEY_RIGHT) || (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(gMouse, nudgePlusBtn))) && pos < BOARD_SIZE)
                    {
                        triggerTacticalNudge(1);
                        break;
                    }
                }
                if (IsKeyPressed(KEY_SPACE) || clickedRoll)
                {
                    rollTimer = 0; faceTimer = 0;
                    state = STATE_DICE_ROLLING;
                }
            }
            break;

        case STATE_DICE_ROLLING:
            rollTimer += dt;
            faceTimer += dt;
            if (faceTimer > 0.085f)
            {
                shownFace = rollDice();
                faceTimer = 0;
                if (audioReady) SetSoundPitch(sndTick, frand(0.90f, 1.15f));
                playSfx(sndTick);
            }
            if (rollTimer >= 0.8f)
            {
                char buf[96];
                int projected;
                dice = rollDice();
                shownFace = dice;
                dicePop = 1.0f;
                players[cur].rolls++;

                projected = players[cur].position + dice;
                if (players[cur].isAI && players[cur].charges > 0 &&
                    projected <= BOARD_SIZE && board[projected] < projected)
                {
                    players[cur].charges--;
                    snprintf(buf, sizeof(buf), "CPU REROLLS to dodge snake on %d!", projected);
                    pushLog(buf, ORANGE);
                    spawnFloater(squareCenter(players[cur].position), "CPU REROLL!", ORANGE);
                    rollTimer = 0; faceTimer = 0;
                    break;
                }

                if (!players[cur].isAI && players[cur].charges > 0)
                {
                    snprintf(buf, sizeof(buf), "%s rolled %d (MOVE NOW or REROLL)", players[cur].name, dice);
                    pushLog(buf, playerColors[cur]);
                    confirmTimer = REROLL_WINDOW;
                    state = STATE_CONFIRM_ROLL;
                }
                else
                {
                    commitDiceRoll();
                }
            }
            break;

        case STATE_CONFIRM_ROLL:
            confirmTimer -= rawDt;
            if ((IsKeyPressed(KEY_R) || (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(gMouse, rerollBtn))) &&
                players[cur].charges > 0)
            {
                char buf[96];
                players[cur].charges--;
                playSfx(sndSpecial);
                snprintf(buf, sizeof(buf), "TACTICAL REROLL! %s rerolls (%d left)", players[cur].name, players[cur].charges);
                pushLog(buf, ORANGE);
                spawnFloater(squareCenter(players[cur].position), "REROLL!", ORANGE);
                rollTimer = 0; faceTimer = 0;
                state = STATE_DICE_ROLLING;
            }
            else if (confirmTimer <= 0.0f || IsKeyPressed(KEY_SPACE) || clickedRoll)
            {
                commitDiceRoll();
            }
            break;

        case STATE_MOVING:
            stepT += dt / 0.20f;
            if (stepT >= 1.0f)
            {
                players[cur].position = stepTo;
                players[cur].squaresTraveled++;
                playSfx(sndHop);
                burst(squareCenter(stepTo), 5, Fade(playerColors[cur], 0.9f), 70.0f);
                stepsLeft--;
                if (stepsLeft <= 0)
                {
                    resolveLandingTile(1);
                }
                else
                {
                    stepFrom = stepTo;
                    stepTo = stepFrom + 1;
                    stepT = 0;
                }
            }
            break;

        case STATE_HITSTOP:
            hitStopTimer -= dt;
            if (hitStopTimer <= 0) state = STATE_SLIDING;
            break;

        case STATE_SLIDING:
            slideT += dt / 0.85f;
            {
                float e = easeInOut(slideT);
                Vector2 g = (slidingSnakeId >= 0)
                            ? evalSnakeCurve(squareCenter(slideFrom), squareCenter(slideTo), e)
                            : lerpV(squareCenter(slideFrom), squareCenter(slideTo), e);
                spawnParticle(g, (Vector2){ frand(-30, 30), frand(-30, 30) }, 0.5f, 4.0f, playerColors[cur], 0);
            }
            if (slideT >= 1.0f)
            {
                players[cur].position = slideTo;
                burst(squareCenter(slideTo), 24, (slideTo > slideFrom) ? GOLD : LIGHTGRAY, 220.0f);
                finishMove();
            }
            break;

        case STATE_GAME_OVER:
            winnerT += rawDt;
            confT += rawDt;
            while (confT > 0.04f) { confT -= 0.04f; confettiPiece(); }
            if (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_SPACE) ||
                (winnerT >= 0.5f && IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(gMouse, winnerMenuBtn)))
            {
                playSfx(sndClick);
                state = STATE_MENU;
            }
            else if (winnerT >= 0.5f && IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(gMouse, playAgainBtn))
            {
                playSfx(sndClick);
                resetGame();
                state = STATE_WAIT_ROLL;
            }
            break;
        }

render_frame:
        /* ----- draw ----- */
        BeginDrawing();
        ClearBackground(maps[mapIndex].bg);
        BeginMode2D(cam);

        if (state == STATE_MENU)
        {
            drawMenuOverlay();
        }
        else if (state == STATE_HIGHSCORES)
        {
            drawMenuOverlay();
            drawHighScoresOverlay();
        }
        else if (state == STATE_EXIT_CONFIRM)
        {
            if (prevStateBeforeModal == STATE_MENU)
                drawMenuOverlay();
            else
            {
                drawMapWeather();
                drawBoard();
                drawTokens();
                drawPanel();
            }
            drawExitConfirmOverlay();
        }
        else if (state == STATE_ERROR)
        {
            if (prevStateBeforeModal == STATE_MENU)
                drawMenuOverlay();
            else if (prevStateBeforeModal == STATE_MAP_SELECT)
            {
                drawMapWeather();
                drawBoard();
                drawMapSelect();
            }
            else if (prevStateBeforeModal == STATE_SANDBOX_EDIT)
            {
                drawMapWeather();
                drawBoard();
                drawSandboxEditorPanel();
            }
            else
            {
                drawMapWeather();
                drawBoard();
                drawTokens();
                drawPanel();
            }
            drawErrorOverlay();
        }
        else if (state == STATE_MAP_SELECT)
        {
            drawMapWeather();
            drawBoard();
            drawMapSelect();
        }
        else if (state == STATE_SANDBOX_EDIT)
        {
            drawMapWeather();
            drawBoard();
            drawSandboxEditorPanel();
        }
        else
        {
            drawMapWeather();
            drawBoard();
            drawTokens();
            drawPanel();
        }

        drawParticles();
        drawFloaters();

        if (state == STATE_GAME_OVER) drawWinnerOverlay();
        if (isPaused)                 drawPauseOverlay();
        if (mapFade > 0) DrawRectangle(-2000, -2000, 6000, 6000, Fade(RAYWHITE, mapFade * 0.7f));

        EndMode2D();
        EndDrawing();
    }

    if (gHasFont) UnloadFont(gFont);
    unloadProceduralAudio();
    CloseWindow();
    return 0;
}
