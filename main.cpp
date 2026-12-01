// Bloons TD — SDL3 mock-up (assignment 2, part 2)
//
// A scripted, hard-coded scene: no game logic and no user input.
// Everything on screen is a pure function of the frame counter: the script lives in
// constant tables, and draw(frame) asks them "where is everything right now?".
// Nothing accumulates between frames, so any frame can be drawn on its own.
//
// Scene (~29 s):
//   Round 1 - the player buys a Dart Monkey and a Bomb Cannon and presses Start.
//             2 red, 2 blue and 2 yellow bloons are popped. Round bonus +$100.
//   Round 2 - the player buys a second monkey and presses Start again.
//             4 black bloons: each splits into 4 yellows -> 8 blues -> 8 reds,
//             and the cannon clears every generation with one area bomb.
// Every hit pops one layer and pays $1. No bloon escapes.

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>

// Everything except main() has internal linkage, so the names cannot clash with
// other .cpp files compiled into the same course project (mm.cpp, branch.cpp).
namespace {

// ============================================================================
// 1. Screen, timing and layout
// ============================================================================

constexpr int SCREEN_W = 1280;
constexpr int SCREEN_H = 720;
constexpr Uint64 FRAME_MS = 1000 / 60;            // ~60 FPS

#ifdef BLOONS_DEBUG_START_FRAME                    // e.g. -DBLOONS_DEBUG_START_FRAME=1100
constexpr int START_FRAME = BLOONS_DEBUG_START_FRAME;
#else
constexpr int START_FRAME = 0;
#endif

// Sidebar (the map image reserves x >= 961 for the UI)
constexpr SDL_FRect STATS_PANEL{980, 16, 280, 200};
constexpr SDL_FRect SHOP_PANEL{980, 232, 280, 250};
constexpr SDL_FRect START_BUTTON{1021, 510, 198, 96};
constexpr SDL_FRect BANNER{300, 295, 360, 130};    // message panel over the map
constexpr float SHOP_ICON = 80.0f;
constexpr SDL_FPoint SHOP_MONKEY{1062, 345};       // icon centers inside the shop panel
constexpr SDL_FPoint SHOP_CANNON{1178, 345};
constexpr SDL_FPoint CURSOR_REST{1120, 660};       // where the cursor waits

constexpr SDL_Color TEXT_COLOR{70, 40, 20, 255};   // dark brown on the parchment panels
constexpr float TEXT_SCALE = 2.0f;                 // 8x8 debug font drawn at 16x16
constexpr float CHAR_W = 8.0f * TEXT_SCALE;

// On-map sprite sizes
constexpr float TOWER_SIZE = 80.0f;
constexpr float BLOON_SIZE = 44.0f;

// ============================================================================
// 2. Script timeline (frames) — the single source of truth for every table below
// ============================================================================

constexpr int MONKEY1_PICK  = 100;   // cursor clicks the monkey in the shop
constexpr int MONKEY1_PLACE = 170;   // cursor clicks the map: monkey placed
constexpr int CANNON_PICK   = 240;
constexpr int CANNON_PLACE  = 310;
constexpr int START_CLICK_1 = 370;   // cursor clicks Start: round 1
constexpr int ROUND1_T      = 390;   // first bloon of round 1 (round 1 rows are relative to it)
constexpr int MONKEY2_PICK  = 960;   // between the rounds: buy a second monkey
constexpr int MONKEY2_PLACE = 1020;
constexpr int START_CLICK_2 = 1080;  // cursor clicks Start: round 2
constexpr int ROUND2_T      = 1100;  // first black bloon of round 2

constexpr int CLICK_FRAMES  = 10;    // how long a click / pressed button is shown
constexpr int BANNER_FRAMES = 80;    // how long the "round complete" message stays

constexpr int START_MONEY = 650;
constexpr int START_LIVES = 100;

// ============================================================================
// 3. Constant game data
// ============================================================================

// --- Bloon layers ---
enum Layer { RED, BLUE, YELLOW, BLACK, LAYER_COUNT };

struct LayerDef {
    SDL_Color color;       // tint applied to the white bloon sprite
    float speed;           // pixels per frame along the path
};

constexpr LayerDef LAYERS[] = {
    /* RED    */ {{230,  40,  40, 255}, 1.6f},
    /* BLUE   */ {{ 50, 130, 240, 255}, 2.0f},
    /* YELLOW */ {{250, 215,  40, 255}, 2.8f},
    /* BLACK  */ {{ 45,  45,  55, 255}, 2.2f},
};
static_assert(std::size(LAYERS) == LAYER_COUNT, "one row per layer");

// --- Tower kinds (shop data) and the three towers the scripted player places ---
enum TowerKind { MONKEY, CANNON, TOWER_KINDS };

struct TowerKindDef {
    int cost;
    float range;           // every target is inside this radius (checked in validateScript)
    float shotSpeed;       // projectile speed, pixels per frame
    float splash;          // 0 = single target, otherwise the explosion radius
};

constexpr TowerKindDef KINDS[TOWER_KINDS] = {
    /* MONKEY */ {200, 170, 14, 0},
    /* CANNON */ {350, 170,  8, 70},
};

enum TowerId { MONKEY_1, CANNON_1, MONKEY_2, TOWER_COUNT };

struct Tower {
    TowerKind kind;
    int pickFrame, placeFrame;   // clicked in the shop / dropped on the map
    SDL_FPoint pos;
};

constexpr Tower TOWERS[TOWER_COUNT] = {
    /* MONKEY_1 */ {MONKEY, MONKEY1_PICK, MONKEY1_PLACE, {75, 250}},    // left of the entrance
    /* CANNON_1 */ {CANNON, CANNON_PICK,  CANNON_PLACE,  {420, 340}},   // between two path bends
    /* MONKEY_2 */ {MONKEY, MONKEY2_PICK, MONKEY2_PLACE, {125, 455}},   // below the entrance
};

// --- Path center line, traced from map.png (tools/trace_path.py), ~24 px apart ---
constexpr SDL_FPoint PATH[] = {
    {0,360}, {24,361}, {48,362}, {72,361}, {96,357}, {118,350}, {137,335}, {149,314},
    {154,291}, {157,267}, {157,243}, {158,219}, {159,195}, {164,171}, {173,149}, {187,130},
    {204,113}, {226,103}, {249,99}, {273,99}, {297,104}, {318,114}, {337,129}, {351,148},
    {361,170}, {367,193}, {368,217}, {365,241}, {359,264}, {350,286}, {338,307}, {325,328},
    {311,347}, {297,366}, {283,386}, {269,405}, {256,425}, {246,447}, {240,470}, {239,494},
    {242,518}, {251,540}, {264,561}, {279,579}, {298,594}, {320,604}, {343,609}, {367,608},
    {391,604}, {413,595}, {432,580}, {450,564}, {464,544}, {474,523}, {482,500}, {488,477},
    {492,453}, {496,430}, {498,406}, {500,382}, {501,358}, {502,334}, {501,310}, {502,286},
    {505,262}, {509,238}, {513,215}, {519,191}, {528,169}, {540,149}, {557,131}, {576,117},
    {598,108}, {622,104}, {646,106}, {669,112}, {689,125}, {706,142}, {719,162}, {728,185},
    {732,208}, {732,232}, {728,256}, {720,279}, {711,301}, {699,322}, {686,342}, {674,362},
    {661,383}, {649,404}, {638,425}, {629,447}, {623,470}, {621,494}, {622,518}, {627,542},
    {636,564}, {649,584}, {667,600}, {688,611}, {711,618}, {735,621}, {759,620}, {782,614},
    {802,602}, {819,584}, {830,563}, {836,540}, {839,516}, {840,492}, {840,468}, {842,444},
    {847,421}, {856,398}, {871,380}, {891,368}, {914,361}, {937,354}, {960,352},
};
constexpr int PATH_N = static_cast<int>(std::size(PATH));

// ============================================================================
// 4. The script
// ============================================================================

// --- Cursor: key poses; the cursor glides between consecutive keys ---
// click = true: the click sprite is shown for CLICK_FRAMES from that key's frame.
struct CursorKey {
    int frame;
    SDL_FPoint pos;
    bool click;
};

constexpr SDL_FPoint START_CENTER{START_BUTTON.x + START_BUTTON.w / 2, START_BUTTON.y + START_BUTTON.h / 2};

constexpr CursorKey CURSOR_KEYS[] = {
    {0,             CURSOR_REST, false},
    {40,            CURSOR_REST, false},
    {MONKEY1_PICK,  SHOP_MONKEY, true},                    // round 1: buy a monkey...
    {MONKEY1_PLACE, TOWERS[MONKEY_1].pos, true},           // ...and drop it on the map
    {190,           {TOWERS[MONKEY_1].pos.x + 40, TOWERS[MONKEY_1].pos.y + 40}, false},
    {CANNON_PICK,   SHOP_CANNON, true},                    // buy the cannon...
    {CANNON_PLACE,  TOWERS[CANNON_1].pos, true},           // ...and drop it
    {START_CLICK_1, START_CENTER, true},                   // start round 1
    {430,           CURSOR_REST, false},
    {900,           CURSOR_REST, false},
    {MONKEY2_PICK,  SHOP_MONKEY, true},                    // between rounds: a second monkey
    {MONKEY2_PLACE, TOWERS[MONKEY_2].pos, true},
    {START_CLICK_2, START_CENTER, true},                   // start round 2
    {1130,          CURSOR_REST, false},
};

// --- Bloons and shots ---
// A "segment" is one bloon in one layer, from the moment it appears until the shot that
// pops it. A root segment spawns at the path start; a child appears where its parent was
// popped (+ an offset along the path, so that split twins do not overlap).
struct Seg {
    Layer layer = RED;
    int parent = -1;       // -1 = spawns at the path start
    int spawnFrame = 0;    // roots only
    float offset = 0;      // children only: distance offset from the parent's pop point
    int endedBy = 0;       // index of the shot that pops this layer
};

// A shot lands exactly on hitFrame at the position its target has at that frame.
// Darts hit one bloon; a bomb ends every segment that names it (area damage).
struct Shot {
    TowerId tower = MONKEY_1;
    int hitFrame = 0;
    int target = 0;        // segment index
};

// ---- Round 1, written out row by row (frames relative to ROUND1_T) ----
enum Round1Seg {
    R1, R2,                              // 2 reds
    B1, B1_R, B2, B2_R,                  // 2 blues, each peels into a red
    Y1, Y1_A, Y1_B, Y1_A_R, Y1_B_R,      // yellow -> 2 blues -> 2 reds
    Y2, Y2_A, Y2_B, Y2_A_R, Y2_B_R,
    ROUND1_SEGS
};
enum Round1Shot { D1, D2, D3, D4, D5, D6, D7, D8, D9, D10, BOMB_A, BOMB_B, ROUND1_SHOTS };

// The monkey throws every 30 frames at the first bloon in its range;
// the cannon fires twice at the bloons that bunched up further down the path.
constexpr Shot ROUND1_SHOT_ROWS[ROUND1_SHOTS] = {
    /* D1  */ {MONKEY_1, ROUND1_T +  60, R1},
    /* D2  */ {MONKEY_1, ROUND1_T +  90, R2},
    /* D3  */ {MONKEY_1, ROUND1_T + 120, B1},       // blue peels to red
    /* D4  */ {MONKEY_1, ROUND1_T + 150, B1_R},
    /* D5  */ {MONKEY_1, ROUND1_T + 180, B2},
    /* D6  */ {MONKEY_1, ROUND1_T + 210, B2_R},
    /* D7  */ {MONKEY_1, ROUND1_T + 240, Y1},       // yellow splits into 2 blues
    /* D8  */ {MONKEY_1, ROUND1_T + 270, Y1_A},
    /* D9  */ {MONKEY_1, ROUND1_T + 300, Y1_A_R},
    /* D10 */ {MONKEY_1, ROUND1_T + 330, Y2},       // second yellow splits
    /* A   */ {CANNON_1, ROUND1_T + 460, Y1_B},     // 3 blues bunched together -> 3 reds
    /* B   */ {CANNON_1, ROUND1_T + 500, Y1_B_R},   // the 3 reds -> popped
};

constexpr Seg ROUND1_SEG_ROWS[ROUND1_SEGS] = {
    /* R1     */ {RED,    -1,   ROUND1_T +   0, 0,   D1},
    /* R2     */ {RED,    -1,   ROUND1_T +  40, 0,   D2},
    /* B1     */ {BLUE,   -1,   ROUND1_T +  80, 0,   D3},
    /* B1_R   */ {RED,    B1,   0,              0,   D4},
    /* B2     */ {BLUE,   -1,   ROUND1_T + 120, 0,   D5},
    /* B2_R   */ {RED,    B2,   0,              0,   D6},
    /* Y1     */ {YELLOW, -1,   ROUND1_T + 160, 0,   D7},
    /* Y1_A   */ {BLUE,   Y1,   0,            +12,   D8},
    /* Y1_B   */ {BLUE,   Y1,   0,            -12,   BOMB_A},
    /* Y1_A_R */ {RED,    Y1_A, 0,              0,   D9},
    /* Y1_B_R */ {RED,    Y1_B, 0,              0,   BOMB_B},
    /* Y2     */ {YELLOW, -1,   ROUND1_T + 200, 0,   D10},
    /* Y2_A   */ {BLUE,   Y2,   0,            +18,   BOMB_A},
    /* Y2_B   */ {BLUE,   Y2,   0,            -18,   BOMB_A},
    /* Y2_A_R */ {RED,    Y2_A, 0,              0,   BOMB_B},
    /* Y2_B_R */ {RED,    Y2_B, 0,              0,   BOMB_B},
};

// ---- Round 2: four black bloons, all popped by the same pattern ----
// A monkey splits the black into 4 yellows; then the cannon pops each generation with one
// bomb: 4 yellows -> 8 blues, 8 blues -> 8 reds, 8 reds -> gone. Frames are relative to
// the black's spawn. Every family is 21 segments and 4 shots.
struct BlackFamily {
    int spawnFrame;
    TowerId splitter;      // the monkey that pops the black layer
};

constexpr BlackFamily BLACK_FAMILIES[] = {
    {ROUND2_T +   0, MONKEY_1},
    {ROUND2_T + 100, MONKEY_2},
    {ROUND2_T + 200, MONKEY_1},
    {ROUND2_T + 300, MONKEY_2},
};
constexpr int FAMILIES = static_cast<int>(std::size(BLACK_FAMILIES));

constexpr int DART_HIT    = 80;    // the black splits into 4 yellows
constexpr int YELLOW_BOMB = 240;   // the 4 yellows (now near the cannon) -> 8 blues
constexpr int BLUE_BOMB   = 272;   // 8 blues -> 8 reds
constexpr int RED_BOMB    = 304;   // 8 reds -> gone

constexpr float YELLOW_OFFSETS[4] = {+24, +8, -8, -24};   // spread of the 4 yellows
constexpr float BLUE_OFFSETS[2]   = {+6, -6};             // each yellow's 2 blues

// Segment layout of a family: [black][4 yellows][8 blues][8 reds]
constexpr int FAMILY_SEGS  = 1 + 4 + 8 + 8;
constexpr int FAMILY_SHOTS = 4;
constexpr int SEG_COUNT  = ROUND1_SEGS + FAMILIES * FAMILY_SEGS;
constexpr int SHOT_COUNT = ROUND1_SHOTS + FAMILIES * FAMILY_SHOTS;

constexpr int blackSeg(int k)               { return ROUND1_SEGS + k * FAMILY_SEGS; }
constexpr int yellowSeg(int k, int y)       { return blackSeg(k) + 1 + y; }
constexpr int blueSeg(int k, int y, int b)  { return blackSeg(k) + 5 + 2 * y + b; }
constexpr int redSeg(int k, int y, int b)   { return blackSeg(k) + 13 + 2 * y + b; }
constexpr int familyShot(int k, int gen)    { return ROUND1_SHOTS + k * FAMILY_SHOTS + gen; }

// Expands the round-1 rows and the four families into the full tables (compile time).
constexpr std::array<Seg, SEG_COUNT> buildSegs()
{
    std::array<Seg, SEG_COUNT> s{};
    for (int i = 0; i < ROUND1_SEGS; ++i) s[i] = ROUND1_SEG_ROWS[i];
    for (int k = 0; k < FAMILIES; ++k) {
        s[blackSeg(k)] = {BLACK, -1, BLACK_FAMILIES[k].spawnFrame, 0, familyShot(k, 0)};
        for (int y = 0; y < 4; ++y) {
            s[yellowSeg(k, y)] = {YELLOW, blackSeg(k), 0, YELLOW_OFFSETS[y], familyShot(k, 1)};
            for (int b = 0; b < 2; ++b) {
                s[blueSeg(k, y, b)] = {BLUE, yellowSeg(k, y), 0, BLUE_OFFSETS[b], familyShot(k, 2)};
                s[redSeg(k, y, b)]  = {RED, blueSeg(k, y, b), 0, 0, familyShot(k, 3)};
            }
        }
    }
    return s;
}

constexpr std::array<Shot, SHOT_COUNT> buildShots()
{
    std::array<Shot, SHOT_COUNT> s{};
    for (int i = 0; i < ROUND1_SHOTS; ++i) s[i] = ROUND1_SHOT_ROWS[i];
    for (int k = 0; k < FAMILIES; ++k) {
        const int t0 = BLACK_FAMILIES[k].spawnFrame;
        // each shot aims at the leading bloon of its generation
        s[familyShot(k, 0)] = {BLACK_FAMILIES[k].splitter, t0 + DART_HIT, blackSeg(k)};
        s[familyShot(k, 1)] = {CANNON_1, t0 + YELLOW_BOMB, yellowSeg(k, 0)};
        s[familyShot(k, 2)] = {CANNON_1, t0 + BLUE_BOMB,   blueSeg(k, 0, 0)};
        s[familyShot(k, 3)] = {CANNON_1, t0 + RED_BOMB,    redSeg(k, 0, 0)};
    }
    return s;
}

constexpr std::array<Seg, SEG_COUNT>   SEGS  = buildSegs();
constexpr std::array<Shot, SHOT_COUNT> SHOTS = buildShots();

// --- Everything else about a segment is derived from the two tables (compile time) ---
constexpr int segStart(int s)
{
    return SEGS[s].parent < 0 ? SEGS[s].spawnFrame : SHOTS[SEGS[SEGS[s].parent].endedBy].hitFrame;
}
constexpr int segEnd(int s) { return SHOTS[SEGS[s].endedBy].hitFrame; }

// Every parent row comes before its children, so one pass in index order can use the
// parent's already-computed value (and a cycle in the parent links is impossible).
constexpr bool parentsComeFirst()
{
    for (int s = 0; s < SEG_COUNT; ++s)
        if (SEGS[s].parent >= s) return false;
    return true;
}
static_assert(parentsComeFirst(), "a segment's parent must be listed before it");

// Distance along the path at which each segment appears: 0 for a root, otherwise the
// point where its parent was popped (+ offset). Computed once, at compile time.
constexpr std::array<float, SEG_COUNT> buildDistStart()
{
    std::array<float, SEG_COUNT> d{};
    for (int s = 0; s < SEG_COUNT; ++s) {
        const int p = SEGS[s].parent;
        d[s] = p < 0 ? 0.0f
                     : d[p] + float(segStart(s) - segStart(p)) * LAYERS[SEGS[p].layer].speed + SEGS[s].offset;
    }
    return d;
}
constexpr std::array<float, SEG_COUNT> SEG_DIST_START = buildDistStart();

constexpr float segDistAt(int s, int f)       // distance along the path at frame f
{
    return SEG_DIST_START[s] + float(f - segStart(s)) * LAYERS[SEGS[s].layer].speed;
}

// --- Rounds ---
struct Round {
    int startClick;
    int firstSeg, endSeg;  // its segments: [firstSeg, endSeg)
    int bonus;             // paid when the round ends
};

constexpr Round ROUNDS[] = {
    {START_CLICK_1, 0,           ROUND1_SEGS, 100},
    {START_CLICK_2, ROUND1_SEGS, SEG_COUNT,   0},
};
constexpr int ROUND_COUNT = static_cast<int>(std::size(ROUNDS));

constexpr int roundEnd(int r)                // the frame the round's last layer pops
{
    int last = 0;
    for (int s = ROUNDS[r].firstSeg; s < ROUNDS[r].endSeg; ++s) last = std::max(last, segEnd(s));
    return last;
}

constexpr int VICTORY_FRAME = roundEnd(ROUND_COUNT - 1) + 30;
constexpr int LAST_FRAME    = VICTORY_FRAME + 60;   // the scene holds here until closed

constexpr bool scriptIsConsistent()
{
    for (int s = 0; s < SEG_COUNT; ++s)
        if (segEnd(s) <= segStart(s)) return false;          // popped after it appears
    for (int r = 0; r < ROUND_COUNT; ++r)
        for (int s = ROUNDS[r].firstSeg; s < ROUNDS[r].endSeg; ++s)
            if (segStart(s) <= ROUNDS[r].startClick) return false;   // no bloon before Start
    for (const Tower& t : TOWERS)
        if (t.placeFrame <= t.pickFrame) return false;
    return true;
}
static_assert(scriptIsConsistent(), "script frames are out of order");
static_assert(roundEnd(0) + BANNER_FRAMES <= MONKEY2_PICK + 40, "round 1 must end before the next purchase");

// ============================================================================
// 5. Assets
// ============================================================================

enum Tex {
    TEX_MAP, TEX_PANEL, TEX_BUTTON, TEX_BLOON, TEX_MONKEY, TEX_CANNON, TEX_DART, TEX_BOMB,
    TEX_POP, TEX_EXPLOSION, TEX_CURSOR, TEX_COIN, TEX_HEART,
    TEX_RANGE,                 // generated in code, not loaded from a file
    TEX_COUNT
};

constexpr const char* TEX_FILES[] = {
    "res/map.png", "res/panel.png", "res/button_start_sheet.png", "res/bloon.png",
    "res/monkey_sheet.png", "res/cannon_sheet.png", "res/dart.png", "res/bomb.png",
    "res/pop_sheet.png", "res/explosion_sheet.png", "res/cursor_sheet.png",
    "res/icon_coin.png", "res/icon_heart.png",
};
static_assert(std::size(TEX_FILES) == TEX_RANGE, "one file per loaded texture");

constexpr Tex KIND_SHEET[TOWER_KINDS] = {TEX_MONKEY, TEX_CANNON};

// Sprite sheets: one row of equal cells (see claude/mockup-assets.md)
struct Sheet {
    float cellW, cellH;
    int frames;
    int ticksPerFrame;     // game frames each animation frame stays on screen
};
constexpr Sheet BUTTON_SHEET{132, 64, 2, 1};
constexpr Sheet TOWER_SHEET{96, 96, 4, 3};
constexpr Sheet CURSOR_SHEET{48, 48, 2, 1};
constexpr Sheet POP_SHEET{96, 96, 6, 4};
constexpr Sheet EXPLOSION_SHEET{128, 128, 6, 5};

constexpr SDL_FRect cell(const Sheet& s, int i) { return {s.cellW * i, 0, s.cellW, s.cellH}; }

// Owns the window and renderer; declared first in main so it is destroyed last.
// Not copyable: two copies would destroy the same window and renderer twice.
struct Sdl {
    SDL_Window* win = nullptr;
    SDL_Renderer* ren = nullptr;
    Sdl() = default;
    Sdl(const Sdl&) = delete;
    Sdl& operator=(const Sdl&) = delete;
    ~Sdl() {
        if (ren) SDL_DestroyRenderer(ren);
        if (win) SDL_DestroyWindow(win);
        SDL_Quit();
    }
};

// Owns every texture; its destructor runs on every exit path, including errors.
// Not copyable, for the same reason.
struct Assets {
    std::array<SDL_Texture*, TEX_COUNT> tex{};
    Assets() = default;
    Assets(const Assets&) = delete;
    Assets& operator=(const Assets&) = delete;
    ~Assets() {
        for (SDL_Texture* t : tex)
            if (t) SDL_DestroyTexture(t);
    }
    SDL_Texture* operator[](Tex t) const { return tex[t]; }
};

bool initSdl(Sdl& sdl)
{
    if (!SDL_Init(SDL_INIT_VIDEO) ||
        !SDL_CreateWindowAndRenderer("Bloons TD - mock-up", SCREEN_W, SCREEN_H, 0, &sdl.win, &sdl.ren)) {
        std::cout << SDL_GetError() << std::endl;
        return false;
    }
    SDL_HideCursor();      // the scripted cursor sprite replaces the real one
    return true;
}

// A soft, semi-transparent white disc, used as the tower range indicator.
SDL_Texture* makeRangeTexture(SDL_Renderer* ren, int size)
{
    SDL_Surface* s = SDL_CreateSurface(size, size, SDL_PIXELFORMAT_RGBA32);
    if (!s) return nullptr;
    const float r = size / 2.0f;
    for (int y = 0; y < size; ++y) {
        Uint8* row = static_cast<Uint8*>(s->pixels) + y * s->pitch;
        for (int x = 0; x < size; ++x) {
            const float d = std::hypot(x + 0.5f - r, y + 0.5f - r);
            const Uint8 a = d > r ? 0 : (d > r - 3 ? 160 : 60);   // brighter rim
            Uint8* p = row + x * 4;                                  // RGBA32: R,G,B,A bytes
            p[0] = p[1] = p[2] = 255;
            p[3] = a;
        }
    }
    SDL_Texture* t = SDL_CreateTextureFromSurface(ren, s);
    SDL_DestroySurface(s);
    return t;
}

bool loadAssets(SDL_Renderer* ren, Assets& a)
{
    for (int i = 0; i < TEX_RANGE; ++i) {
        a.tex[i] = IMG_LoadTexture(ren, TEX_FILES[i]);
        if (!a.tex[i]) {
            std::cout << "Failed to load " << TEX_FILES[i] << ": " << SDL_GetError() << std::endl;
            return false;
        }
    }
    a.tex[TEX_RANGE] = makeRangeTexture(ren, 256);
    return a.tex[TEX_RANGE] != nullptr;
}

// ============================================================================
// 6. Queries: "what is the state at frame f?"
// ============================================================================

float smoothstep(float t) { return t * t * (3.0f - 2.0f * t); }

SDL_FPoint lerp(SDL_FPoint a, SDL_FPoint b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }

float distance(SDL_FPoint a, SDL_FPoint b) { return std::hypot(b.x - a.x, b.y - a.y); }

// Angle for a sprite that faces UP in its image, so that it faces from -> to.
double facingAngle(SDL_FPoint from, SDL_FPoint to)
{
    return std::atan2(to.y - from.y, to.x - from.x) * 180.0 / SDL_PI_D + 90.0;
}

// Cumulative path length at every path point, computed once.
const std::array<float, PATH_N>& pathLengths()
{
    static const std::array<float, PATH_N> cum = [] {
        std::array<float, PATH_N> c{};
        for (int i = 1; i < PATH_N; ++i) c[i] = c[i - 1] + distance(PATH[i - 1], PATH[i]);
        return c;
    }();
    return cum;
}

// Point at distance d along the path.
SDL_FPoint pathPoint(float d)
{
    const auto& cum = pathLengths();
    if (d <= 0) return PATH[0];
    if (d >= cum.back()) return PATH[PATH_N - 1];
    const int i = int(std::upper_bound(cum.begin(), cum.end(), d) - cum.begin());   // cum[i-1] <= d < cum[i]
    return lerp(PATH[i - 1], PATH[i], (d - cum[i - 1]) / (cum[i] - cum[i - 1]));
}

bool segAlive(int s, int f) { return f >= segStart(s) && f < segEnd(s); }
SDL_FPoint segPos(int s, int f) { return pathPoint(segDistAt(s, f)); }

const TowerKindDef& kindOf(TowerId t) { return KINDS[TOWERS[t].kind]; }

// A projectile flies in a straight line at constant speed and lands exactly on hitFrame:
// it aims at where its target will be at that frame, and leaves early enough to get there.
// These never change, so they are computed once (not constexpr: std::hypot is not, in C++20).
struct ShotPath {
    SDL_FPoint target;     // landing point
    int launch;            // frame the projectile leaves the tower
};

const std::array<ShotPath, SHOT_COUNT>& shotPaths()
{
    static const std::array<ShotPath, SHOT_COUNT> paths = [] {
        std::array<ShotPath, SHOT_COUNT> p{};
        for (int k = 0; k < SHOT_COUNT; ++k) {
            const Tower& t = TOWERS[SHOTS[k].tower];
            p[k].target = segPos(SHOTS[k].target, SHOTS[k].hitFrame);
            p[k].launch = SHOTS[k].hitFrame
                        - int(std::ceil(distance(t.pos, p[k].target) / KINDS[t.kind].shotSpeed));
        }
        return p;
    }();
    return paths;
}

SDL_FPoint shotTarget(int k) { return shotPaths()[k].target; }
int shotLaunch(int k) { return shotPaths()[k].launch; }

struct CursorPose {
    SDL_FPoint pos;
    bool pressed;
};

CursorPose cursorAt(int f)
{
    CursorPose c{CURSOR_KEYS[0].pos, false};
    for (size_t i = 0; i < std::size(CURSOR_KEYS); ++i) {
        const CursorKey& k = CURSOR_KEYS[i];
        if (k.click && f >= k.frame && f < k.frame + CLICK_FRAMES) c.pressed = true;
        if (f < k.frame) {                          // between key i-1 and key i
            if (i == 0) break;
            const CursorKey& p = CURSOR_KEYS[i - 1];
            c.pos = lerp(p.pos, k.pos, smoothstep(float(f - p.frame) / float(k.frame - p.frame)));
            return c;
        }
        c.pos = k.pos;                              // at or past the last key
    }
    return c;
}

int moneyAt(int f)
{
    int money = START_MONEY;
    for (const Tower& t : TOWERS)
        if (f >= t.placeFrame) money -= KINDS[t.kind].cost;
    for (int s = 0; s < SEG_COUNT; ++s)             // $1 per popped layer
        if (f >= segEnd(s)) ++money;
    for (int r = 0; r < ROUND_COUNT; ++r)           // round bonuses
        if (f >= roundEnd(r)) money += ROUNDS[r].bonus;
    return money;
}

int currentRound(int f)                             // 0-based; advances when Start is clicked
{
    int r = 0;
    while (r + 1 < ROUND_COUNT && f >= ROUNDS[r + 1].startClick) ++r;
    return r;
}

const char* phaseAt(int f)
{
    const int r = currentRound(f);
    if (f < ROUNDS[r].startClick) return "Building";
    if (f < roundEnd(r)) return "Playing";
    return r == ROUND_COUNT - 1 ? "Victory!" : "Building";
}

// The tower turns toward the target of its next shot (keeps tracking it until the hit);
// between targets it keeps facing the last one.
double towerAngle(TowerId t, int f)
{
    double angle = 0.0;                             // facing up until the first target appears
    for (int k = 0; k < SHOT_COUNT; ++k) {
        if (SHOTS[k].tower != t) continue;
        const int s = SHOTS[k].target;
        if (f < segStart(s)) break;                 // next target not on the map yet
        angle = facingAngle(TOWERS[t].pos, segPos(s, std::min(f, SHOTS[k].hitFrame)));
        if (f < SHOTS[k].hitFrame) break;           // this is the shot being aimed now
    }
    return angle;
}

// Throw / fire animation: starts 2 animation frames before the launch, so the release
// frame (sheet frame 2) coincides with the projectile leaving the tower.
int towerFrame(TowerId t, int f)
{
    const int lead = 2 * TOWER_SHEET.ticksPerFrame;
    for (int k = 0; k < SHOT_COUNT; ++k) {
        if (SHOTS[k].tower != t) continue;
        const int begin = shotLaunch(k) - lead;
        if (f >= begin && f < begin + TOWER_SHEET.frames * TOWER_SHEET.ticksPerFrame)
            return (f - begin) / TOWER_SHEET.ticksPerFrame;
    }
    return 0;
}

// Debug-build check of the hand-written numbers: every target in range at launch, every
// bloon popped by a bomb inside the explosion, and no bloon reaching the end of the path.
// Prints a line per problem; prints nothing when the script is consistent.
void validateScript()
{
#ifndef NDEBUG
    for (int k = 0; k < SHOT_COUNT; ++k) {
        const SDL_FPoint from = TOWERS[SHOTS[k].tower].pos;
        const float d = distance(from, segPos(SHOTS[k].target, shotLaunch(k)));
        if (d > kindOf(SHOTS[k].tower).range)
            std::cout << "script: shot " << k << " target out of range (" << d << ")\n";
        if (segEnd(SHOTS[k].target) != SHOTS[k].hitFrame)
            std::cout << "script: shot " << k << " does not pop its own target\n";
    }
    const float pathEnd = pathLengths().back();
    for (int s = 0; s < SEG_COUNT; ++s) {
        const int k = SEGS[s].endedBy;
        const float r = kindOf(SHOTS[k].tower).splash;
        if (r > 0 && distance(segPos(s, segEnd(s)), shotTarget(k)) > r)
            std::cout << "script: segment " << s << " outside the splash of shot " << k << "\n";
        if (segDistAt(s, segEnd(s)) >= pathEnd)
            std::cout << "script: segment " << s << " escapes\n";
    }
#endif
}

// ============================================================================
// 7. Drawing (back to front)
// ============================================================================

SDL_FRect centered(SDL_FPoint c, float w, float h) { return {c.x - w / 2, c.y - h / 2, w, h}; }

void drawText(SDL_Renderer* ren, float x, float y, const char* s)
{
    // SDL_RenderDebugText uses the draw color and an 8x8 font; the render scale
    // enlarges it, so the position is given in scaled units. Reset scale afterwards.
    SDL_SetRenderDrawColor(ren, TEXT_COLOR.r, TEXT_COLOR.g, TEXT_COLOR.b, TEXT_COLOR.a);
    SDL_SetRenderScale(ren, TEXT_SCALE, TEXT_SCALE);
    SDL_RenderDebugText(ren, x / TEXT_SCALE, y / TEXT_SCALE, s);
    SDL_SetRenderScale(ren, 1.0f, 1.0f);
}

void drawTextCentered(SDL_Renderer* ren, float cx, float y, const char* s)
{
    drawText(ren, cx - CHAR_W * float(std::strlen(s)) / 2, y, s);
}

// One animation frame of a one-shot effect that started at frame 'start' (if still playing).
void drawEffect(SDL_Renderer* ren, SDL_Texture* tex, const Sheet& sh, int start, int f,
                SDL_FPoint at, float size)
{
    if (f < start) return;
    const int i = (f - start) / sh.ticksPerFrame;
    if (i >= sh.frames) return;
    const SDL_FRect src = cell(sh, i), dst = centered(at, size, size);
    SDL_RenderTexture(ren, tex, &src, &dst);
}

void drawBloons(SDL_Renderer* ren, const Assets& a, int f)
{
    for (int s = SEG_COUNT - 1; s >= 0; --s) {      // later spawns underneath earlier ones
        if (!segAlive(s, f)) continue;
        const SDL_Color c = LAYERS[SEGS[s].layer].color;
        SDL_SetTextureColorMod(a[TEX_BLOON], c.r, c.g, c.b);
        const SDL_FRect dst = centered(segPos(s, f), BLOON_SIZE, BLOON_SIZE);
        SDL_RenderTexture(ren, a[TEX_BLOON], nullptr, &dst);
    }
    SDL_SetTextureColorMod(a[TEX_BLOON], 255, 255, 255);
}

void drawTowers(SDL_Renderer* ren, const Assets& a, int f)
{
    for (int t = 0; t < TOWER_COUNT; ++t) {
        if (f < TOWERS[t].placeFrame) continue;
        const SDL_FRect src = cell(TOWER_SHEET, towerFrame(TowerId(t), f));
        const SDL_FRect dst = centered(TOWERS[t].pos, TOWER_SIZE, TOWER_SIZE);
        SDL_RenderTextureRotated(ren, a[KIND_SHEET[TOWERS[t].kind]], &src, &dst,
                                 towerAngle(TowerId(t), f), nullptr, SDL_FLIP_NONE);
    }
}

void drawProjectiles(SDL_Renderer* ren, const Assets& a, int f)
{
    for (int k = 0; k < SHOT_COUNT; ++k) {
        const int launch = shotLaunch(k), hit = SHOTS[k].hitFrame;
        if (f < launch || f >= hit) continue;
        const SDL_FPoint from = TOWERS[SHOTS[k].tower].pos, to = shotTarget(k);
        const SDL_FPoint at = lerp(from, to, float(f - launch) / float(hit - launch));
        if (TOWERS[SHOTS[k].tower].kind == MONKEY) {
            const SDL_FRect dst = centered(at, 16, 48);
            SDL_RenderTextureRotated(ren, a[TEX_DART], nullptr, &dst, facingAngle(from, to),
                                     nullptr, SDL_FLIP_NONE);
        } else {
            const SDL_FRect dst = centered(at, 32, 32);
            SDL_RenderTexture(ren, a[TEX_BOMB], nullptr, &dst);
        }
    }
}

void drawEffects(SDL_Renderer* ren, const Assets& a, int f)
{
    const int popFrames = POP_SHEET.frames * POP_SHEET.ticksPerFrame;
    for (int s = 0; s < SEG_COUNT; ++s) {           // a pop where each layer ended
        const int end = segEnd(s);
        if (f < end || f >= end + popFrames) continue;   // check the time before computing the position
        drawEffect(ren, a[TEX_POP], POP_SHEET, end, f, segPos(s, end), 72);
    }
    for (int k = 0; k < SHOT_COUNT; ++k) {          // a big explosion where each bomb landed
        const float r = kindOf(SHOTS[k].tower).splash;
        if (r > 0) drawEffect(ren, a[TEX_EXPLOSION], EXPLOSION_SHEET, SHOTS[k].hitFrame, f, shotTarget(k), 2 * r);
    }
}

void drawSidebar(SDL_Renderer* ren, const Assets& a, int f)
{
    char buf[32];

    // Stats panel: money, lives, round, phase
    SDL_RenderTexture(ren, a[TEX_PANEL], nullptr, &STATS_PANEL);
    const float x = STATS_PANEL.x + 36;
    SDL_FRect icon{x, STATS_PANEL.y + 34, 32, 32};
    SDL_RenderTexture(ren, a[TEX_COIN], nullptr, &icon);
    std::snprintf(buf, sizeof buf, "%d", moneyAt(f));
    drawText(ren, x + 44, icon.y + 8, buf);

    icon.y += 42;
    SDL_RenderTexture(ren, a[TEX_HEART], nullptr, &icon);
    std::snprintf(buf, sizeof buf, "%d", START_LIVES);
    drawText(ren, x + 44, icon.y + 8, buf);

    std::snprintf(buf, sizeof buf, "Round %d/%d", currentRound(f) + 1, ROUND_COUNT);
    drawText(ren, x, STATS_PANEL.y + 126, buf);
    drawText(ren, x, STATS_PANEL.y + 152, phaseAt(f));

    // Shop panel: one slot per tower kind, frame 0 of its sprite sheet as the icon
    SDL_RenderTexture(ren, a[TEX_PANEL], nullptr, &SHOP_PANEL);
    drawTextCentered(ren, SHOP_PANEL.x + SHOP_PANEL.w / 2, SHOP_PANEL.y + 32, "SHOP");
    const SDL_FRect src = cell(TOWER_SHEET, 0);
    const SDL_FPoint slots[TOWER_KINDS] = {SHOP_MONKEY, SHOP_CANNON};
    for (int k = 0; k < TOWER_KINDS; ++k) {
        const SDL_FRect dst = centered(slots[k], SHOP_ICON, SHOP_ICON);
        SDL_RenderTexture(ren, a[KIND_SHEET[k]], &src, &dst);
        std::snprintf(buf, sizeof buf, "$%d", KINDS[k].cost);
        drawTextCentered(ren, slots[k].x, slots[k].y + 52, buf);
    }

    // Start button: frame 1 (pressed) right after each scripted click
    bool pressed = false;
    for (const Round& r : ROUNDS)
        pressed |= f >= r.startClick && f < r.startClick + CLICK_FRAMES;
    const SDL_FRect bsrc = cell(BUTTON_SHEET, pressed ? 1 : 0);
    SDL_RenderTexture(ren, a[TEX_BUTTON], &bsrc, &START_BUTTON);
}

// Message panel over the map: after each round, and the final victory.
void drawBanner(SDL_Renderer* ren, const Assets& a, int f)
{
    char line1[32], line2[32];
    if (f >= VICTORY_FRAME) {
        std::snprintf(line1, sizeof line1, "VICTORY!");
        std::snprintf(line2, sizeof line2, "ALL BLOONS POPPED");
    } else {
        int r = 0;
        while (r < ROUND_COUNT - 1 && !(f >= roundEnd(r) && f < roundEnd(r) + BANNER_FRAMES)) ++r;
        if (r == ROUND_COUNT - 1) return;           // no message right now
        std::snprintf(line1, sizeof line1, "ROUND %d COMPLETE", r + 1);
        std::snprintf(line2, sizeof line2, "BONUS +$%d", ROUNDS[r].bonus);
    }
    SDL_RenderTexture(ren, a[TEX_PANEL], nullptr, &BANNER);
    const float cx = BANNER.x + BANNER.w / 2;
    drawTextCentered(ren, cx, BANNER.y + 40, line1);
    drawTextCentered(ren, cx, BANNER.y + 74, line2);
}

// While a tower is being dragged: its range circle and a see-through tower at the cursor.
void drawGhost(SDL_Renderer* ren, const Assets& a, int f)
{
    for (const Tower& t : TOWERS) {
        if (f < t.pickFrame || f >= t.placeFrame) continue;
        const SDL_FPoint at = cursorAt(f).pos;
        const float r = KINDS[t.kind].range;
        const SDL_FRect range = centered(at, 2 * r, 2 * r);
        SDL_RenderTexture(ren, a[TEX_RANGE], nullptr, &range);

        SDL_Texture* sheet = a[KIND_SHEET[t.kind]];
        const SDL_FRect src = cell(TOWER_SHEET, 0), dst = centered(at, TOWER_SIZE, TOWER_SIZE);
        SDL_SetTextureAlphaMod(sheet, 140);
        SDL_RenderTexture(ren, sheet, &src, &dst);
        SDL_SetTextureAlphaMod(sheet, 255);
    }
}

void drawCursor(SDL_Renderer* ren, const Assets& a, int f)
{
    const CursorPose c = cursorAt(f);
    const SDL_FRect src = cell(CURSOR_SHEET, c.pressed ? 1 : 0);
    const SDL_FRect dst{c.pos.x, c.pos.y, CURSOR_SHEET.cellW, CURSOR_SHEET.cellH};   // hotspot = top-left
    SDL_RenderTexture(ren, a[TEX_CURSOR], &src, &dst);
}

void draw(SDL_Renderer* ren, const Assets& a, int f)
{
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);

    SDL_RenderTexture(ren, a[TEX_MAP], nullptr, nullptr);
    drawBloons(ren, a, f);
    drawTowers(ren, a, f);
    drawProjectiles(ren, a, f);
    drawEffects(ren, a, f);
    drawSidebar(ren, a, f);
    drawBanner(ren, a, f);
    drawGhost(ren, a, f);
    drawCursor(ren, a, f);

    SDL_RenderPresent(ren);
}

// The main loop: draw frame after frame at ~60 FPS. The scene plays once and then holds
// on its last frame until the window is closed (the only event that is handled).
void runScene(SDL_Renderer* ren, const Assets& a)
{
    int frame = START_FRAME;
    bool quit = false;
    Uint64 before = SDL_GetTicks();
    while (!quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_EVENT_QUIT) quit = true;

        draw(ren, a, frame);
        if (frame < LAST_FRAME) ++frame;

        const Uint64 elapsed = SDL_GetTicks() - before;
        if (elapsed < FRAME_MS) SDL_Delay(static_cast<Uint32>(FRAME_MS - elapsed));
        before = SDL_GetTicks();
    }
}

} // namespace

// ============================================================================
// 8. Entry point
// ============================================================================

int main()
{
    Sdl sdl;                      // window + renderer, released automatically on every return
    if (!initSdl(sdl)) return 1;

    Assets assets;                // declared after sdl: textures are freed before the renderer
    if (!loadAssets(sdl.ren, assets)) return 1;

    validateScript();
    runScene(sdl.ren, assets);
    return 0;
}
