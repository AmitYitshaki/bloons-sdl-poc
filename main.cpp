// Bloons TD — SDL3 Mock-up (Upgraded Scene with New Assets)
//
// A deterministic, scripted demo showcasing planned visuals
// and gameplay flow for the course project:
//   1. Map Selection screen (Meadow, Desert, Space) -> player picks Meadow & clicks Play.
//   2. Round 1: Player character (basic boots) buys a Dart Monkey and Bomb Cannon,
//      starts the round, moves around and throws darts alongside the towers.
//   3. Upgrade: Player buys Golden Boots and Goggles -> sprint, jump, and target Camo.
//   4. Round 2: Player buys a Monkey Boat placed inside the water pond, sprints & jumps
//      over the path while fighting Blue, Yellow, Camo, and Iron bloons.
//   5. Round 3: Player buys a Royal Suit and reinforces the defenses, pursues a lone
//      Zeppelin alongside the towers, and clears the round.
//   6. Round 4: Player spends the remaining money, fights a slow Zeppelin and a massive
//      swarm. The Zeppelin bursts into more bloons, overwhelming the defenses -> DEFEAT.
//
// Optional CLI for automated visual verification:
//   bloons_sdl_poc --dump <out_dir> <frame1> <frame2> ...

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

// ============================================================================
// 1. Constants & Layout (1920x1080 logical canvas, 1280x720 initial window)
// ============================================================================

constexpr int LOGICAL_W = 1920;
constexpr int LOGICAL_H = 1080;
constexpr int MAP_W     = 1440;
constexpr int MAP_H     = 1080;
constexpr int PANEL_X   = MAP_W;
constexpr int PANEL_W   = LOGICAL_W - MAP_W; // 480

constexpr int WIN_W = 1280;
constexpr int WIN_H = 720;
constexpr Uint64 FRAME_MS = 1000 / 60;
constexpr float PI_F = 3.14159265358979323846f;

#ifdef BLOONS_DEBUG_START_FRAME
constexpr int START_FRAME = BLOONS_DEBUG_START_FRAME;
#else
constexpr int START_FRAME = 0;
#endif

// Sidebar layout (inside x = 1440..1920)
constexpr SDL_FRect STATS_BOX{PANEL_X + 34.0f, 36.0f, 412.0f, 224.0f};
constexpr SDL_FRect SHOP_HEADER{PANEL_X + 34.0f, 278.0f, 412.0f, 44.0f};
constexpr SDL_FRect START_BTN{PANEL_X + 86.0f, 924.0f, 308.0f, 118.0f};

// 2x2 tower shop cards + three equipment cards
constexpr float CARD_W = 198.0f;
constexpr float CARD_H = 166.0f;
constexpr SDL_FRect CARD_RECTS[4] = {
    {PANEL_X + 36.0f,  328.0f, CARD_W, CARD_H}, // Dart Monkey (or Fast Dart)
    {PANEL_X + 246.0f, 328.0f, CARD_W, CARD_H}, // Bomb Cannon (or Fast Cannon)
    {PANEL_X + 36.0f,  508.0f, CARD_W, CARD_H}, // Monkey Boat (water)
    {PANEL_X + 246.0f, 508.0f, CARD_W, CARD_H}, // Cannon Boat (water)
};
constexpr SDL_FRect GEAR_CARDS[3] = {
    {PANEL_X + 36.0f,  694.0f, 132.0f, 178.0f}, // Boots
    {PANEL_X + 174.0f, 694.0f, 132.0f, 178.0f}, // Hat
    {PANEL_X + 312.0f, 694.0f, 132.0f, 178.0f}, // Suit
};

// Map select layout (logical 1920x1080)
constexpr SDL_FRect MAP_CARDS[3] = {
    {110.0f,  250.0f, 520.0f, 390.0f}, // Meadow
    {700.0f,  250.0f, 520.0f, 390.0f}, // Desert
    {1290.0f, 250.0f, 520.0f, 390.0f}, // Space
};
constexpr SDL_FRect PLAY_BTN{810.0f, 760.0f, 300.0f, 112.0f};

// ============================================================================
// 2. Utilities
// ============================================================================

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
Vec2 operator*(Vec2 a, float s) { return {a.x * s, a.y * s}; }

float len(Vec2 v) { return std::hypot(v.x, v.y); }
float dist(Vec2 a, Vec2 b) { return len(b - a); }
float smoothstep(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
Vec2 lerp(Vec2 a, Vec2 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }
SDL_FRect centered(Vec2 c, float w, float h) { return {c.x - w * 0.5f, c.y - h * 0.5f, w, h}; }

// Facing angle in degrees for a sprite that points UP in its source image
double facingDegUp(Vec2 from, Vec2 to) {
    return std::atan2(to.y - from.y, to.x - from.x) * 180.0 / SDL_PI_D + 90.0;
}

// Deterministic xorshift32 RNG
struct Rng {
    uint32_t s = 0xB10045ADu;
    uint32_t next() {
        uint32_t x = s;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        return s = x;
    }
    float range(float lo, float hi) {
        return lo + (hi - lo) * (static_cast<float>(next() & 0xFFFFFFu) / static_cast<float>(0x1000000u));
    }
};

// ============================================================================
// 3. Assets & RAII
// ============================================================================

enum Tex {
    TEX_MAP_MEADOW,
    TEX_MAP_DESERT,
    TEX_MAP_SPACE,

    TEX_PANEL,
    TEX_SHOP_CARD,
    TEX_START_SHEET,
    TEX_RANGE_RING,
    TEX_ICON_COIN,
    TEX_ICON_HEART,
    TEX_ICON_ROUND,
    TEX_BANNER_VICTORY,
    TEX_BANNER_DEFEAT,
    TEX_BTN_PLAY,
    TEX_DIM,
    TEX_DIGITS,
    TEX_KEYBOARD_ARROWS,
    TEX_SPACE_BAR,

    TEX_CHAR_BODY,
    TEX_BOOTS_BASIC,
    TEX_BOOTS_GOLDEN,
    TEX_HAT_BASIC,
    TEX_HAT_GOGGLES,
    TEX_SUIT_BASIC,
    TEX_SUIT_ROYAL,
    TEX_CHAR_ARROW,

    TEX_BLOON,
    TEX_BLOON_CAMO,
    TEX_BLOON_IRON,
    TEX_ZEPPELIN,

    TEX_TOWER_DART,
    TEX_TOWER_DART_FAST,
    TEX_TOWER_CANNON,
    TEX_TOWER_CANNON_FAST,
    TEX_TOWER_BOAT_DART,
    TEX_TOWER_BOAT_DART_FAST,
    TEX_TOWER_BOAT_CANNON,
    TEX_TOWER_BOAT_CANNON_FAST,

    TEX_PROJ_DART,
    TEX_PROJ_BOMB,
    TEX_FX_POP,
    TEX_FX_EXPLOSION,

    TEX_COUNT
};

constexpr std::array<const char*, TEX_COUNT> TEX_FILES = {
    "assets/maps/map_meadow.png",
    "assets/maps/Desert_Map_new.jpeg",
    "assets/maps/Space_Map_new.jpeg",

    "assets/ui/ui_panel.png",
    "assets/ui/ui_shop_button.png",
    "assets/ui/ui_start_sheet.png",
    "assets/ui/ui_range_ring.png",
    "assets/ui/ui_icon_coin.png",
    "assets/ui/ui_icon_heart.png",
    "assets/ui/ui_icon_round.png",
    "assets/ui/ui_banner_victory.png",
    "assets/ui/ui_banner_defeat.png",
    "assets/ui/ui_dialog_play.png",
    "assets/ui/ui_dialog_dim.png",
    "assets/fonts/font_digits_sheet.png",
    "assets/sprites/keyboard_arrow_spritesheet.png",
    "assets/sprites/space_bar_jump_spritsheet.jpeg",

    "assets/sprites/user_charcter_spritesheet.png",
    "assets/sprites/basic_boots_spritesheet.png",
    "assets/sprites/golden_boots_spritesheet.png",
    "assets/sprites/basic_hat_spritesheet.png",
    "assets/sprites/leather_hat_spritesheet.png",
    "assets/sprites/basic_suit_spritesheet.png",
    "assets/sprites/king_suit_spritesheet.png",
    "assets/sprites/charcter_arrow_spritesheet.png",

    "assets/sprites/bloon_base.png",
    "assets/sprites/camo_ballon.png",
    "assets/sprites/iron_balloon.png",
    "assets/sprites/Zeppline_sritesheet.png",

    "assets/sprites/tower_dart_monkey_sheet.png",
    "assets/sprites/tower_dart_monkey_fast_sheet.png",
    "assets/sprites/tower_bomb_cannon_sheet.png",
    "assets/sprites/tower_bomb_cannon_fast_sheet.png",
    "assets/sprites/tower_monkey_boat_sheet.png",
    "assets/sprites/tower_monkey_boat_fast_sheet.png",
    "assets/sprites/tower_cannon_boat_sheet.png",
    "assets/sprites/tower_cannon_boat_fast_sheet.png",

    "assets/sprites/projectile_dart.png",
    "assets/sprites/projectile_bomb.png",
    "assets/sprites/fx_pop_sheet.png",
    "assets/sprites/fx_explosion_sheet.png",
};

struct Sdl {
    SDL_Window* win = nullptr;
    SDL_Renderer* ren = nullptr;
    SDL_Surface* backbuf = nullptr;
    Sdl() = default;
    Sdl(const Sdl&) = delete;
    Sdl& operator=(const Sdl&) = delete;
    ~Sdl() {
        if (ren) SDL_DestroyRenderer(ren);
        if (backbuf) SDL_DestroySurface(backbuf);
        if (win) SDL_DestroyWindow(win);
        SDL_Quit();
    }
};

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

bool initSdl(Sdl& sdl, bool offscreen) {
    if (offscreen) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_Init(SDL_INIT_VIDEO)) {
            std::cout << "SDL_Init failed: " << SDL_GetError() << std::endl;
            return false;
        }
        sdl.backbuf = SDL_CreateSurface(LOGICAL_W, LOGICAL_H, SDL_PIXELFORMAT_RGBA32);
        sdl.ren = sdl.backbuf ? SDL_CreateSoftwareRenderer(sdl.backbuf) : nullptr;
        if (!sdl.ren) {
            std::cout << "Software renderer failed: " << SDL_GetError() << std::endl;
            return false;
        }
        SDL_SetRenderDrawBlendMode(sdl.ren, SDL_BLENDMODE_BLEND);
        return true;
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cout << "SDL_Init failed: " << SDL_GetError() << std::endl;
        return false;
    }
    if (!SDL_CreateWindowAndRenderer("Bloons TD - Mock-up", WIN_W, WIN_H, SDL_WINDOW_RESIZABLE, &sdl.win, &sdl.ren)) {
        std::cout << "Window/Renderer failed: " << SDL_GetError() << std::endl;
        return false;
    }
    SDL_SetRenderLogicalPresentation(sdl.ren, LOGICAL_W, LOGICAL_H, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_SetRenderDrawBlendMode(sdl.ren, SDL_BLENDMODE_BLEND);
    SDL_HideCursor();
    return true;
}

bool loadAssets(SDL_Renderer* ren, Assets& a) {
    for (int i = 0; i < TEX_COUNT; ++i) {
        a.tex[i] = IMG_LoadTexture(ren, TEX_FILES[i]);
        if (!a.tex[i]) {
            std::cout << "Failed to load " << TEX_FILES[i] << ": " << SDL_GetError() << std::endl;
            return false;
        }
        SDL_SetTextureBlendMode(a.tex[i], SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(a.tex[i], SDL_SCALEMODE_LINEAR);
    }
    return true;
}

// ============================================================================
// 4. Meadow Path (measured directly from assets/maps/map_meadow.png 1440x1080)
// ============================================================================

struct Path {
    std::vector<Vec2> pts;
    std::vector<float> cum;
    float total = 0.0f;

    void addPoint(Vec2 p) {
        if (!pts.empty() && dist(pts.back(), p) < 0.5f) return;
        pts.push_back(p);
    }

    // Build polyline with rounded corner fillets for natural turns
    void build(const std::vector<Vec2>& raw, float radius = 42.0f) {
        pts.clear();
        cum.clear();
        if (raw.size() < 2) return;
        addPoint(raw.front());
        for (size_t i = 1; i + 1 < raw.size(); ++i) {
            Vec2 prev = raw[i - 1], cur = raw[i], next = raw[i + 1];
            Vec2 d1 = cur - prev;
            Vec2 d2 = next - cur;
            float l1 = len(d1), l2 = len(d2);
            float r = std::min({radius, l1 * 0.4f, l2 * 0.4f});
            Vec2 a = cur - d1 * (r / l1);
            Vec2 b = cur + d2 * (r / l2);
            addPoint(a);
            // Quadratic Bezier fillet across corner
            constexpr int STEPS = 8;
            for (int s = 1; s < STEPS; ++s) {
                float t = float(s) / float(STEPS);
                float u = 1.0f - t;
                Vec2 q{
                    u * u * a.x + 2.0f * u * t * cur.x + t * t * b.x,
                    u * u * a.y + 2.0f * u * t * cur.y + t * t * b.y,
                };
                addPoint(q);
            }
            addPoint(b);
        }
        addPoint(raw.back());

        cum.resize(pts.size(), 0.0f);
        for (size_t i = 1; i < pts.size(); ++i)
            cum[i] = cum[i - 1] + dist(pts[i - 1], pts[i]);
        total = cum.back();
    }

    Vec2 sample(float d) const {
        if (d <= 0.0f) return pts.front();
        if (d >= total) return pts.back();
        auto it = std::upper_bound(cum.begin(), cum.end(), d);
        size_t i = static_cast<size_t>(it - cum.begin());
        float seg = cum[i] - cum[i - 1];
        float t = seg > 0.0f ? (d - cum[i - 1]) / seg : 0.0f;
        return lerp(pts[i - 1], pts[i], t);
    }

    Vec2 tangent(float d) const {
        Vec2 a = sample(std::max(0.0f, d - 6.0f));
        Vec2 b = sample(std::min(total, d + 6.0f));
        Vec2 t = b - a;
        float l = len(t);
        return l > 0.001f ? t * (1.0f / l) : Vec2{1.0f, 0.0f};
    }
};

Path makeMeadowPath() {
    Path p;
    p.build({
        {   0,  182},
        { 299,  182},
        { 299,  520},
        { 120,  520},
        { 120,  881},
        { 517,  881},
        { 517,  331},
        { 766,  331},
        { 766,  702},
        {1000,  702},
        {1000,  160},
        {1259,  160},
        {1259,  941},
        { 898,  941},
        { 898, 1080},
    }, 46.0f);
    return p;
}

// ============================================================================
// 5. Game Data Types
// ============================================================================

enum class BloonKind {
    RED, BLUE, GREEN, YELLOW, BLACK, CAMO, IRON, ZEPPELIN
};

struct BloonSpec {
    int hp;
    float speed;      // px/frame along path
    float size;       // visual diameter (ignored for Zeppelin)
    int reward;       // cash on pop (per hit/pop)
    int leakDamage;   // lives lost on escape
    SDL_Color tint;   // used for TEX_BLOON
};

constexpr BloonSpec bloonSpec(BloonKind k) {
    switch (k) {
        case BloonKind::RED:      return {  1, 2.3f, 44.0f,  1,  1, {235,  45,  45, 255}};
        case BloonKind::BLUE:     return {  1, 2.8f, 46.0f,  2,  2, { 45, 130, 245, 255}};
        case BloonKind::GREEN:    return {  1, 3.2f, 48.0f,  3,  3, { 55, 200,  75, 255}};
        case BloonKind::YELLOW:   return {  1, 4.0f, 50.0f,  4,  4, {252, 220,  45, 255}};
        case BloonKind::BLACK:    return {  1, 3.0f, 48.0f,  6,  5, { 48,  48,  58, 255}};
        case BloonKind::CAMO:     return {  2, 3.4f, 56.0f,  8,  6, {255, 255, 255, 255}};
        case BloonKind::IRON:     return {  4, 2.5f, 58.0f, 12,  8, {255, 255, 255, 255}};
        case BloonKind::ZEPPELIN: return {550, 2.3f, 220.0f, 120, 60, {255, 255, 255, 255}};
    }
    return {1, 2.0f, 44.0f, 1, 1, {255, 255, 255, 255}};
}

enum class TowerKind {
    DART, DART_FAST, CANNON, CANNON_FAST, BOAT_DART, BOAT_DART_FAST, BOAT_CANNON, BOAT_CANNON_FAST
};

struct TowerSpec {
    const char* name;
    Tex tex;
    int cost;
    float range;
    int cooldown;     // frames between shots
    float projSpeed;
    int damage;
    float splash;     // 0 = single target
    bool water;
    bool fast;
};

constexpr TowerSpec towerSpec(TowerKind k) {
    switch (k) {
        case TowerKind::DART:             return {"Dart Monkey",   TEX_TOWER_DART,             150, 220.0f, 26, 17.0f, 1,   0.0f, false, false};
        case TowerKind::DART_FAST:        return {"Fast Monkey",   TEX_TOWER_DART_FAST,        250, 255.0f, 12, 20.0f, 2,   0.0f, false, true};
        case TowerKind::CANNON:           return {"Bomb Cannon",   TEX_TOWER_CANNON,           250, 210.0f, 50, 12.0f, 3,  95.0f, false, false};
        case TowerKind::CANNON_FAST:      return {"Fast Cannon",   TEX_TOWER_CANNON_FAST,      350, 235.0f, 26, 14.0f, 5, 115.0f, false, true};
        case TowerKind::BOAT_DART:        return {"Monkey Boat",   TEX_TOWER_BOAT_DART,        250, 265.0f, 22, 18.0f, 2,   0.0f, true,  false};
        case TowerKind::BOAT_DART_FAST:   return {"Fast Boat",     TEX_TOWER_BOAT_DART_FAST,   350, 290.0f, 11, 22.0f, 3,   0.0f, true,  true};
        case TowerKind::BOAT_CANNON:      return {"Cannon Boat",   TEX_TOWER_BOAT_CANNON,      350, 250.0f, 44, 13.0f, 4, 105.0f, true,  false};
        case TowerKind::BOAT_CANNON_FAST: return {"Fast C-Boat",   TEX_TOWER_BOAT_CANNON_FAST, 450, 275.0f, 24, 15.0f, 6, 120.0f, true,  true};
    }
    return {"Dart Monkey", TEX_TOWER_DART, 150, 200.0f, 28, 16.0f, 1, 0.0f, false, false};
}

constexpr int BOOTS_UPGRADE_COST = 200;
constexpr int HAT_UPGRADE_COST = 150;
constexpr int SUIT_UPGRADE_COST = 250;

struct Bloon {
    BloonKind kind;
    float dist = 0.0f;
    float speedMul = 1.0f;
    int hp = 1;
    int maxHp = 1;
    int hitFlash = 0;
    bool alive = true;
    int animOffset = 0;
};

struct Tower {
    TowerKind kind;
    Vec2 pos;
    double angle = 0.0;
    int cd = 0;
    int animTimer = 0;   // > 0 plays 4-frame attack animation
};

struct Projectile {
    Vec2 pos;
    Vec2 vel;
    float radius = 26.0f;
    int damage = 1;
    float splash = 0.0f;
    bool isBomb = false;
    bool fromPlayer = false;
    int life = 90;
    int targetIdx = -1;
};

enum class FxKind { POP, EXPLOSION, SPARKLE, DUST };

struct Fx {
    FxKind kind;
    Vec2 pos;
    int age = 0;
    int maxAge = 24;
    float size = 90.0f;
    SDL_Color tint{255, 255, 255, 255};
};

struct FloatText {
    std::string text;
    Vec2 pos;
    SDL_Color color;
    int age = 0;
    int maxAge = 55;
    float scale = 2.0f;
};

struct SpawnEntry {
    int atFrame; // relative to wave start
    BloonKind kind;
    float speedMul = 1.0f;
};

// ============================================================================
// 6. Scripted Director & Simulation State
// ============================================================================

enum class Phase {
    MAP_SELECT,
    R1_SETUP,
    R1_COMBAT,
    UPGRADE_SHOW,
    R2_SETUP,
    R2_COMBAT,
    SUIT_UPGRADE,
    R3_SETUP,
    R3_COMBAT,
    R4_SETUP,
    R4_COMBAT,
    DEFEAT,
};

constexpr int TOTAL_ROUNDS = 4;

// Matches the keyboard sheet's five frames, ordered from left to right.
enum class MovementInput { Idle, Up, Down, Left, Right };

MovementInput movementInputFor(Vec2 displacement) {
    if (len(displacement) < 0.001f) return MovementInput::Idle;
    if (std::fabs(displacement.x) >= std::fabs(displacement.y)) {
        return displacement.x > 0.0f ? MovementInput::Right : MovementInput::Left;
    }
    return displacement.y > 0.0f ? MovementInput::Down : MovementInput::Up;
}

struct PlayerWaypoint {
    Vec2 pos;
    bool jump;       // true = leap over the path from previous pos to this pos
    int waitFrames;  // pause at waypoint while fighting
};

// Grass positions alongside the busy sections of Meadow's path.
constexpr std::array<Vec2, 10> COMBAT_POSTS{{
    {405, 260}, {405, 365}, {405, 510}, {405, 610}, {405, 765},
    {650, 410}, {650, 520}, {650, 610}, {650, 770},
    {890, 610},
}};
constexpr std::array<Vec2, 3> JUMP_POSTS{{{405, 610}, {650, 610}, {890, 610}}};

int playerZone(Vec2 pos) {
    if (pos.x < 517) return 0;
    if (pos.x < 766) return 1;
    return 2;
}

struct PlacementAction {
    int shopSlot;    // 0..3 index in CARD_RECTS
    TowerKind kind;
    Vec2 pos;
    int startFrame;  // relative to setup phase start
    int placeFrame;  // relative to setup phase start
    bool showInvalidHint = false; // briefly hover grass before entering pond
};

struct Sim {
    Path path = makeMeadowPath();
    Rng rng;
    int frame = 0;
    Phase phase = Phase::MAP_SELECT;
    int phaseFrame = 0;

    int money = 700;
    int lives = 100;
    int round = 0; // 1..4 once map starts
    int totalPops = 0;
    bool hasGoldenBoots = false;
    bool hasGoggles = false;
    bool hasRoyalSuit = false;
    bool startPressed = false;
    int damageFlash = 0;
    int shakeFrames = 0;
    bool zeppelinAnnounced = false;
    bool zeppelinPopped = false;

    // Cursor (scripted pointer)
    Vec2 cursorPos{960, 880};
    bool cursorPressed = false;
    int dragActive = 0; // 0 none, 1 valid, -1 invalid
    TowerKind dragKind = TowerKind::DART;
    Vec2 dragPos{};

    // Map select highlight
    int hoveredMap = -1;
    int selectedMap = -1;
    bool playPressed = false;

    // Player character
    Vec2 playerPos{405, 430};
    int playerDir = 1; // 0=up, 1=down, 2=right, 3=left
    MovementInput movementInput = MovementInput::Idle;
    int playerWalkTick = 0;
    bool playerMoving = false;
    int playerShootCd = 0;
    int playerShootAnim = 0;
    bool playerJumping = false;
    Vec2 jumpFrom{}, jumpTo{};
    int jumpT = 0, jumpDur = 28;
    float jumpZ = 0.0f;

    // Waypoint patrol queue
    std::vector<PlayerWaypoint> route;
    size_t routeIdx = 0;
    int waitTimer = 0;
    int nextMoveDecision = 0;
    int combatJumpsRemaining = 0;
    int immuneTextCooldown = 0;

    // Entities
    std::vector<Bloon> bloons;
    std::vector<Tower> towers;
    std::vector<Projectile> projs;
    std::vector<Fx> fxs;
    std::vector<FloatText> texts;

    // Spawning
    std::vector<SpawnEntry> wave;
    size_t waveIdx = 0;

    // Banner text (for round complete / upgrade / zeppelin)
    std::string bannerLine1;
    std::string bannerLine2;
    SDL_Color bannerColor{255, 225, 95, 255};
    int bannerTimer = 0;

    // Current setup sequence
    std::vector<PlacementAction> actions;

    // ---------------- Script helpers ----------------

    void reset() {
        *this = Sim{};
        path = makeMeadowPath();
    }

    void enterPhase(Phase p) {
        phase = p;
        phaseFrame = 0;
        dragActive = 0;
        startPressed = false;
        cursorPressed = false;
        actions.clear();
        route.clear();
        routeIdx = 0;
        waitTimer = 0;
        nextMoveDecision = frame;
        combatJumpsRemaining = p == Phase::R3_COMBAT ? 2 : (hasGoldenBoots ? 1 : 0);

        if (p == Phase::R1_SETUP) {
            round = 1;
            money = 700;
            lives = 100;
            playerPos = {405, 420};
            playerDir = 1;
            actions = {
                {0, TowerKind::DART,   {395, 315},  20,  90, false},
                {1, TowerKind::CANNON, {635, 465}, 105, 175, false},
            };
        } else if (p == Phase::R1_COMBAT) {
            wave.clear();
            waveIdx = 0;
            int t = 10;
            for (int i = 0; i < 6; ++i) { wave.push_back({t, BloonKind::RED});    t += 32; }
            for (int i = 0; i < 6; ++i) { wave.push_back({t, BloonKind::BLUE});   t += 30; }
            for (int i = 0; i < 6; ++i) { wave.push_back({t, BloonKind::GREEN});  t += 28; }
            for (int i = 0; i < 6; ++i) { wave.push_back({t, BloonKind::YELLOW}); t += 24; }
            for (int i = 0; i < 3; ++i) { wave.push_back({t, BloonKind::BLACK});  t += 36; }
        } else if (p == Phase::UPGRADE_SHOW) {
            bannerLine1 = "ROUND 1 COMPLETE!";
            bannerLine2 = "BONUS +$250";
            bannerColor = {255, 225, 95, 255};
            bannerTimer = 85;
            money += 250;
        } else if (p == Phase::R2_SETUP) {
            round = 2;
            actions = {
                {2, TowerKind::BOAT_DART, {1130, 495}, 25, 145, true},
            };
        } else if (p == Phase::R2_COMBAT) {
            wave.clear();
            waveIdx = 0;
            int t = 10;
            for (int i = 0; i < 8; ++i)  { wave.push_back({t, BloonKind::BLUE});   t += 22; }
            for (int i = 0; i < 8; ++i)  { wave.push_back({t, BloonKind::YELLOW}); t += 20; }
            for (int i = 0; i < 10; ++i) { wave.push_back({t, BloonKind::CAMO});   t += 26; }
            for (int i = 0; i < 8; ++i)  { wave.push_back({t, BloonKind::IRON});   t += 34; }
            for (int i = 0; i < 6; ++i)  { wave.push_back({t, BloonKind::CAMO});   t += 20; }
        } else if (p == Phase::SUIT_UPGRADE) {
            constexpr int roundBonus = 450;
            bannerLine1 = "ROUND 2 COMPLETE!";
            bannerLine2 = "BONUS +$" + std::to_string(roundBonus);
            bannerColor = {255, 225, 95, 255};
            bannerTimer = 75;
            money += roundBonus;
        } else if (p == Phase::R3_SETUP) {
            round = 3;
            actions = {
                {0, TowerKind::DART_FAST,        { 410, 560},  25,  90, false},
                {1, TowerKind::CANNON_FAST,      { 635, 620}, 105, 170, false},
            };
        } else if (p == Phase::R3_COMBAT) {
            wave.clear();
            waveIdx = 0;
            zeppelinAnnounced = false;
            zeppelinPopped = false;
            bannerLine1 = "ROUND 3: ZEPPELIN";
            bannerLine2 = "FOLLOW THE BOSS!";
            bannerColor = {255, 225, 95, 255};
            bannerTimer = 120;
            wave.push_back({35, BloonKind::ZEPPELIN});
        } else if (p == Phase::R4_SETUP) {
            round = TOTAL_ROUNDS;
            actions = {
                {3, TowerKind::BOAT_CANNON_FAST, {1130, 645},  95, 155, false},
                {2, TowerKind::BOAT_DART_FAST,   { 880, 492}, 165, 225, false},
                {0, TowerKind::DART_FAST,        { 665, 795}, 235, 295, false},
            };
            int finalTowerBudget = 0;
            for (const PlacementAction& action : actions) finalTowerBudget += towerSpec(action.kind).cost;
            const int roundBonus = std::max(0, finalTowerBudget - money);
            money += roundBonus;
            bannerLine1 = "ROUND 3 COMPLETE!";
            bannerLine2 = roundBonus > 0 ? "BONUS +$" + std::to_string(roundBonus) : "FINAL ROUND AHEAD";
            bannerColor = {255, 225, 95, 255};
            bannerTimer = 90;
        } else if (p == Phase::R4_COMBAT) {
            wave.clear();
            waveIdx = 0;
            zeppelinAnnounced = false;
            zeppelinPopped = false;
            // Tightly packed opening swarm
            int t = 8;
            for (int i = 0; i < 18; ++i) { wave.push_back({t, BloonKind::YELLOW, 1.15f}); t += 10; }
            for (int i = 0; i < 14; ++i) { wave.push_back({t, BloonKind::CAMO,   1.18f}); t += 12; }
            for (int i = 0; i < 12; ++i) { wave.push_back({t, BloonKind::IRON,   1.12f}); t += 14; }
            // THE ZEPPELIN BOSS!
            wave.push_back({t + 15, BloonKind::ZEPPELIN, 1.0f});
            // Relentless backup swarm behind & around the Zeppelin
            int t2 = t + 50;
            for (int i = 0; i < 25; ++i) { wave.push_back({t2, BloonKind::YELLOW, 1.25f}); t2 += 9; }
            for (int i = 0; i < 22; ++i) { wave.push_back({t2, BloonKind::CAMO,   1.25f}); t2 += 10; }
            for (int i = 0; i < 20; ++i) { wave.push_back({t2, BloonKind::IRON,   1.20f}); t2 += 11; }
            for (int i = 0; i < 30; ++i) { wave.push_back({t2, BloonKind::BLACK,  1.28f}); t2 += 7; }
            for (int i = 0; i < 40; ++i) { wave.push_back({t2, BloonKind::RED,    1.45f}); t2 += 5; }
        } else if (p == Phase::DEFEAT) {
            bannerTimer = 0;
            cursorPressed = false;
        }
    }

    Vec2 centerOf(SDL_FRect r) const { return {r.x + r.w * 0.5f, r.y + r.h * 0.5f}; }

    void spawnFx(FxKind k, Vec2 pos, float size, int maxAge, SDL_Color tint = {255, 255, 255, 255}) {
        fxs.push_back({k, pos, 0, maxAge, size, tint});
    }

    void spawnText(const std::string& text, Vec2 pos, SDL_Color col, float scale = 2.0f, int maxAge = 50) {
        texts.push_back({text, pos, col, 0, maxAge, scale});
    }

    void placeTower(TowerKind kind, Vec2 pos) {
        TowerSpec sp = towerSpec(kind);
        if (money < sp.cost) return;
        money -= sp.cost;
        towers.push_back({kind, pos, 0.0, 12, 0});
        spawnFx(FxKind::SPARKLE, pos, 115.0f, 22, sp.water ? SDL_Color{120, 230, 255, 255} : SDL_Color{255, 240, 130, 255});
        spawnText(sp.water ? "BOAT!" : (sp.fast ? "FAST!" : "-$" + std::to_string(sp.cost)),
                  {pos.x, pos.y - 48}, sp.water ? SDL_Color{120, 235, 255, 255} : SDL_Color{255, 230, 100, 255}, 2.1f, 45);
    }

    void burstZeppelin(Vec2 pos, float zDist) {
        zeppelinPopped = true;
        shakeFrames = 26;
        bannerLine1 = "ZEPPELIN POPPED!";
        bannerLine2 = phase == Phase::R3_COMBAT ? "ROUND 3 CLEAR!" : "SWARM INCOMING!";
        bannerColor = {255, 110, 75, 255};
        bannerTimer = 110;

        // Multi-explosion spectacle
        for (int i = 0; i < 6; ++i) {
            Vec2 off{rng.range(-85, 85), rng.range(-55, 55)};
            spawnFx(FxKind::EXPLOSION, pos + off, rng.range(160, 250), 36);
        }

        // Round 3 is a duel. The final Zeppelin releases the full swarm.
        if (phase == Phase::R3_COMBAT) return;

        // Release a huge wave of bloons directly onto the path!
        const int totalChildren = 68;
        for (int i = 0; i < totalChildren; ++i) {
            BloonKind ck = BloonKind::YELLOW;
            if (i < 10) ck = BloonKind::IRON;
            else if (i < 22) ck = BloonKind::CAMO;
            else if (i < 34) ck = BloonKind::BLACK;
            else if (i < 46) ck = BloonKind::YELLOW;
            else if (i < 58) ck = BloonKind::BLUE;
            else ck = BloonKind::CAMO;

            BloonSpec sp = bloonSpec(ck);
            float spread = (static_cast<float>(i) - totalChildren * 0.55f) * 20.0f;
            float d = std::clamp(zDist + spread, 20.0f, path.total - 40.0f);
            Bloon b;
            b.kind = ck;
            b.dist = d;
            b.speedMul = rng.range(1.45f, 2.45f);
            b.hp = sp.hp;
            b.maxHp = sp.hp;
            b.animOffset = int(rng.next() % 16);
            bloons.push_back(b);
        }
    }

    void popBloon(Bloon& b) {
        if (!b.alive) return;
        b.alive = false;
        ++totalPops;
        const BloonSpec sp = bloonSpec(b.kind);
        const float poppedDist = b.dist;
        const float speedMul = b.speedMul;
        const Vec2 pos = path.sample(poppedDist);
        money += sp.reward;

        if (b.kind == BloonKind::ZEPPELIN) {
            burstZeppelin(pos, poppedDist);
            return;
        }

        spawnFx(FxKind::POP, pos, b.kind == BloonKind::IRON ? 92.0f : 72.0f, 20);

        // Layer splitting on pop (subtle, readable cascades)
        BloonKind child = BloonKind::RED;
        int count = 0;
        if (b.kind == BloonKind::IRON) { child = BloonKind::BLACK; count = 1; }
        else if (b.kind == BloonKind::BLACK) { child = BloonKind::YELLOW; count = 2; }
        else if (b.kind == BloonKind::CAMO) { child = BloonKind::GREEN; count = 1; }
        else if (b.kind == BloonKind::YELLOW) { child = BloonKind::BLUE; count = 1; }
        else if (b.kind == BloonKind::GREEN) { child = BloonKind::BLUE; count = 1; }
        else if (b.kind == BloonKind::BLUE) { child = BloonKind::RED; count = 1; }

        for (int i = 0; i < count; ++i) {
            BloonSpec cs = bloonSpec(child);
            float off = count == 2 ? (i == 0 ? -16.0f : 16.0f) : 0.0f;
            Bloon nb;
            nb.kind = child;
            nb.dist = std::clamp(poppedDist + off, 0.0f, path.total - 5.0f);
            nb.speedMul = speedMul;
            nb.hp = cs.hp;
            nb.maxHp = cs.hp;
            bloons.push_back(nb);
        }
    }

    bool canDamage(BloonKind kind, bool fromPlayer, bool isBomb) const {
        if (kind == BloonKind::CAMO) return fromPlayer && hasGoggles;
        if (kind == BloonKind::IRON) return isBomb;
        return true;
    }

    float playerRange() const {
        return hasGoggles ? 420.0f : (hasGoldenBoots ? 340.0f : 285.0f);
    }

    int pickTarget(Vec2 from, float range, bool fromPlayer, bool isBomb) const {
        int best = -1;
        float bestDist = -1.0f;
        for (size_t i = 0; i < bloons.size(); ++i) {
            const Bloon& b = bloons[i];
            if (!b.alive || !canDamage(b.kind, fromPlayer, isBomb)) continue;
            Vec2 bp = path.sample(b.dist);
            if (dist(from, bp) > range) continue;
            if (b.kind == BloonKind::ZEPPELIN) return static_cast<int>(i);
            // The player is responsible for Camo, while towers can handle ordinary bloons.
            if (fromPlayer && b.kind == BloonKind::CAMO) {
                if (best < 0 || bloons[best].kind != BloonKind::CAMO || b.dist > bestDist) {
                    bestDist = b.dist;
                    best = static_cast<int>(i);
                }
                continue;
            }
            if (fromPlayer && best >= 0 && bloons[best].kind == BloonKind::CAMO) continue;
            if (b.dist > bestDist) {
                bestDist = b.dist;
                best = static_cast<int>(i);
            }
        }
        return best;
    }

    void chooseCombatPosition() {
        nextMoveDecision = frame + 65;
        const int zone = playerZone(playerPos);
        const float range = playerRange();
        auto score = [&](Vec2 pos) {
            float result = 0.0f;
            for (const Bloon& b : bloons) {
                if (!b.alive || !canDamage(b.kind, true, false)) continue;
                const float d = dist(pos, path.sample(b.dist));
                if (d > range) continue;
                const float weight = b.kind == BloonKind::CAMO ? 4.0f
                    : (b.kind == BloonKind::ZEPPELIN ? 8.0f : 1.0f);
                result += weight * (1.0f - 0.9f * d / range);
            }
            return result;
        };

        Vec2 best = playerPos;
        float bestScore = score(playerPos) + 0.3f;
        for (Vec2 post : COMBAT_POSTS) {
            const int difference = std::abs(playerZone(post) - zone);
            if (difference > 1 || (difference && combatJumpsRemaining == 0)) continue;
            const float candidateScore = score(post) - dist(playerPos, post) * 0.0015f - difference * 1.8f;
            if (candidateScore > bestScore) {
                bestScore = candidateScore;
                best = post;
            }
        }
        if (dist(best, playerPos) < 1.0f) return;

        route.clear();
        routeIdx = 0;
        const int destinationZone = playerZone(best);
        if (destinationZone != zone) {
            route.push_back({JUMP_POSTS[zone], false, 0});
            route.push_back({JUMP_POSTS[destinationZone], true, 20});
            --combatJumpsRemaining;
        }
        route.push_back({best, false, 0});
    }

    void stepSetupScript(Phase nextPhase, int endFrame) {
        Vec2 rest{PANEL_X + 240.0f, 880.0f};
        cursorPressed = false;
        dragActive = 0;

        Vec2 targetPos = rest;
        int prevEnd = 0;
        for (const auto& act : actions) {
            Vec2 cardCenter = centerOf(CARD_RECTS[act.shopSlot]);
            if (phaseFrame < act.startFrame) {
                float t = float(phaseFrame - prevEnd) / float(std::max(1, act.startFrame - prevEnd));
                cursorPos = lerp(rest, cardCenter, smoothstep(t));
                return;
            }
            if (phaseFrame < act.placeFrame) {
                float t = float(phaseFrame - act.startFrame) / float(std::max(1, act.placeFrame - act.startFrame));
                dragKind = act.kind;
                dragActive = 1;
                if (act.showInvalidHint && t < 0.45f) {
                    // Briefly drag over grass to demonstrate water-only validation!
                    float u = smoothstep(t / 0.45f);
                    cursorPos = lerp(cardCenter, {920, 340}, u);
                    dragPos = cursorPos;
                    dragActive = -1;
                } else if (act.showInvalidHint) {
                    float u = smoothstep((t - 0.45f) / 0.55f);
                    cursorPos = lerp({920, 340}, act.pos, u);
                    dragPos = cursorPos;
                    dragActive = u > 0.72f ? 1 : -1;
                } else {
                    cursorPos = lerp(cardCenter, act.pos, smoothstep(t));
                    dragPos = cursorPos;
                }
                if (phaseFrame < act.startFrame + 10) cursorPressed = true;
                return;
            }
            if (phaseFrame == act.placeFrame) {
                placeTower(act.kind, act.pos);
                cursorPos = act.pos;
                cursorPressed = true;
                return;
            }
            rest = act.pos;
            prevEnd = act.placeFrame;
        }

        // Move to Start button and press it
        Vec2 startCenter = centerOf(START_BTN);
        int clickFrame = endFrame - 18;
        if (phaseFrame < clickFrame) {
            float t = float(phaseFrame - prevEnd) / float(std::max(1, clickFrame - prevEnd));
            cursorPos = lerp(rest, startCenter, smoothstep(t));
        } else {
            cursorPos = startCenter;
            cursorPressed = true;
            startPressed = true;
        }
        if (phaseFrame >= endFrame) {
            enterPhase(nextPhase);
        }
    }

    bool stepEquipment(int slot, int clickFrame, bool& equipped, int cost,
                       const char* title, const char* effect) {
        const Vec2 cardCenter = centerOf(GEAR_CARDS[slot]);
        cursorPressed = phaseFrame >= clickFrame && phaseFrame < clickFrame + 15;
        cursorPos = lerp(cursorPos, phaseFrame < clickFrame + 15
            ? cardCenter : Vec2{PANEL_X + 240.0f, 880.0f}, 0.12f);
        if (phaseFrame != clickFrame || equipped || money < cost) return false;

        money -= cost;
        equipped = true;
        bannerLine1 = title;
        bannerLine2 = effect;
        bannerColor = {255, 220, 75, 255};
        bannerTimer = 110;
        spawnFx(FxKind::SPARKLE, playerPos, 170.0f, 34, {255, 225, 80, 255});
        spawnText("-$" + std::to_string(cost), {playerPos.x, playerPos.y - 72},
                  {255, 235, 95, 255}, 2.4f, 65);
        return true;
    }

    void stepPlayer() {
        playerMoving = false;
        if (playerShootCd > 0) --playerShootCd;
        if (playerShootAnim > 0) --playerShootAnim;

        // Jumping arc over the path!
        if (playerJumping) {
            ++jumpT;
            float t = std::clamp(float(jumpT) / float(jumpDur), 0.0f, 1.0f);
            playerPos = lerp(jumpFrom, jumpTo, t);
            jumpZ = 4.0f * 130.0f * t * (1.0f - t);
            Vec2 d = jumpTo - jumpFrom;
            if (std::fabs(d.x) >= std::fabs(d.y)) playerDir = d.x >= 0 ? 2 : 3;
            else playerDir = d.y >= 0 ? 1 : 0;
            playerMoving = true;
            if (jumpT % 3 == 0) spawnFx(FxKind::DUST, {playerPos.x, playerPos.y + 18}, 42.0f, 14, {255, 225, 110, 220});
            if (jumpT >= jumpDur) {
                playerJumping = false;
                jumpZ = 0.0f;
                spawnFx(FxKind::DUST, {playerPos.x, playerPos.y + 30}, 82.0f, 18, {235, 215, 175, 220});
                ++routeIdx;
                waitTimer = 18;
            }
            return;
        }

        const bool fighting = phase == Phase::R1_COMBAT || phase == Phase::R2_COMBAT ||
            phase == Phase::R3_COMBAT || phase == Phase::R4_COMBAT;
        if (fighting && routeIdx >= route.size() && frame >= nextMoveDecision) chooseCombatPosition();

        // Finish a deliberate route before selecting a new position near a crowd.
        if (routeIdx < route.size()) {
            const auto& wp = route[routeIdx];
            float speed = hasGoldenBoots ? 5.6f : 2.5f;
            if (waitTimer > 0) {
                --waitTimer;
            } else {
                float d = dist(playerPos, wp.pos);
                if (wp.jump && d > 18.0f) {
                    playerJumping = true;
                    jumpFrom = playerPos;
                    jumpTo = wp.pos;
                    jumpT = 0;
                    jumpDur = 28;
                    spawnText("JUMP!", {playerPos.x, playerPos.y - 68}, {255, 235, 95, 255}, 2.4f, 40);
                    spawnFx(FxKind::DUST, {playerPos.x, playerPos.y + 30}, 70.0f, 16, {255, 225, 120, 220});
                    return;
                } else if (d <= speed) {
                    playerPos = wp.pos;
                    waitTimer = wp.waitFrames;
                    ++routeIdx;
                } else {
                    Vec2 dir = (wp.pos - playerPos) * (1.0f / d);
                    playerPos = playerPos + dir * speed;
                    playerMoving = true;
                    ++playerWalkTick;
                    if (std::fabs(dir.x) >= std::fabs(dir.y)) playerDir = dir.x >= 0 ? 2 : 3;
                    else playerDir = dir.y >= 0 ? 1 : 0;
                    if (hasGoldenBoots && playerWalkTick % 4 == 0) {
                        spawnFx(FxKind::DUST, {playerPos.x - dir.x * 16, playerPos.y + 32}, 38.0f, 12, {255, 165, 55, 210});
                    }
                }
            }
        }

        // Player shoots darts at bloons within range during combat
        if (fighting) {
            const int cdMax = hasRoyalSuit ? 10 : (hasGoldenBoots ? 13 : 19);
            if (playerShootCd <= 0) {
                int tgt = pickTarget(playerPos, playerRange(), true, false);
                if (tgt >= 0) {
                    Vec2 bp = path.sample(bloons[tgt].dist);
                    Vec2 dir = bp - playerPos;
                    float l = std::max(1.0f, len(dir));
                    dir = dir * (1.0f / l);
                    Projectile pr;
                    pr.pos = playerPos + dir * 24.0f;
                    pr.vel = dir * 20.0f;
                    pr.radius = 28.0f;
                    pr.damage = hasRoyalSuit ? 3 : (hasGoldenBoots ? 2 : 1);
                    pr.fromPlayer = true;
                    pr.life = 45;
                    pr.targetIdx = tgt;
                    projs.push_back(pr);
                    playerShootCd = cdMax;
                    playerShootAnim = 12;
                    if (std::fabs(dir.x) >= std::fabs(dir.y)) playerDir = dir.x >= 0 ? 2 : 3;
                    else playerDir = dir.y >= 0 ? 1 : 0;
                }
            }
        }
    }

    void stepCombat() {
        // Spawn scheduled bloons
        while (waveIdx < wave.size() && phaseFrame >= wave[waveIdx].atFrame) {
            const auto& e = wave[waveIdx++];
            BloonSpec sp = bloonSpec(e.kind);
            Bloon b;
            b.kind = e.kind;
            b.dist = 0.0f;
            b.speedMul = e.speedMul;
            b.hp = sp.hp;
            b.maxHp = sp.hp;
            b.animOffset = int(rng.next() % 16);
            bloons.push_back(b);

            if (e.kind == BloonKind::ZEPPELIN && !zeppelinAnnounced) {
                zeppelinAnnounced = true;
                bannerLine1 = "WARNING: ZEPPELIN!";
                bannerLine2 = phase == Phase::R3_COMBAT ? "FOLLOW THE BOSS!" : "FOCUS FIRE!";
                bannerColor = {255, 95, 70, 255};
                bannerTimer = 95;
            }
            const bool firstOfKind = std::none_of(wave.begin(), wave.begin() + waveIdx - 1,
                [&](const SpawnEntry& entry) { return entry.kind == e.kind; });
            if (phase == Phase::R2_COMBAT && e.kind == BloonKind::CAMO && firstOfKind) {
                bannerLine1 = "CAMO BLOONS!";
                bannerLine2 = "PLAYER CAN SEE THEM";
                bannerColor = {150, 230, 120, 255};
                bannerTimer = 110;
            } else if (phase == Phase::R2_COMBAT && e.kind == BloonKind::IRON && firstOfKind) {
                bannerLine1 = "IRON BLOONS!";
                bannerLine2 = "BOMBS ONLY";
                bannerColor = {200, 220, 245, 255};
                bannerTimer = 110;
            }
        }

        // Move bloons
        for (size_t i = 0; i < bloons.size(); ++i) {
            Bloon& b = bloons[i];
            if (!b.alive) continue;
            if (b.hitFlash > 0) --b.hitFlash;
            BloonSpec sp = bloonSpec(b.kind);
            b.dist += sp.speed * b.speedMul;
            if (b.dist >= path.total) {
                b.alive = false;
                lives = std::max(0, lives - sp.leakDamage);
                damageFlash = 18;
                shakeFrames = std::max(shakeFrames, 8);
                if (lives == 0 && phase != Phase::DEFEAT) {
                    enterPhase(Phase::DEFEAT);
                    return;
                }
            }
        }

        // Towers target & fire
        for (Tower& tw : towers) {
            TowerSpec sp = towerSpec(tw.kind);
            if (tw.animTimer > 0) --tw.animTimer;
            if (tw.cd > 0) --tw.cd;
            int tgt = pickTarget(tw.pos, sp.range, false, sp.splash > 0.0f);
            if (tgt >= 0) {
                Vec2 bp = path.sample(bloons[tgt].dist);
                tw.angle = facingDegUp(tw.pos, bp);
                if (tw.cd <= 0) {
                    Vec2 dir = bp - tw.pos;
                    float l = std::max(1.0f, len(dir));
                    dir = dir * (1.0f / l);
                    Projectile pr;
                    pr.pos = tw.pos + dir * 24.0f;
                    pr.vel = dir * sp.projSpeed;
                    pr.radius = sp.splash > 0 ? 34.0f : 28.0f;
                    pr.damage = sp.damage;
                    pr.splash = sp.splash;
                    pr.isBomb = sp.splash > 0;
                    pr.life = 55;
                    pr.targetIdx = tgt;
                    projs.push_back(pr);
                    tw.cd = sp.cooldown;
                    tw.animTimer = 12;
                }
            }
        }

        // Move projectiles & resolve collisions
        size_t bloonCountStart = bloons.size();
        for (Projectile& pr : projs) {
            if (pr.life <= 0) continue;
            // Gentle homing onto original target for snappy hit feel on fast bloons
            if (pr.targetIdx >= 0 && pr.targetIdx < int(bloonCountStart) && bloons[pr.targetIdx].alive) {
                Vec2 bp = path.sample(bloons[pr.targetIdx].dist);
                float spd = len(pr.vel);
                Vec2 desired = bp - pr.pos;
                float dl = len(desired);
                if (dl > 1.0f) pr.vel = desired * (spd / dl);
            }
            pr.pos = pr.pos + pr.vel;
            --pr.life;

            // Check impact
            int hitIdx = -1;
            for (size_t i = 0; i < bloons.size(); ++i) {
                if (!bloons[i].alive || (bloons[i].kind == BloonKind::CAMO && !canDamage(bloons[i].kind, pr.fromPlayer, pr.isBomb))) continue;
                float hitR = bloons[i].kind == BloonKind::ZEPPELIN ? 82.0f : (bloonSpec(bloons[i].kind).size * 0.48f);
                if (dist(pr.pos, path.sample(bloons[i].dist)) <= hitR + (pr.isBomb ? 18.0f : 14.0f)) {
                    hitIdx = static_cast<int>(i);
                    break;
                }
            }
            if (hitIdx >= 0) {
                pr.life = 0;
                if (!canDamage(bloons[hitIdx].kind, pr.fromPlayer, pr.isBomb)) {
                    if (immuneTextCooldown == 0) {
                        spawnText("IMMUNE", path.sample(bloons[hitIdx].dist), {215, 230, 255, 255}, 1.8f, 38);
                        immuneTextCooldown = 90;
                    }
                    continue;
                }
                if (pr.splash > 0.0f) {
                    spawnFx(FxKind::EXPLOSION, pr.pos, pr.splash * 2.0f, 24);
                    // Apply area damage to existing bloons (snapshot size so spawned children aren't insta-wiped)
                    const size_t n = bloons.size();
                    for (size_t i = 0; i < n; ++i) {
                        if (!bloons[i].alive || !canDamage(bloons[i].kind, pr.fromPlayer, pr.isBomb)) continue;
                        float rad = pr.splash + (bloons[i].kind == BloonKind::ZEPPELIN ? 65.0f : 16.0f);
                        if (dist(pr.pos, path.sample(bloons[i].dist)) <= rad) {
                            bloons[i].hp -= pr.damage;
                            bloons[i].hitFlash = 4;
                            if (bloons[i].hp <= 0) popBloon(bloons[i]);
                        }
                    }
                } else {
                    Bloon& b = bloons[hitIdx];
                    b.hp -= pr.damage;
                    b.hitFlash = 4;
                    if (b.hp <= 0) popBloon(b);
                    else if (b.kind == BloonKind::ZEPPELIN) spawnFx(FxKind::POP, pr.pos, 46.0f, 12);
                }
            }
        }

        // Compact surviving bloons and remap projectile targets to their new indices.
        std::vector<int> targetIndices(bloons.size(), -1);
        size_t aliveCount = 0;
        for (size_t i = 0; i < bloons.size(); ++i) {
            if (!bloons[i].alive) continue;
            targetIndices[i] = static_cast<int>(aliveCount);
            if (aliveCount != i) bloons[aliveCount] = bloons[i];
            ++aliveCount;
        }
        bloons.resize(aliveCount);
        for (Projectile& pr : projs) {
            if (pr.targetIdx >= 0) pr.targetIdx = targetIndices[pr.targetIdx];
        }
        projs.erase(std::remove_if(projs.begin(), projs.end(), [](const Projectile& p) { return p.life <= 0; }), projs.end());

        // Let the third-round boss explosion and victory banner play before setting up Round 4.
        if (waveIdx >= wave.size() && bloons.empty()) {
            if (phase == Phase::R1_COMBAT) enterPhase(Phase::UPGRADE_SHOW);
            else if (phase == Phase::R2_COMBAT) enterPhase(Phase::SUIT_UPGRADE);
            else if (phase == Phase::R3_COMBAT && bannerTimer == 0) enterPhase(Phase::R4_SETUP);
        }
    }

    void step() {
        const Vec2 previousPlayerPos = playerPos;
        const Phase previousPhase = phase;
        ++frame;
        ++phaseFrame;
        if (bannerTimer > 0) --bannerTimer;
        if (damageFlash > 0) --damageFlash;
        if (shakeFrames > 0) --shakeFrames;
        if (immuneTextCooldown > 0) --immuneTextCooldown;

        // Update FX and floating texts
        for (Fx& fx : fxs) ++fx.age;
        fxs.erase(std::remove_if(fxs.begin(), fxs.end(), [](const Fx& x) { return x.age >= x.maxAge; }), fxs.end());
        for (FloatText& t : texts) { ++t.age; t.pos.y -= 0.7f; }
        texts.erase(std::remove_if(texts.begin(), texts.end(), [](const FloatText& x) { return x.age >= x.maxAge; }), texts.end());

        switch (phase) {
            case Phase::MAP_SELECT: {
                cursorPressed = false;
                playPressed = false;
                Vec2 c0 = {960, 890};
                Vec2 cDesert = centerOf(MAP_CARDS[1]);
                Vec2 cSpace  = centerOf(MAP_CARDS[2]);
                Vec2 cMeadow = centerOf(MAP_CARDS[0]);
                Vec2 cPlay   = centerOf(PLAY_BTN);
                if (phaseFrame < 48) {
                    cursorPos = lerp(c0, cDesert, smoothstep(phaseFrame / 48.0f));
                    hoveredMap = phaseFrame > 32 ? 1 : -1;
                } else if (phaseFrame < 98) {
                    cursorPos = lerp(cDesert, cSpace, smoothstep((phaseFrame - 48) / 50.0f));
                    hoveredMap = phaseFrame > 74 ? 2 : 1;
                } else if (phaseFrame < 148) {
                    cursorPos = lerp(cSpace, cMeadow, smoothstep((phaseFrame - 98) / 50.0f));
                    hoveredMap = phaseFrame > 125 ? 0 : 2;
                } else if (phaseFrame < 168) {
                    cursorPos = cMeadow;
                    selectedMap = 0;
                    hoveredMap = 0;
                    cursorPressed = phaseFrame < 160;
                } else if (phaseFrame < 214) {
                    cursorPos = lerp(cMeadow, cPlay, smoothstep((phaseFrame - 168) / 46.0f));
                } else {
                    cursorPos = cPlay;
                    cursorPressed = true;
                    playPressed = true;
                }
                if (phaseFrame >= 232) enterPhase(Phase::R1_SETUP);
                break;
            }
            case Phase::R1_SETUP:
                stepPlayer();
                stepSetupScript(Phase::R1_COMBAT, 225);
                break;
            case Phase::R1_COMBAT:
                cursorPos = lerp(cursorPos, {PANEL_X + 240.0f, 880.0f}, 0.08f);
                cursorPressed = false;
                stepPlayer();
                stepCombat();
                break;
            case Phase::UPGRADE_SHOW: {
                if (phaseFrame < 170) {
                    if (stepEquipment(0, 60, hasGoldenBoots, BOOTS_UPGRADE_COST,
                                      "GOLDEN BOOTS UNLOCKED!", "SPEED 2X + PATH JUMP!")) {
                        // One showcase jump, then stay on the other side until combat.
                        route = {{JUMP_POSTS[0], false, 8}, {JUMP_POSTS[1], true, 0}};
                        routeIdx = 0;
                        waitTimer = 0;
                    }
                } else {
                    stepEquipment(1, 230, hasGoggles, HAT_UPGRADE_COST,
                                  "GOGGLES EQUIPPED!", "CAMO VISION + RANGE");
                }
                stepPlayer();
                if (phaseFrame >= 345) enterPhase(Phase::R2_SETUP);
                break;
            }
            case Phase::R2_SETUP:
                stepPlayer();
                stepSetupScript(Phase::R2_COMBAT, 205);
                break;
            case Phase::R2_COMBAT:
                cursorPos = lerp(cursorPos, {PANEL_X + 240.0f, 880.0f}, 0.08f);
                cursorPressed = false;
                stepPlayer();
                stepCombat();
                break;
            case Phase::SUIT_UPGRADE:
                stepEquipment(2, 80, hasRoyalSuit, SUIT_UPGRADE_COST,
                              "ROYAL SUIT EQUIPPED!", "STRONGER + FASTER DARTS");
                stepPlayer();
                if (phaseFrame >= 195) enterPhase(Phase::R3_SETUP);
                break;
            case Phase::R3_SETUP:
                stepPlayer();
                stepSetupScript(Phase::R3_COMBAT, 225);
                break;
            case Phase::R3_COMBAT:
                cursorPos = lerp(cursorPos, {PANEL_X + 240.0f, 880.0f}, 0.08f);
                cursorPressed = false;
                stepPlayer();
                stepCombat();
                break;
            case Phase::R4_SETUP:
                stepPlayer();
                stepSetupScript(Phase::R4_COMBAT, 355);
                break;
            case Phase::R4_COMBAT:
                cursorPos = lerp(cursorPos, {PANEL_X + 240.0f, 880.0f}, 0.08f);
                cursorPressed = false;
                stepPlayer();
                stepCombat();
                break;
            case Phase::DEFEAT:
                // Hold cleanly on defeat screen
                break;
        }

        // Movement and shooting direction can differ. Show input from actual displacement.
        movementInput = previousPhase == Phase::MAP_SELECT || phase == Phase::DEFEAT
            ? MovementInput::Idle : movementInputFor(playerPos - previousPlayerPos);
    }
};

// ============================================================================
// 7. Rendering Helpers
// ============================================================================

void fillRect(SDL_Renderer* ren, SDL_FRect r, SDL_Color c) {
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(ren, &r);
}

void strokeRect(SDL_Renderer* ren, SDL_FRect r, SDL_Color c, float thick = 3.0f) {
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    SDL_FRect top{r.x, r.y, r.w, thick};
    SDL_FRect bot{r.x, r.y + r.h - thick, r.w, thick};
    SDL_FRect lef{r.x, r.y, thick, r.h};
    SDL_FRect rig{r.x + r.w - thick, r.y, thick, r.h};
    SDL_RenderFillRect(ren, &top);
    SDL_RenderFillRect(ren, &bot);
    SDL_RenderFillRect(ren, &lef);
    SDL_RenderFillRect(ren, &rig);
}

void drawText(SDL_Renderer* ren, float x, float y, const char* s, float scale = 2.0f,
              SDL_Color col = {255, 248, 225, 255}, bool shadow = true) {
    SDL_SetRenderScale(ren, scale, scale);
    if (shadow) {
        SDL_SetRenderDrawColor(ren, 20, 12, 6, 220);
        SDL_RenderDebugText(ren, (x + scale) / scale, (y + scale) / scale, s);
    }
    SDL_SetRenderDrawColor(ren, col.r, col.g, col.b, col.a);
    SDL_RenderDebugText(ren, x / scale, y / scale, s);
    SDL_SetRenderScale(ren, 1.0f, 1.0f);
}

void drawTextCentered(SDL_Renderer* ren, float cx, float y, const char* s, float scale = 2.0f,
                      SDL_Color col = {255, 248, 225, 255}, bool shadow = true) {
    const float w = float(std::strlen(s)) * 8.0f * scale;
    drawText(ren, cx - w * 0.5f, y, s, scale, col, shadow);
}

// Crisp bitmap digits from assets/fonts/font_digits_sheet.png: "0123456789/$" (12 cells of 48x64)
void drawDigits(SDL_Renderer* ren, const Assets& a, float x, float y, const std::string& s, float height = 42.0f) {
    const float cellW = 48.0f, cellH = 64.0f;
    const float w = height * (cellW / cellH);
    const float adv = w * 0.86f;
    for (char ch : s) {
        int idx = -1;
        if (ch >= '0' && ch <= '9') idx = ch - '0';
        else if (ch == '/') idx = 10;
        else if (ch == '$') idx = 11;
        if (idx >= 0) {
            SDL_FRect src{idx * cellW, 0, cellW, cellH};
            SDL_FRect dst{x, y, w, height};
            SDL_RenderTexture(ren, a[TEX_DIGITS], &src, &dst);
        }
        x += adv;
    }
}

void drawShadow(SDL_Renderer* ren, const Assets& a, Vec2 pos, float w, float h, Uint8 alpha = 95) {
    SDL_SetTextureColorMod(a[TEX_RANGE_RING], 0, 0, 0);
    SDL_SetTextureAlphaMod(a[TEX_RANGE_RING], alpha);
    SDL_FRect dst = centered(pos, w, h);
    SDL_RenderTexture(ren, a[TEX_RANGE_RING], nullptr, &dst);
    SDL_SetTextureColorMod(a[TEX_RANGE_RING], 255, 255, 255);
    SDL_SetTextureAlphaMod(a[TEX_RANGE_RING], 255);
}

// Cartoon vector pointer cursor (white arrow with thick dark outline + click ring)
void drawCursor(SDL_Renderer* ren, Vec2 pos, bool pressed) {
    if (pressed) {
        SDL_SetRenderDrawColor(ren, 255, 235, 110, 175);
        SDL_FRect ring{pos.x - 18, pos.y - 18, 36, 36};
        strokeRect(ren, ring, {255, 235, 110, 190}, 3.0f);
    }
    const float s = pressed ? 0.88f : 1.0f;
    const SDL_FPoint p[6] = {
        {pos.x,          pos.y},
        {pos.x + 28 * s, pos.y + 18 * s},
        {pos.x + 15 * s, pos.y + 21 * s},
        {pos.x + 21 * s, pos.y + 34 * s},
        {pos.x + 13 * s, pos.y + 37 * s},
        {pos.x + 7  * s, pos.y + 24 * s},
    };
    SDL_FColor fill{1.0f, 1.0f, 1.0f, 1.0f};
    SDL_FColor outline{0.08f, 0.05f, 0.03f, 1.0f};

    // Simple dark border triangles drawn slightly expanded
    auto tri = [&](SDL_FPoint a, SDL_FPoint b, SDL_FPoint c, SDL_FColor col) {
        SDL_Vertex v[3] = {{a, col, {0, 0}}, {b, col, {0, 0}}, {c, col, {0, 0}}};
        SDL_RenderGeometry(ren, nullptr, v, 3, nullptr, 0);
    };
    Vec2 ctr{pos.x + 13 * s, pos.y + 18 * s};
    SDL_FPoint po[6];
    for (int i = 0; i < 6; ++i) {
        Vec2 d{p[i].x - ctr.x, p[i].y - ctr.y};
        float l = std::max(1.0f, len(d));
        po[i] = {p[i].x + d.x / l * 3.5f, p[i].y + d.y / l * 3.5f};
    }
    tri(po[0], po[1], po[2], outline);
    tri(po[0], po[2], po[5], outline);
    tri(po[5], po[2], po[3], outline);
    tri(po[5], po[3], po[4], outline);
    tri(po[0], po[5], {pos.x - 2, pos.y + 32 * s}, outline);

    tri(p[0], p[1], p[2], fill);
    tri(p[0], p[2], p[5], fill);
    tri(p[5], p[2], p[3], fill);
    tri(p[5], p[3], p[4], fill);
    tri(p[0], p[5], {pos.x + 1 * s, pos.y + 30 * s}, fill);
}

// ============================================================================
// 8. Scene Drawing
// ============================================================================

void drawMapSelect(SDL_Renderer* ren, const Assets& a, const Sim& sim) {
    // Dimmed scenic meadow backdrop behind map select
    SDL_RenderTexture(ren, a[TEX_MAP_MEADOW], nullptr, nullptr);
    fillRect(ren, {0, 0, float(LOGICAL_W), float(LOGICAL_H)}, {28, 18, 10, 195});

    // Header banner
    SDL_FRect hdr{520, 62, 880, 118};
    SDL_RenderTexture(ren, a[TEX_SHOP_CARD], nullptr, &hdr);
    drawTextCentered(ren, 960, 96, "SELECT A MAP", 5.0f, {68, 38, 18, 255}, false);

    constexpr Tex MAP_TEXS[3] = {TEX_MAP_MEADOW, TEX_MAP_DESERT, TEX_MAP_SPACE};
    constexpr const char* MAP_NAMES[3] = {"MEADOW", "DESERT", "SPACE"};
    constexpr const char* MAP_TAGS[3]  = {"GRASS & PONDS", "OASIS CANYON", "ORBIT STATION"};

    for (int i = 0; i < 3; ++i) {
        SDL_FRect r = MAP_CARDS[i];
        bool hov = (sim.hoveredMap == i);
        bool sel = (sim.selectedMap == i);
        if (hov || sel) {
            r.x -= 8; r.y -= 8; r.w += 16; r.h += 16;
        }
        // Wooden frame behind map thumbnail
        SDL_FRect frame{r.x - 14, r.y - 14, r.w + 28, r.h + 88};
        fillRect(ren, frame, sel ? SDL_Color{250, 200, 55, 255} : (hov ? SDL_Color{185, 145, 95, 255} : SDL_Color{96, 62, 34, 255}));
        strokeRect(ren, frame, {38, 22, 10, 255}, 5.0f);
        SDL_RenderTexture(ren, a[MAP_TEXS[i]], nullptr, &r);
        drawTextCentered(ren, r.x + r.w * 0.5f, r.y + r.h + 14, MAP_NAMES[i], 3.2f,
                         sel ? SDL_Color{55, 30, 8, 255} : SDL_Color{255, 244, 215, 255}, !sel);
        drawTextCentered(ren, r.x + r.w * 0.5f, r.y + r.h + 46, MAP_TAGS[i], 1.8f,
                         sel ? SDL_Color{80, 48, 16, 255} : SDL_Color{215, 198, 165, 255}, false);
    }

    // Play button
    SDL_FRect pb = PLAY_BTN;
    if (sim.playPressed) { pb.y += 4; }
    SDL_RenderTexture(ren, a[TEX_BTN_PLAY], nullptr, &pb);
    if (sim.selectedMap < 0) {
        fillRect(ren, pb, {0, 0, 0, 80});
    }

    drawTextCentered(ren, 960, 922, "BLOONS TD - GAMEPLAY MOCK-UP", 2.4f, {235, 215, 175, 220});
    drawCursor(ren, sim.cursorPos, sim.cursorPressed);
}

void drawBloons(SDL_Renderer* ren, const Assets& a, const Sim& sim) {
    // Draw smaller bloons first, Zeppelin on top so it dominates visually
    for (int pass = 0; pass < 2; ++pass) {
        for (const Bloon& b : sim.bloons) {
            if (!b.alive) continue;
            bool isZep = (b.kind == BloonKind::ZEPPELIN);
            if ((pass == 0 && isZep) || (pass == 1 && !isZep)) continue;

            Vec2 pos = sim.path.sample(b.dist);
            if (isZep) {
                Vec2 tan = sim.path.tangent(b.dist);
                int col = ((sim.frame + b.animOffset) / 5) % 4;
                SDL_FRect src{col * 672.0f, 500.0f, 672.0f, 520.0f};
                SDL_FRect dst = centered(pos, 232.0f, 180.0f);
                drawShadow(ren, a, {pos.x, pos.y + 62}, 190.0f, 58.0f, 110);

                SDL_FlipMode flip = tan.x < -0.15f ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;
                double ang = std::atan2(tan.y, std::fabs(tan.x)) * 180.0 / SDL_PI_D * 0.35;
                if (flip == SDL_FLIP_HORIZONTAL) ang = -ang;

                if (b.hitFlash > 0) SDL_SetTextureColorMod(a[TEX_ZEPPELIN], 255, 180, 180);
                SDL_RenderTextureRotated(ren, a[TEX_ZEPPELIN], &src, &dst, ang, nullptr, flip);
                SDL_SetTextureColorMod(a[TEX_ZEPPELIN], 255, 255, 255);

                // Boss HP bar
                const float bw = 180.0f, bh = 18.0f;
                SDL_FRect bg{pos.x - bw * 0.5f, pos.y - 104.0f, bw, bh};
                fillRect(ren, {bg.x - 3, bg.y - 3, bw + 6, bh + 6}, {25, 18, 12, 235});
                float pct = std::clamp(float(b.hp) / float(b.maxHp), 0.0f, 1.0f);
                SDL_Color hpCol = pct > 0.5f ? SDL_Color{80, 225, 85, 255}
                                : pct > 0.25f ? SDL_Color{250, 200, 50, 255}
                                : SDL_Color{240, 60, 50, 255};
                fillRect(ren, {bg.x, bg.y, bw * pct, bh}, hpCol);
                drawTextCentered(ren, pos.x, bg.y - 22.0f, "ZEPPELIN", 2.0f, {255, 230, 130, 255});
            } else {
                const BloonSpec sp = bloonSpec(b.kind);
                drawShadow(ren, a, {pos.x, pos.y + sp.size * 0.42f}, sp.size * 0.62f, sp.size * 0.25f, 70);
                SDL_FRect dst = centered(pos, sp.size, sp.size);
                Tex t = TEX_BLOON;
                if (b.kind == BloonKind::CAMO) t = TEX_BLOON_CAMO;
                else if (b.kind == BloonKind::IRON) t = TEX_BLOON_IRON;

                if (t == TEX_BLOON) {
                    SDL_SetTextureColorMod(a[t], sp.tint.r, sp.tint.g, sp.tint.b);
                    SDL_RenderTexture(ren, a[t], nullptr, &dst);
                    SDL_SetTextureColorMod(a[t], 255, 255, 255);
                } else {
                    if (b.hitFlash > 0) SDL_SetTextureColorMod(a[t], 255, 175, 175);
                    SDL_RenderTexture(ren, a[t], nullptr, &dst);
                    SDL_SetTextureColorMod(a[t], 255, 255, 255);
                }
            }
        }
    }
}

void drawTowers(SDL_Renderer* ren, const Assets& a, const Sim& sim) {
    for (const Tower& tw : sim.towers) {
        TowerSpec sp = towerSpec(tw.kind);
        drawShadow(ren, a, {tw.pos.x, tw.pos.y + 34}, 88.0f, 36.0f, sp.water ? 55 : 85);
        int cell = tw.animTimer > 0 ? ((12 - tw.animTimer) / 3) % 4 : 0;
        SDL_FRect src{cell * 112.0f, 0.0f, 112.0f, 112.0f};
        float sz = sp.water ? 104.0f : 94.0f;
        SDL_FRect dst = centered(tw.pos, sz, sz);
        SDL_RenderTextureRotated(ren, a[sp.tex], &src, &dst, tw.angle, nullptr, SDL_FLIP_NONE);
    }
}

void drawPlayer(SDL_Renderer* ren, const Assets& a, const Sim& sim) {
    // 4x4 spritesheets (2688x1512, cell 672x378): rows = UP, DOWN, RIGHT, LEFT
    const int row = sim.playerDir;
    const int col = sim.playerMoving ? ((sim.playerWalkTick / 5) % 4) : 0;
    const SDL_FRect src{col * 672.0f, row * 378.0f, 672.0f, 378.0f};

    // Ground shadow shrinks during jump!
    float shScale = 1.0f - std::clamp(sim.jumpZ / 260.0f, 0.0f, 0.55f);
    drawShadow(ren, a, {sim.playerPos.x, sim.playerPos.y + 42.0f}, 76.0f * shScale, 28.0f * shScale,
               static_cast<Uint8>(110 * shScale));

    Vec2 drawPos{sim.playerPos.x, sim.playerPos.y - sim.jumpZ};
    SDL_FRect dst = centered(drawPos, 214.0f, 120.0f);

    // Body and equipped clothing share identical 4x4 cell alignment.
    SDL_RenderTexture(ren, a[TEX_CHAR_BODY], &src, &dst);
    SDL_RenderTexture(ren, a[sim.hasRoyalSuit ? TEX_SUIT_ROYAL : TEX_SUIT_BASIC], &src, &dst);
    SDL_RenderTexture(ren, a[sim.hasGoggles ? TEX_HAT_GOGGLES : TEX_HAT_BASIC], &src, &dst);
    SDL_RenderTexture(ren, a[sim.hasGoldenBoots ? TEX_BOOTS_GOLDEN : TEX_BOOTS_BASIC], &src, &dst);
    if (sim.playerShootAnim > 0) {
        SDL_RenderTexture(ren, a[TEX_CHAR_ARROW], &src, &dst);
    }

    // Small tag above player so instructor spots them immediately
    drawTextCentered(ren, drawPos.x, drawPos.y - 70.0f, "YOU", 1.75f,
                     sim.hasGoldenBoots ? SDL_Color{255, 225, 80, 255} : SDL_Color{150, 255, 160, 255});
}

void drawProjectiles(SDL_Renderer* ren, const Assets& a, const Sim& sim) {
    for (const Projectile& pr : sim.projs) {
        if (pr.life <= 0) continue;
        if (pr.isBomb) {
            SDL_FRect dst = centered(pr.pos, 38.0f, 38.0f);
            SDL_RenderTexture(ren, a[TEX_PROJ_BOMB], nullptr, &dst);
        } else {
            double ang = std::atan2(pr.vel.y, pr.vel.x) * 180.0 / SDL_PI_D + 90.0;
            SDL_FRect dst = centered(pr.pos, 20.0f, 56.0f);
            if (pr.fromPlayer) SDL_SetTextureColorMod(a[TEX_PROJ_DART], 255, 235, 140);
            SDL_RenderTextureRotated(ren, a[TEX_PROJ_DART], nullptr, &dst, ang, nullptr, SDL_FLIP_NONE);
            SDL_SetTextureColorMod(a[TEX_PROJ_DART], 255, 255, 255);
        }
    }
}

void drawEffects(SDL_Renderer* ren, const Assets& a, const Sim& sim) {
    for (const Fx& fx : sim.fxs) {
        float t = float(fx.age) / float(fx.maxAge);
        if (fx.kind == FxKind::POP) {
            int f = std::min(5, int(t * 6.0f));
            SDL_FRect src{f * 144.0f, 0.0f, 144.0f, 144.0f};
            SDL_FRect dst = centered(fx.pos, fx.size, fx.size);
            SDL_RenderTexture(ren, a[TEX_FX_POP], &src, &dst);
        } else if (fx.kind == FxKind::EXPLOSION) {
            int f = std::min(5, int(t * 6.0f));
            SDL_FRect src{f * 224.0f, 0.0f, 224.0f, 224.0f};
            SDL_FRect dst = centered(fx.pos, fx.size, fx.size);
            SDL_RenderTexture(ren, a[TEX_FX_EXPLOSION], &src, &dst);
        } else {
            float sz = fx.size * (fx.kind == FxKind::SPARKLE ? (0.4f + 0.8f * t) : (0.5f + 0.6f * t));
            Uint8 al = static_cast<Uint8>((1.0f - t) * fx.tint.a);
            SDL_SetTextureColorMod(a[TEX_RANGE_RING], fx.tint.r, fx.tint.g, fx.tint.b);
            SDL_SetTextureAlphaMod(a[TEX_RANGE_RING], al);
            SDL_FRect dst = centered(fx.pos, sz, sz);
            SDL_RenderTexture(ren, a[TEX_RANGE_RING], nullptr, &dst);
            SDL_SetTextureColorMod(a[TEX_RANGE_RING], 255, 255, 255);
            SDL_SetTextureAlphaMod(a[TEX_RANGE_RING], 255);
        }
    }

    for (const FloatText& ft : sim.texts) {
        float t = float(ft.age) / float(ft.maxAge);
        SDL_Color c = ft.color;
        c.a = static_cast<Uint8>((1.0f - t * t) * 255.0f);
        drawTextCentered(ren, ft.pos.x, ft.pos.y, ft.text.c_str(), ft.scale, c);
    }
}

void drawSidebar(SDL_Renderer* ren, const Assets& a, const Sim& sim) {
    SDL_FRect panel{float(PANEL_X), 0.0f, float(PANEL_W), float(LOGICAL_H)};
    SDL_RenderTexture(ren, a[TEX_PANEL], nullptr, &panel);

    // Stats card
    SDL_RenderTexture(ren, a[TEX_SHOP_CARD], nullptr, &STATS_BOX);
    SDL_FRect coin{STATS_BOX.x + 28, STATS_BOX.y + 24, 46, 46};
    SDL_RenderTexture(ren, a[TEX_ICON_COIN], nullptr, &coin);
    drawDigits(ren, a, coin.x + 56, coin.y + 2, "$" + std::to_string(sim.money), 42.0f);

    SDL_FRect heart{STATS_BOX.x + 28, STATS_BOX.y + 84, 46, 46};
    SDL_RenderTexture(ren, a[TEX_ICON_HEART], nullptr, &heart);
    drawDigits(ren, a, heart.x + 56, heart.y + 2, std::to_string(sim.lives), 42.0f);

    SDL_FRect flag{STATS_BOX.x + 28, STATS_BOX.y + 144, 46, 46};
    SDL_RenderTexture(ren, a[TEX_ICON_ROUND], nullptr, &flag);
    drawDigits(ren, a, flag.x + 56, flag.y + 2, std::to_string(std::max(1, sim.round)) + "/" + std::to_string(TOTAL_ROUNDS), 42.0f);

    // Shop header
    drawTextCentered(ren, PANEL_X + PANEL_W * 0.5f, SHOP_HEADER.y + 8, "SHOP", 3.0f, {255, 232, 165, 255});

    // 4 shop slots (switch to FAST variants in Round 3!)
    const bool fastTowers = sim.round >= 3;
    const TowerKind slots[4] = {
        fastTowers ? TowerKind::DART_FAST        : TowerKind::DART,
        fastTowers ? TowerKind::CANNON_FAST      : TowerKind::CANNON,
        fastTowers ? TowerKind::BOAT_DART_FAST   : TowerKind::BOAT_DART,
        fastTowers ? TowerKind::BOAT_CANNON_FAST : TowerKind::BOAT_CANNON,
    };

    for (int i = 0; i < 4; ++i) {
        SDL_FRect r = CARD_RECTS[i];
        TowerSpec sp = towerSpec(slots[i]);
        SDL_RenderTexture(ren, a[TEX_SHOP_CARD], nullptr, &r);
        SDL_FRect src{0, 0, 112, 112};
        SDL_FRect icon = centered({r.x + r.w * 0.5f, r.y + 68}, 86, 86);
        SDL_RenderTexture(ren, a[sp.tex], &src, &icon);
        drawTextCentered(ren, r.x + r.w * 0.5f, r.y + 16, sp.water ? "WATER" : (sp.fast ? "FAST" : "LAND"), 1.5f,
                         sp.water ? SDL_Color{25, 110, 165, 255} : (sp.fast ? SDL_Color{185, 80, 15, 255} : SDL_Color{75, 115, 45, 255}), false);
        drawTextCentered(ren, r.x + r.w * 0.5f, r.y + 114, sp.name, 1.5f, {65, 38, 18, 255}, false);
        drawTextCentered(ren, r.x + r.w * 0.5f, r.y + 134, ("$" + std::to_string(sp.cost)).c_str(), 1.8f, {115, 65, 18, 255}, false);
    }

    // Equipment cards preview the item being purchased and show its effect.
    const Tex gearIcons[] = {TEX_BOOTS_GOLDEN, TEX_HAT_GOGGLES, TEX_SUIT_ROYAL};
    const char* gearNames[] = {"BOOTS", "HAT", "SUIT"};
    const char* gearEffects[] = {"2X + JUMP", "CAMO VISION", "DAMAGE +"};
    const int gearCosts[] = {BOOTS_UPGRADE_COST, HAT_UPGRADE_COST, SUIT_UPGRADE_COST};
    const bool gearOwned[] = {sim.hasGoldenBoots, sim.hasGoggles, sim.hasRoyalSuit};
    const SDL_FRect gearSources[] = {
        {200, 378 + 235, 280, 143},
        {195, 378 + 25, 280, 245},
        {185, 378 + 195, 300, 180},
    };
    const int activeGear = sim.phase == Phase::UPGRADE_SHOW ? (sim.phaseFrame < 170 ? 0 : 1)
        : (sim.phase == Phase::SUIT_UPGRADE ? 2 : -1);
    for (int i = 0; i < 3; ++i) {
        const SDL_FRect card = GEAR_CARDS[i];
        const float cx = card.x + card.w * 0.5f;
        SDL_RenderTexture(ren, a[TEX_SHOP_CARD], nullptr, &card);
        drawTextCentered(ren, cx, card.y + 14, gearNames[i], 1.8f, {70, 38, 16, 255}, false);
        const SDL_FRect src = gearSources[i];
        const float iconScale = std::min(108.0f / src.w, 87.0f / src.h);
        const SDL_FRect icon = centered({cx, card.y + 72}, src.w * iconScale, src.h * iconScale);
        SDL_RenderTexture(ren, a[gearIcons[i]], &src, &icon);
        drawTextCentered(ren, cx, card.y + 121, gearEffects[i], 1.25f, {115, 65, 18, 255}, false);
        std::string status = gearOwned[i] ? "EQUIPPED" : "$" + std::to_string(gearCosts[i]);
        drawTextCentered(ren, cx, card.y + 144, status.c_str(), 1.5f,
                         gearOwned[i] ? SDL_Color{35, 125, 40, 255} : SDL_Color{95, 55, 18, 255}, false);
        if (activeGear == i) strokeRect(ren, card, {255, 215, 60, 255}, 5.0f);
    }

    // Start button
    SDL_FRect bsrcStart{sim.startPressed ? 180.0f : 0.0f, 0.0f, 180.0f, 76.0f};
    SDL_RenderTexture(ren, a[TEX_START_SHEET], &bsrcStart, &START_BTN);
}

void drawGhostAndCursor(SDL_Renderer* ren, const Assets& a, const Sim& sim) {
    if (sim.dragActive != 0) {
        TowerSpec sp = towerSpec(sim.dragKind);
        bool valid = sim.dragActive > 0;
        SDL_SetTextureColorMod(a[TEX_RANGE_RING], valid ? (sp.water ? 90 : 120) : 255,
                               valid ? 245 : 70,
                               valid ? (sp.water ? 255 : 130) : 70);
        SDL_SetTextureAlphaMod(a[TEX_RANGE_RING], 115);
        SDL_FRect rng = centered(sim.dragPos, sp.range * 2.0f, sp.range * 2.0f);
        SDL_RenderTexture(ren, a[TEX_RANGE_RING], nullptr, &rng);
        SDL_SetTextureColorMod(a[TEX_RANGE_RING], 255, 255, 255);
        SDL_SetTextureAlphaMod(a[TEX_RANGE_RING], 255);

        SDL_FRect src{0, 0, 112, 112};
        SDL_FRect dst = centered(sim.dragPos, sp.water ? 104.0f : 94.0f, sp.water ? 104.0f : 94.0f);
        SDL_SetTextureAlphaMod(a[sp.tex], 180);
        SDL_RenderTexture(ren, a[sp.tex], &src, &dst);
        SDL_SetTextureAlphaMod(a[sp.tex], 255);

        if (!valid) {
            drawTextCentered(ren, sim.dragPos.x, sim.dragPos.y - 68.0f, "WATER ONLY!", 2.2f, {255, 95, 85, 255});
        }
    }
    drawCursor(ren, sim.cursorPos, sim.cursorPressed);
}

void drawBanners(SDL_Renderer* ren, const Assets& a, const Sim& sim) {
    if (sim.phase == Phase::DEFEAT) {
        SDL_FRect full{0, 0, float(LOGICAL_W), float(LOGICAL_H)};
        fillRect(ren, full, {50, 8, 8, 135});
        SDL_FRect ban = centered({MAP_W * 0.5f, LOGICAL_H * 0.44f}, 820, 274);
        SDL_RenderTexture(ren, a[TEX_BANNER_DEFEAT], nullptr, &ban);
        drawTextCentered(ren, MAP_W * 0.5f, ban.y + ban.h + 26.0f,
                         ("ROUND " + std::to_string(sim.round) + "/" + std::to_string(TOTAL_ROUNDS)
                          + "   POPS: " + std::to_string(sim.totalPops) + "   LIVES: 0").c_str(),
                         2.8f, {255, 215, 195, 255});
        drawTextCentered(ren, MAP_W * 0.5f, ban.y + ban.h + 72.0f,
                         "PRESS R TO REPLAY  |  ESC TO QUIT", 2.0f, {235, 210, 190, 220});
        return;
    }

    if (sim.bannerTimer > 0 && !sim.bannerLine1.empty()) {
        float al = sim.bannerTimer < 20 ? float(sim.bannerTimer) / 20.0f : 1.0f;
        SDL_FRect box = centered({MAP_W * 0.5f, 165.0f}, 640, 130);
        fillRect(ren, {box.x - 4, box.y - 4, box.w + 8, box.h + 8}, {32, 20, 10, Uint8(225 * al)});
        fillRect(ren, box, {72, 48, 28, Uint8(230 * al)});
        strokeRect(ren, box, {245, 200, 80, Uint8(255 * al)}, 4.0f);
        SDL_Color c1 = sim.bannerColor; c1.a = Uint8(255 * al);
        SDL_Color c2{255, 245, 220, Uint8(255 * al)};
        drawTextCentered(ren, box.x + box.w * 0.5f, box.y + 26, sim.bannerLine1.c_str(), 3.0f, c1);
        drawTextCentered(ren, box.x + box.w * 0.5f, box.y + 74, sim.bannerLine2.c_str(), 2.3f, c2);
    }
}

void drawSpaceBar(SDL_Renderer* ren, SDL_Texture* texture, bool pressed) {
    const SDL_FRect src = pressed ? SDL_FRect{1469, 549, 996, 418}
                                  : SDL_FRect{229, 562, 984, 392};
    const SDL_FRect dst{232.0f, 995.0f, 156.0f, 62.0f};
    const float radius = pressed ? 12.0f : 11.0f;

    // The JPEG has an opaque white background. Clip its corners to the key's silhouette.
    constexpr int cornerSteps = 6;
    constexpr int perimeter = 4 * (cornerSteps + 1);
    constexpr SDL_FColor white{1, 1, 1, 1};
    std::array<SDL_Vertex, perimeter + 1> vertices{};
    std::array<int, perimeter * 3> indices{};
    auto vertexAt = [&](float x, float y) {
        const float u = (src.x + (x - dst.x) / dst.w * src.w) / 2688.0f;
        const float v = (src.y + (y - dst.y) / dst.h * src.h) / 1512.0f;
        return SDL_Vertex{{x, y}, white, {u, v}};
    };
    vertices[0] = vertexAt(dst.x + dst.w * 0.5f, dst.y + dst.h * 0.5f);
    const std::array<Vec2, 4> corners{{
        {dst.x + dst.w - radius, dst.y + radius},
        {dst.x + dst.w - radius, dst.y + dst.h - radius},
        {dst.x + radius, dst.y + dst.h - radius},
        {dst.x + radius, dst.y + radius},
    }};
    int index = 1;
    for (int corner = 0; corner < 4; ++corner) {
        for (int step = 0; step <= cornerSteps; ++step) {
            const float angle = (corner - 1 + float(step) / cornerSteps) * PI_F * 0.5f;
            vertices[index++] = vertexAt(corners[corner].x + std::cos(angle) * radius,
                                         corners[corner].y + std::sin(angle) * radius);
        }
    }
    for (int i = 0; i < perimeter; ++i) {
        indices[3 * i] = 0;
        indices[3 * i + 1] = i + 1;
        indices[3 * i + 2] = (i + 1) % perimeter + 1;
    }
    SDL_RenderGeometry(ren, texture, vertices.data(), static_cast<int>(vertices.size()),
                       indices.data(), static_cast<int>(indices.size()));
    drawTextCentered(ren, dst.x + dst.w * 0.5f, dst.y - 20.0f, "SPACE / JUMP", 1.25f);
}

void drawKeyboardOverlay(SDL_Renderer* ren, const Assets& a, const Sim& sim) {
    // Each group contains all four keys, with one highlighted in the active frames.
    const float frameX = 22.0f + 532.0f * static_cast<int>(sim.movementInput);
    const SDL_FRect src{frameX, 575.0f, 520.0f, 360.0f};
    const SDL_FRect dst{22.0f, 928.0f, 202.2f, 140.0f};
    SDL_RenderTexture(ren, a[TEX_KEYBOARD_ARROWS], &src, &dst);
    drawSpaceBar(ren, a[TEX_SPACE_BAR], sim.playerJumping);
}

void draw(SDL_Renderer* ren, const Assets& a, const Sim& sim) {
    SDL_SetRenderDrawColor(ren, 18, 12, 8, 255);
    SDL_RenderClear(ren);

    if (sim.phase == Phase::MAP_SELECT) {
        drawMapSelect(ren, a, sim);
        SDL_RenderPresent(ren);
        return;
    }

    // Subtle camera shake on explosions / leaks
    float sx = 0.0f, sy = 0.0f;
    if (sim.shakeFrames > 0) {
        sx = std::sin(sim.frame * 1.9f) * float(sim.shakeFrames) * 0.45f;
        sy = std::cos(sim.frame * 2.3f) * float(sim.shakeFrames) * 0.45f;
    }
    SDL_FRect mapDst{sx, sy, float(MAP_W), float(MAP_H)};
    SDL_RenderTexture(ren, a[TEX_MAP_MEADOW], nullptr, &mapDst);

    drawBloons(ren, a, sim);
    drawTowers(ren, a, sim);
    drawPlayer(ren, a, sim);
    drawProjectiles(ren, a, sim);
    drawEffects(ren, a, sim);

    // Red leak vignette flash
    if (sim.damageFlash > 0) {
        Uint8 al = static_cast<Uint8>(sim.damageFlash * 5);
        fillRect(ren, {0, 0, float(MAP_W), float(MAP_H)}, {220, 20, 20, al});
    }

    drawSidebar(ren, a, sim);
    if (sim.phase != Phase::DEFEAT) drawKeyboardOverlay(ren, a, sim);
    drawBanners(ren, a, sim);
    drawGhostAndCursor(ren, a, sim);

    SDL_RenderPresent(ren);
}

// ============================================================================
// 9. Main Loop & Optional Offscreen Frame Dump
// ============================================================================

int runDump(SDL_Renderer* ren, SDL_Surface* backbuf, const Assets& a, const std::string& outDir, const std::vector<int>& frames) {
    std::filesystem::create_directories(outDir);
    std::vector<int> sorted = frames;
    std::sort(sorted.begin(), sorted.end());
    Sim sim;
    size_t next = 0;
    const int last = sorted.back();
    for (int f = 0; f <= last; ++f) {
        if (f > 0) sim.step();
        while (next < sorted.size() && sorted[next] == f) {
            draw(ren, a, sim);
            char fn[64];
            std::snprintf(fn, sizeof fn, "frame_%04d.png", f);
            std::string full = (std::filesystem::path(outDir) / fn).string();
            if (!IMG_SavePNG(backbuf, full.c_str())) {
                std::cerr << "Failed to save " << full << ": " << SDL_GetError() << std::endl;
                return 1;
            }
            std::cout << "saved " << fn << " phase=" << int(sim.phase)
                      << " money=" << sim.money << " lives=" << sim.lives
                      << " bloons=" << sim.bloons.size() << " pops=" << sim.totalPops
                      << " zepPop=" << sim.zeppelinPopped << std::endl;
            ++next;
        }
    }
    return 0;
}

void runLive(SDL_Renderer* ren, const Assets& a) {
    Sim sim;
    for (int i = 0; i < START_FRAME; ++i) sim.step();

    bool quit = false;
    Uint64 before = SDL_GetTicks();
    while (!quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) quit = true;
            else if (e.type == SDL_EVENT_KEY_DOWN) {
                if (e.key.key == SDLK_ESCAPE) quit = true;
                else if (e.key.key == SDLK_R) sim.reset();
            }
        }
        sim.step();
        draw(ren, a, sim);

        const Uint64 elapsed = SDL_GetTicks() - before;
        if (elapsed < FRAME_MS) SDL_Delay(static_cast<Uint32>(FRAME_MS - elapsed));
        before = SDL_GetTicks();
    }
}

} // namespace

int main(int argc, char** argv) {
    const bool dumpMode = argc > 1 && std::strcmp(argv[1], "--dump") == 0;
    std::vector<int> frames;
    if (dumpMode) {
        if (argc < 4) {
            std::cerr << "Usage: bloons_sdl_poc --dump <out_dir> <frame1> [frame2 ...]\n";
            return 1;
        }
        for (int i = 3; i < argc; ++i) {
            int frame = 0;
            const char* end = argv[i] + std::strlen(argv[i]);
            auto [ptr, ec] = std::from_chars(argv[i], end, frame);
            if (ec != std::errc{} || ptr != end || frame < 0) {
                std::cerr << "Invalid frame: " << argv[i] << '\n';
                return 1;
            }
            frames.push_back(frame);
        }
    }
    Sdl sdl;
    if (!initSdl(sdl, dumpMode)) return 1;

    Assets assets;
    if (!loadAssets(sdl.ren, assets)) return 1;

    if (dumpMode) {
        return runDump(sdl.ren, sdl.backbuf, assets, argv[2], frames);
    }

    runLive(sdl.ren, assets);
    return 0;
}
