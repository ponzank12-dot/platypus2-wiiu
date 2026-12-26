#include <SDL.h>
#include <SDL_image.h>
#include <SDL_mixer.h>

#ifdef __WIIU__
#include <whb/proc.h>
#include <vpad/input.h>
#include <padscore/kpad.h>
#endif

#include "level_loader.hpp"
#include "font5x7.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

static constexpr int SCREEN_W = 1280;
static constexpr int SCREEN_H = 720;

static std::string g_base_dir = "./";
static int g_loaded_assets = 0;

static bool file_exists(const std::string& p) {
    FILE* f = std::fopen(p.c_str(), "rb");
    if (f) {
        std::fclose(f);
        return true;
    }
    return false;
}

static std::string detect_base_dir() {
    const char* candidates[] = {
#ifdef __WIIU__
        "fs:/vol/external01/wiiu/apps/Platypus2/",
        "fs:/vol/external01/wiiu/apps/Platypus.2/",
        "fs:/vol/external01/wiiu/apps/platypus2/",
        "fs:/vol/external01/wiiu/apps/platypus.2/",
        "sd:/wiiu/apps/Platypus2/",
        "sd:/wiiu/apps/Platypus.2/",
        "fs:/vol/content/",
#endif
        "./"
    };
    for (const char* dir : candidates) {
        if (file_exists(std::string(dir) + "data/gfx/player1.bmp")) {
            return std::string(dir);
        }
    }
    return std::string(candidates[0]);
}

static std::string asset_path(const std::string& rel) {
    return g_base_dir + rel;
}

// Color-keys any RGB (non-alpha) BMP/PNG using the exact top-left pixel (0,0).
// Handles Platypus 2's (248,248,248) off-white, (0,0,0) black, and (255,0,255) magenta.
static SDL_Texture* load_sprite(SDL_Renderer* r, const std::string& rel, bool key_top_left = true) {
    std::string full = asset_path(rel);
    SDL_Surface* raw = IMG_Load(full.c_str());
    if (!raw) return nullptr;

    SDL_Surface* surf = raw;
    if (key_top_left && !SDL_ISPIXELFORMAT_ALPHA(raw->format->format)) {
        surf = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA8888, 0);
        SDL_FreeSurface(raw);
        if (!surf) return nullptr;

        Uint32* px = static_cast<Uint32*>(surf->pixels);
        Uint32 key = px[0];
        Uint8 kr = 0, kg = 0, kb = 0;
        SDL_GetRGB(key, surf->format, &kr, &kg, &kb);

        int total = surf->w * surf->h;
        for (int i = 0; i < total; ++i) {
            Uint8 rr = 0, gg = 0, bb = 0, aa = 0;
            SDL_GetRGBA(px[i], surf->format, &rr, &gg, &bb, &aa);
            int diff = std::abs(rr - kr) + std::abs(gg - kg) + std::abs(bb - kb);
            if (diff <= 18) {
                px[i] = SDL_MapRGBA(surf->format, rr, gg, bb, 0);
            }
        }
    }

    SDL_Texture* tex = SDL_CreateTextureFromSurface(r, surf);
    if (tex) {
        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
        g_loaded_assets++;
    }
    SDL_FreeSurface(surf);
    return tex;
}

static Mix_Chunk* load_sfx(const std::string& rel) {
    return Mix_LoadWAV(asset_path(rel).c_str());
}

static Mix_Music* load_bgm(const std::string& rel) {
    return Mix_LoadMUS(asset_path(rel).c_str());
}

static void draw_sky_and_sea(SDL_Renderer* r) {
    // Vertical claymation sky gradient (top purple-blue -> bright cyan-blue)
    const int sky_h = SCREEN_H - 190;
    for (int y = 0; y < sky_h; y += 8) {
        float t = static_cast<float>(y) / static_cast<float>(sky_h);
        Uint8 cr = static_cast<Uint8>(92  * (1.0f - t) + 125 * t);
        Uint8 cg = static_cast<Uint8>(68  * (1.0f - t) + 215 * t);
        Uint8 cb = static_cast<Uint8>(240 * (1.0f - t) + 252 * t);
        SDL_SetRenderDrawColor(r, cr, cg, cb, 255);
        SDL_Rect band{0, y, SCREEN_W, 8};
        SDL_RenderFillRect(r, &band);
    }
    // Ocean water gradient at bottom
    for (int y = sky_h; y < SCREEN_H; y += 8) {
        float t = static_cast<float>(y - sky_h) / 190.0f;
        Uint8 cr = static_cast<Uint8>(40 * (1.0f - t) + 16 * t);
        Uint8 cg = static_cast<Uint8>(98 * (1.0f - t) + 46 * t);
        Uint8 cb = static_cast<Uint8>(185 * (1.0f - t) + 120 * t);
        SDL_SetRenderDrawColor(r, cr, cg, cb, 255);
        SDL_Rect band{0, y, SCREEN_W, 8};
        SDL_RenderFillRect(r, &band);
    }
}

static void draw_scrolling_layer(SDL_Renderer* r, SDL_Texture* tex, float scroll, int y, int h) {
    if (!tex) return;
    int tw = 0, th = 0;
    SDL_QueryTexture(tex, nullptr, nullptr, &tw, &th);
    if (tw <= 0 || th <= 0) return;

    int draw_w = static_cast<int>(static_cast<float>(tw) * (static_cast<float>(h) / static_cast<float>(th)));
    if (draw_w < 160) draw_w = 553;

    int offset = static_cast<int>(scroll) % draw_w;
    for (int x = -offset; x < SCREEN_W + draw_w; x += draw_w) {
        SDL_Rect dst{x, y, draw_w, h};
        SDL_RenderCopy(r, tex, nullptr, &dst);
    }
}

struct Bullet {
    float x, y, vx, vy;
    bool from_enemy;
    bool active;
};

struct Enemy {
    float x, y, vx, vy;
    int hp;
    int kind; // 0 = saucer (5x1 60x35), 1 = bomber (2x1 65x35), 2 = gunship (3x2 106x103)
    float phase;
    float fire_timer;
    bool active;
};

struct PowerUp {
    float x, y, vx;
    int kind;
    bool active;
};

struct Explosion {
    float x, y, timer;
    bool active;
};

enum class GameState {
    TITLE,
    PLAYING,
    GAME_OVER
};

struct InputState {
    float move_x = 0.0f;
    float move_y = 0.0f;
    bool fire = false;
    bool start_pressed = false;
    bool exit_pressed = false;
};

static InputState poll_input(bool& prev_start) {
    InputState in;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) in.exit_pressed = true;
    }

    bool start_down = false;

#ifdef __WIIU__
    VPADStatus vpad{};
    VPADReadError err{};
    if (VPADRead(VPAD_CHAN_0, &vpad, 1, &err) > 0 && err == VPAD_READ_SUCCESS) {
        float lx = vpad.leftStick.x;
        float ly = -vpad.leftStick.y;
        if (std::fabs(lx) > 0.18f) in.move_x = lx;
        if (std::fabs(ly) > 0.18f) in.move_y = ly;

        if (vpad.hold & VPAD_BUTTON_LEFT)  in.move_x = -1.0f;
        if (vpad.hold & VPAD_BUTTON_RIGHT) in.move_x =  1.0f;
        if (vpad.hold & VPAD_BUTTON_UP)    in.move_y = -1.0f;
        if (vpad.hold & VPAD_BUTTON_DOWN)  in.move_y =  1.0f;

        if (vpad.hold & (VPAD_BUTTON_A | VPAD_BUTTON_B | VPAD_BUTTON_Y | VPAD_BUTTON_ZR)) in.fire = true;
        if (vpad.hold & (VPAD_BUTTON_PLUS | VPAD_BUTTON_A)) start_down = true;
        if (vpad.hold & VPAD_BUTTON_MINUS) in.exit_pressed = true;
    }

    KPADStatus kpad{};
    KPADError kerr{};
    if (KPADReadEx(WPAD_CHAN_0, &kpad, 1, &kerr) > 0 && kerr == KPAD_ERROR_OK &&
        kpad.extensionType == WPAD_EXT_PRO_CONTROLLER) {
        float lx = kpad.pro.leftStick.x;
        float ly = -kpad.pro.leftStick.y;
        if (std::fabs(lx) > 0.18f) in.move_x = lx;
        if (std::fabs(ly) > 0.18f) in.move_y = ly;

        if (kpad.pro.hold & WPAD_PRO_BUTTON_LEFT)  in.move_x = -1.0f;
        if (kpad.pro.hold & WPAD_PRO_BUTTON_RIGHT) in.move_x =  1.0f;
        if (kpad.pro.hold & WPAD_PRO_BUTTON_UP)    in.move_y = -1.0f;
        if (kpad.pro.hold & WPAD_PRO_BUTTON_DOWN)  in.move_y =  1.0f;

        if (kpad.pro.hold & (WPAD_PRO_BUTTON_A | WPAD_PRO_BUTTON_B | WPAD_PRO_BUTTON_Y | WPAD_PRO_TRIGGER_ZR)) in.fire = true;
        if (kpad.pro.hold & (WPAD_PRO_BUTTON_PLUS | WPAD_PRO_BUTTON_A)) start_down = true;
        if (kpad.pro.hold & WPAD_PRO_BUTTON_MINUS) in.exit_pressed = true;
    }
#else
    const Uint8* ks = SDL_GetKeyboardState(nullptr);
    if (ks[SDL_SCANCODE_LEFT]  || ks[SDL_SCANCODE_A]) in.move_x -= 1.0f;
    if (ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D]) in.move_x += 1.0f;
    if (ks[SDL_SCANCODE_UP]    || ks[SDL_SCANCODE_W]) in.move_y -= 1.0f;
    if (ks[SDL_SCANCODE_DOWN]  || ks[SDL_SCANCODE_S]) in.move_y += 1.0f;
    if (ks[SDL_SCANCODE_SPACE] || ks[SDL_SCANCODE_Z]) in.fire = true;
    if (ks[SDL_SCANCODE_RETURN]) start_down = true;
    if (ks[SDL_SCANCODE_ESCAPE]) in.exit_pressed = true;
#endif

    in.start_pressed = start_down && !prev_start;
    prev_start = start_down;
    return in;
}

static bool rects_overlap(float ax, float ay, float aw, float ah,
                          float bx, float by, float bw, float bh) {
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

#ifdef __WIIU__
    WHBProcInit();
    KPADInit();
    WPADEnableURCC(1);
#endif

    g_base_dir = detect_base_dir();

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) < 0) return 1;
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048);

    SDL_Window* win = SDL_CreateWindow("Platypus 2 Wii U",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        SCREEN_W, SCREEN_H, SDL_WINDOW_SHOWN);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    // Real parallax layers (color-keyed off-white 248,248,248 -> transparent)
    SDL_Texture* tex_layer_far  = load_sprite(ren, "data/layers/dune1-3.bmp", true);
    SDL_Texture* tex_layer_mid  = load_sprite(ren, "data/layers/dune1-1.bmp", true);
    SDL_Texture* tex_layer_near = load_sprite(ren, "data/layers/dune1-2.bmp", true);

    // Real Platypus 2 title logo (512x256, magenta color-key)
    SDL_Texture* tex_logo  = load_sprite(ren, "data/interface/title_masked.png", true);
    SDL_Texture* tex_heart = load_sprite(ren, "data/interface/heart.png", false);
    SDL_Texture* tex_crate = load_sprite(ren, "data/gfx/crate.bmp", true);

    // Player & enemies (sprite sheets cropped in render loop)
    SDL_Texture* tex_player[3] = {
        load_sprite(ren, "data/gfx/player1.bmp", true),
        load_sprite(ren, "data/gfx/player2.bmp", true),
        load_sprite(ren, "data/gfx/player3.bmp", true)
    };
    SDL_Texture* tex_bullet       = load_sprite(ren, "data/gfx/bulletfront.bmp", true);
    SDL_Texture* tex_enemy_bullet = load_sprite(ren, "data/enemies/bullet.bmp", true);
    SDL_Texture* tex_enemy[3] = {
        load_sprite(ren, "data/enemies/saucer.bmp", true),
        load_sprite(ren, "data/enemies/bomber1.bmp", true),
        load_sprite(ren, "data/enemies/gunship.bmp", true)
    };

    Mix_Music* bgm_title = load_bgm("music/title.ogg");
    Mix_Music* bgm_levels[5] = {
        load_bgm("music/level1.ogg"),
        load_bgm("music/level2.ogg"),
        load_bgm("music/level3.ogg"),
        load_bgm("music/level4.ogg"),
        load_bgm("music/level5.ogg")
    };
    Mix_Chunk* sfx_bullet       = load_sfx("data/sound/bullet.ogg");
    Mix_Chunk* sfx_enemy_bullet = load_sfx("data/sound/enemybullet.ogg");
    Mix_Chunk* sfx_powerup      = load_sfx("data/sound/powerup.ogg");
    Mix_Chunk* sfx_3way         = load_sfx("data/sound/3way.ogg");
    Mix_Chunk* sfx_rapid        = load_sfx("data/sound/rapid.ogg");
    Mix_Chunk* sfx_expl[3] = {
        load_sfx("data/sound/explosion1.ogg"),
        load_sfx("data/sound/explosion2.ogg"),
        load_sfx("data/sound/explosion3.ogg")
    };

    std::vector<LevelEvent> levels[5];
    for (int i = 0; i < 5; ++i) {
        levels[i] = load_level_dat(asset_path("data/levels/level" + std::to_string(i + 1) + ".dat"));
    }

    if (bgm_title) Mix_PlayMusic(bgm_title, -1);

    GameState state = GameState::TITLE;
    int current_level = 0;
    std::size_t script_idx = 0;
    float script_wait_frames = 0.0f;

    float px = 140.0f, py = SCREEN_H * 0.5f - 36.0f;
    int lives = 3;
    int score = 0;
    int weapon_mode = 0;
    float weapon_timer = 0.0f;
    float fire_cooldown = 0.0f;
    float bg_scroll = 0.0f;
    float invuln_timer = 0.0f;
    float anim_timer = 0.0f;
    float fallback_spawn_timer = 1.2f;
    bool prev_start = false;
    int player_tilt = 2; // 0..4 (2 = level flight)

    std::vector<Bullet> bullets;
    std::vector<Enemy> enemies;
    std::vector<PowerUp> powerups;
    std::vector<Explosion> explosions;

    auto start_level = [&](int lvl_idx) {
        current_level = lvl_idx % 5;
        script_idx = 0;
        script_wait_frames = 30.0f;
        if (bgm_levels[current_level]) Mix_PlayMusic(bgm_levels[current_level], -1);
    };

    auto reset_game = [&]() {
        px = 140.0f;
        py = SCREEN_H * 0.5f - 36.0f;
        lives = 3;
        score = 0;
        weapon_mode = 0;
        weapon_timer = 0.0f;
        fire_cooldown = 0.0f;
        invuln_timer = 1.5f;
        fallback_spawn_timer = 1.2f;
        bullets.clear();
        enemies.clear();
        powerups.clear();
        explosions.clear();
        start_level(0);
        state = GameState::PLAYING;
    };

    Uint32 last_ticks = SDL_GetTicks();
    bool running = true;

#ifdef __WIIU__
    while (WHBProcIsRunning() && running) {
#else
    while (running) {
#endif
        Uint32 now = SDL_GetTicks();
        float dt = (now - last_ticks) / 1000.0f;
        if (dt > 0.05f) dt = 0.05f;
        last_ticks = now;

        InputState in = poll_input(prev_start);
        if (in.exit_pressed) {
            running = false;
            break;
        }

        bg_scroll += (110.0f + current_level * 18.0f) * dt;
        anim_timer += dt * 10.0f;

        if (state == GameState::TITLE || state == GameState::GAME_OVER) {
            if (in.start_pressed) reset_game();
        } else if (state == GameState::PLAYING) {
            const float speed = 440.0f;
            px += in.move_x * speed * dt;
            py += in.move_y * speed * dt;
            if (px < 16.0f) px = 16.0f;
            if (px > SCREEN_W - 120.0f) px = SCREEN_W - 120.0f;
            if (py < 16.0f) py = 16.0f;
            if (py > SCREEN_H - 90.0f) py = SCREEN_H - 90.0f;

            // Tilt ship frame based on vertical movement
            if (in.move_y < -0.25f) player_tilt = 0;
            else if (in.move_y > 0.25f) player_tilt = 4;
            else player_tilt = 2;

            if (invuln_timer > 0.0f) invuln_timer -= dt;
            if (fire_cooldown > 0.0f) fire_cooldown -= dt;
            if (weapon_timer >
