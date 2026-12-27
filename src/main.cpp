#include <SDL.h>
#include <SDL_image.h>
#include <SDL_mixer.h>
#include <SDL_ttf.h>

#ifdef __WIIU__
#include <whb/proc.h>
#include <vpad/input.h>
#include <padscore/kpad.h>
#endif

#include "level_loader.hpp"
#include "font5x7.hpp"
#include "lang_th.hpp"
#include "clay_font.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

static constexpr int SCREEN_W = 1280;
static constexpr int SCREEN_H = 720;

static std::string g_base_dir = "./";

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
    if (tex) SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_FreeSurface(surf);
    return tex;
}

static Mix_Chunk* load_sfx(const std::string& rel) {
    return Mix_LoadWAV(asset_path(rel).c_str());
}

static Mix_Music* load_bgm(const std::string& rel) {
    return Mix_LoadMUS(asset_path(rel).c_str());
}

static void draw_sky_and_sea(SDL_Renderer* r, int level_idx, bool menu_night = false, int water_mode_override = -1) {
    const int sky_h = SCREEN_H - 190;
    // Matched directly to the full 82-min Platypus 2 PC walkthrough video (Areas 1-5)
    // A1: Arctic blue-purple | A2: Desert sky | A3: Red volcano/Saturn | A4: City blue | A5: Alien purple cavern
    const Uint8 top_r[5] = { 78,  62, 168,  48, 108};
    const Uint8 top_g[5] = { 64,  96,  62,  82,  26};
    const Uint8 top_b[5] = {232, 218,  44, 210, 158};
    const Uint8 bot_r[5] = { 82, 142, 242, 108, 188};
    const Uint8 bot_g[5] = {198, 196, 138, 192,  62};
    const Uint8 bot_b[5] = {248, 242,  76, 240, 218};

    Uint8 tr = menu_night ? 46  : top_r[level_idx % 5];
    Uint8 tg = menu_night ? 24  : top_g[level_idx % 5];
    Uint8 tb = menu_night ? 185 : top_b[level_idx % 5];
    Uint8 br = menu_night ? 92  : bot_r[level_idx % 5];
    Uint8 bg = menu_night ? 120 : bot_g[level_idx % 5];
    Uint8 bb = menu_night ? 245 : bot_b[level_idx % 5];

    for (int y = 0; y < sky_h; y += 8) {
        float t = static_cast<float>(y) / static_cast<float>(sky_h);
        Uint8 cr = static_cast<Uint8>(tr * (1.0f - t) + br * t);
        Uint8 cg = static_cast<Uint8>(tg * (1.0f - t) + bg * t);
        Uint8 cb = static_cast<Uint8>(tb * (1.0f - t) + bb * t);
        SDL_SetRenderDrawColor(r, cr, cg, cb, 255);
        SDL_Rect band{0, y, SCREEN_W, 8};
        SDL_RenderFillRect(r, &band);
    }
    const Uint8 sea_tr[5] = { 34, 118, 178,  38,  84};
    const Uint8 sea_tg[5] = { 86,  86,  24,  78,  18};
    const Uint8 sea_tb[5] = {182,  46,  22, 148, 118};
    const Uint8 sea_br[5] = { 12,  72, 112,  22,  46};
    const Uint8 sea_bg[5] = { 38,  48,   8,  46,   8};
    const Uint8 sea_bb[5] = {118,  22,  10,  92,  72};
    int si = menu_night ? 0 : (level_idx % 5);
    if (!menu_night && water_mode_override == 1) si = 2; // lava (opcode 9)
    else if (!menu_night && water_mode_override == 2) si = 1; // wateryellow/amber (opcode 10)
    else if (!menu_night && water_mode_override == 0 && (level_idx % 5) != 4) si = 0; // water (opcode 8)
    for (int y = sky_h; y < SCREEN_H; y += 8) {
        float t = static_cast<float>(y - sky_h) / 190.0f;
        Uint8 cr = static_cast<Uint8>(sea_tr[si] * (1.0f - t) + sea_br[si] * t);
        Uint8 cg = static_cast<Uint8>(sea_tg[si] * (1.0f - t) + sea_bg[si] * t);
        Uint8 cb = static_cast<Uint8>(sea_tb[si] * (1.0f - t) + sea_bb[si] * t);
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

struct SnowFlake {
    float x, y, vy, drift;
    int sz;
};

struct Bullet {
    float x, y, vx, vy;
    int dmg;
    bool from_enemy;
    bool active;
    int owner = 0; // 0 = P1, 1 = P2
    bool piercing = false;
};

struct HitSpark {
    float x, y, life;
};

struct ExplosionAnim {
    float x, y, size;
    float timer, dur;
};

struct Enemy {
    float x, y, vx, vy;
    int hp;
    int max_hp = 1;
    int kind;
    float phase;
    float fire_cooldown;
    float hit_flash = 0.0f;
    bool active;
};

struct Boss {
    bool active = false;
    float x = 0.0f, y = 0.0f;
    float phase = 0.0f;
    float fire_cooldown = 1.0f;
    int hp = 40;
    int max_hp = 40;
    float hit_flash = 0.0f;
};

struct PowerUp {
    float x, y, vx;
    int kind;
    bool active;
};

struct FloatingText {
    float x, y, vy, life, max_life;
    std::string text;
    SDL_Color color;
    bool active;
};

struct DebrisParticle {
    float x, y, vx, vy;
    double angle, spin;
    float life, max_life;
    int tex_idx;
    bool active;
};

enum class GameState {
    TITLE,
    LEVEL_SELECT,
    SHIP_SELECT,
    PLAYING,
    PAUSED,
    STAGE_CLEAR,
    VICTORY,
    GAME_OVER
};

struct InputState {
    float move_x = 0.0f;
    float move_y = 0.0f;
    bool fire = false;
    float p2_move_x = 0.0f;
    float p2_move_y = 0.0f;
    bool p2_fire = false;
    bool up_pressed = false;
    bool down_pressed = false;
    bool left_pressed = false;
    bool right_pressed = false;
    bool ok_pressed = false;
    bool back_pressed = false;
    bool pause_pressed = false;
    bool exit_pressed = false;
};

struct PrevButtons {
    bool up = false, down = false, left = false, right = false, ok = false, back = false, pause = false;
};

static InputState poll_input(PrevButtons& prev) {
    InputState in;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) in.exit_pressed = true;
    }

    bool up_down = false, dn_down = false, lf_down = false, rt_down = false, ok_down = false, bk_down = false, ps_down = false;

#ifdef __WIIU__
    VPADStatus vpad{};
    VPADReadError err{};
    if (VPADRead(VPAD_CHAN_0, &vpad, 1, &err) > 0 && err == VPAD_READ_SUCCESS) {
        float lx = vpad.leftStick.x;
        float ly = -vpad.leftStick.y;
        if (std::fabs(lx) > 0.18f) in.move_x = lx;
        if (std::fabs(ly) > 0.18f) in.move_y = ly;

        if (vpad.hold & VPAD_BUTTON_LEFT)  { in.move_x = -1.0f; lf_down = true; }
        if (vpad.hold & VPAD_BUTTON_RIGHT) { in.move_x =  1.0f; rt_down = true; }
        if (vpad.hold & VPAD_BUTTON_UP)    { in.move_y = -1.0f; up_down = true; }
        if (vpad.hold & VPAD_BUTTON_DOWN)  { in.move_y =  1.0f; dn_down = true; }
        if (ly < -0.55f) up_down = true;
        if (ly >  0.55f) dn_down = true;

        if (vpad.hold & (VPAD_BUTTON_A | VPAD_BUTTON_B | VPAD_BUTTON_Y | VPAD_BUTTON_ZR)) in.fire = true;
        if (vpad.hold & (VPAD_BUTTON_A | VPAD_BUTTON_PLUS)) ok_down = true;
        if (vpad.hold & VPAD_BUTTON_PLUS) ps_down = true;
        if (vpad.hold & VPAD_BUTTON_B) bk_down = true;
        if (vpad.hold & VPAD_BUTTON_MINUS) in.exit_pressed = true;
    }

    KPADStatus kpad{};
    KPADError kerr{};
    if (KPADReadEx(WPAD_CHAN_0, &kpad, 1, &kerr) > 0 && kerr == KPAD_ERROR_OK &&
        kpad.extensionType == WPAD_EXT_PRO_CONTROLLER) {
        float lx = kpad.pro.leftStick.x;
        float ly = -kpad.pro.leftStick.y;
        if (std::fabs(lx) > 0.18f) in.p2_move_x = lx;
        if (std::fabs(ly) > 0.18f) in.p2_move_y = ly;

        if (kpad.pro.hold & WPAD_PRO_BUTTON_LEFT)  { in.p2_move_x = -1.0f; lf_down = true; }
        if (kpad.pro.hold & WPAD_PRO_BUTTON_RIGHT) { in.p2_move_x =  1.0f; rt_down = true; }
        if (kpad.pro.hold & WPAD_PRO_BUTTON_UP)    { in.p2_move_y = -1.0f; up_down = true; }
        if (kpad.pro.hold & WPAD_PRO_BUTTON_DOWN)  { in.p2_move_y =  1.0f; dn_down = true; }

        if (kpad.pro.hold & (WPAD_PRO_BUTTON_A | WPAD_PRO_BUTTON_B | WPAD_PRO_BUTTON_Y | WPAD_PRO_TRIGGER_ZR)) in.p2_fire = true;
        if (kpad.pro.hold & (WPAD_PRO_BUTTON_A | WPAD_PRO_BUTTON_PLUS)) ok_down = true;
        if (kpad.pro.hold & WPAD_PRO_BUTTON_PLUS) ps_down = true;
        if (kpad.pro.hold & WPAD_PRO_BUTTON_B) bk_down = true;
        if (kpad.pro.hold & WPAD_PRO_BUTTON_MINUS) in.exit_pressed = true;
    }
#else
    const Uint8* ks = SDL_GetKeyboardState(nullptr);
    if (ks[SDL_SCANCODE_LEFT]  || ks[SDL_SCANCODE_A]) { in.move_x -= 1.0f; lf_down = true; }
    if (ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D]) { in.move_x += 1.0f; rt_down = true; }
    if (ks[SDL_SCANCODE_UP]    || ks[SDL_SCANCODE_W]) { in.move_y -= 1.0f; up_down = true; }
    if (ks[SDL_SCANCODE_DOWN]  || ks[SDL_SCANCODE_S]) { in.move_y += 1.0f; dn_down = true; }
    if (ks[SDL_SCANCODE_SPACE] || ks[SDL_SCANCODE_Z]) in.fire = true;
    if (ks[SDL_SCANCODE_RETURN]) ok_down = true;
    if (ks[SDL_SCANCODE_P]) ps_down = true;
    if (ks[SDL_SCANCODE_BACKSPACE] || ks[SDL_SCANCODE_X]) bk_down = true;
    if (ks[SDL_SCANCODE_ESCAPE]) in.exit_pressed = true;
#endif

    in.up_pressed   = up_down && !prev.up;
    in.down_pressed = dn_down && !prev.down;
    in.left_pressed = lf_down && !prev.left;
    in.right_pressed = rt_down && !prev.right;
    in.ok_pressed   = ok_down && !prev.ok;
    in.back_pressed = bk_down && !prev.back;
    in.pause_pressed = ps_down && !prev.pause;
    prev.up   = up_down;
    prev.down = dn_down;
    prev.left = lf_down;
    prev.right = rt_down;
    prev.ok   = ok_down;
    prev.back = bk_down;
    prev.pause = ps_down;
    return in;
}

static bool rects_overlap(float ax, float ay, float aw, float ah,
                          float bx, float by, float bw, float bh) {
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

static void draw_filled_circle(SDL_Renderer* r, int cx, int cy, int radius) {
    for (int dy = -radius; dy <= radius; ++dy) {
        int dx = static_cast<int>(std::sqrt(static_cast<float>(radius * radius - dy * dy)));
        SDL_RenderDrawLine(r, cx - dx, cy + dy, cx + dx, cy + dy);
    }
}

static void draw_circle_outline(SDL_Renderer* r, int cx, int cy, int radius, int thickness = 2) {
    for (int t = 0; t < thickness; ++t) {
        int rad = radius - t;
        int x = rad, y = 0, err = 0;
        while (x >= y) {
            SDL_RenderDrawPoint(r, cx + x, cy + y);
            SDL_RenderDrawPoint(r, cx + y, cy + x);
            SDL_RenderDrawPoint(r, cx - y, cy + x);
            SDL_RenderDrawPoint(r, cx - x, cy + y);
            SDL_RenderDrawPoint(r, cx - x, cy - y);
            SDL_RenderDrawPoint(r, cx - y, cy - x);
            SDL_RenderDrawPoint(r, cx + y, cy - x);
            SDL_RenderDrawPoint(r, cx + x, cy - y);
            y += 1;
            if (err <= 0) err += 2 * y + 1;
            if (err > 0) { x -= 1; err -= 2 * x + 1; }
        }
    }
}

static void spawn_debris_burst(std::vector<DebrisParticle>& debris, float cx, float cy, int count) {
    for (int i = 0; i < count; ++i) {
        float ang = static_cast<float>(std::rand() % 628) / 100.0f;
        float spd = 90.0f + static_cast<float>(std::rand() % 240);
        debris.push_back({
            cx, cy,
            std::cos(ang) * spd,
            std::sin(ang) * spd - 100.0f,
            static_cast<double>(std::rand() % 360),
            static_cast<double>((std::rand() % 400) - 200),
            0.75f + static_cast<float>(std::rand() % 35) / 100.0f,
            1.0f,
            std::rand() % 4,
            true
        });
    }
}

static std::string format_score_padded(int score) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%08d", score);
    return std::string(buf);
}

static std::string format_timer(float secs) {
    int total = static_cast<int>(secs);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", total / 60, total % 60);
    return std::string(buf);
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
    TTF_Init();
    Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048);

    SDL_Window* win = SDL_CreateWindow("Platypus 2 Wii U",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        SCREEN_W, SCREEN_H, SDL_WINDOW_SHOWN);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    ClayFont clay_font;
    clay_font.load(ren, asset_path("data/font/font.png"));

    ThaiFont th_font;
    const char* font_candidates[] = { "font_th.ttf", "data/font/font_th.ttf", "data/font/thai.ttf", "thai.ttf" };
    for (const char* fc : font_candidates) {
        std::string fp = asset_path(fc);
        if (file_exists(fp)) {
            th_font.load(fp);
            if (th_font.loaded()) break;
        }
    }

    SDL_Texture* tex_layer_far  = load_sprite(ren, "data/layers/dune1-3.bmp", true);
    SDL_Texture* tex_layer_mid  = load_sprite(ren, "data/layers/dune1-1.bmp", true);
    SDL_Texture* tex_layer_near = load_sprite(ren, "data/layers/dune1-2.bmp", true);

    SDL_Texture* tex_logo     = load_sprite(ren, "data/interface/title_masked.png", true);
    SDL_Texture* tex_levels_bg = load_sprite(ren, "data/interface/levels1.png", false);
    SDL_Texture* tex_citric   = load_sprite(ren, "data/interface/logo1.png", false);
    SDL_Texture* tex_idigicon = load_sprite(ren, "data/interface/logo2.png", false);
    SDL_Texture* tex_heart    = load_sprite(ren, "data/interface/heart.png", false);
    SDL_Texture* tex_crate    = load_sprite(ren, "data/gfx/crate.bmp", true);
    SDL_Texture* tex_bar      = load_sprite(ren, "data/interface/bar.png", false);
    SDL_Texture* tex_marker   = load_sprite(ren, "data/interface/marker.png", true);
    SDL_Texture* tex_shiptype[4] = {
        load_sprite(ren, "data/interface/shiptype1.png", true),
        load_sprite(ren, "data/interface/shiptype2.png", true),
        load_sprite(ren, "data/interface/shiptype3.png", true),
        load_sprite(ren, "data/interface/shiptype4.png", true)
    };

    SDL_Texture* tex_player       = load_sprite(ren, "data/gfx/player1.bmp", true);
    SDL_Texture* tex_player_white = nullptr;
    {
        SDL_Surface* raw = IMG_Load(asset_path("data/gfx/player1.bmp").c_str());
        if (raw) {
            SDL_Surface* ws = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA8888, 0);
            SDL_FreeSurface(raw);
            if (ws) {
                Uint32* wpx = static_cast<Uint32*>(ws->pixels);
                Uint8 kr = 0, kg = 0, kb = 0;
                SDL_GetRGB(wpx[0], ws->format, &kr, &kg, &kb);
                int total = ws->w * ws->h;
                for (int i = 0; i < total; ++i) {
                    Uint8 rr = 0, gg = 0, bb = 0, aa = 0;
                    SDL_GetRGBA(wpx[i], ws->format, &rr, &gg, &bb, &aa);
                    int diff = std::abs(rr - kr) + std::abs(gg - kg) + std::abs(bb - kb);
                    if (diff <= 18) wpx[i] = SDL_MapRGBA(ws->format, 255, 255, 255, 0);
                    else wpx[i] = SDL_MapRGBA(ws->format, 255, 255, 255, 255);
                }
                tex_player_white = SDL_CreateTextureFromSurface(ren, ws);
                if (tex_player_white) SDL_SetTextureBlendMode(tex_player_white, SDL_BLENDMODE_BLEND);
                SDL_FreeSurface(ws);
            }
        }
    }
    SDL_Texture* tex_player2      = load_sprite(ren, "data/gfx/player2.bmp", true);
    SDL_Texture* tex_bullet       = load_sprite(ren, "data/gfx/bulletfront.bmp", true);
    SDL_Texture* tex_enemy_bullet = load_sprite(ren, "data/enemies/bullet.bmp", true);
    SDL_Texture* tex_balloon = load_sprite(ren, "data/gfx/balloons.bmp", true);
    SDL_Texture* tex_boat    = load_sprite(ren, "data/scenery/boat1.bmp", true);
    SDL_Texture* tex_cloud   = load_sprite(ren, "data/scenery/cloud1.bmp", true);
    SDL_Texture* tex_buoy = load_sprite(ren, "data/scenery/buoy3.bmp", true);
    SDL_Texture* tex_dish = load_sprite(ren, "data/scenery/dish.bmp", true);
    SDL_Texture* tex_planet[3] = {
        load_sprite(ren, "data/planets/planet2.bmp", true),
        load_sprite(ren, "data/planets/planet3.bmp", true),
        load_sprite(ren, "data/planets/planet5.bmp", true)
    };
    SDL_Texture* tex_erupt[5] = {
        load_sprite(ren, "data/scenery/eruption1.bmp", true),
        load_sprite(ren, "data/scenery/eruption2.bmp", true),
        load_sprite(ren, "data/scenery/eruption3.bmp", true),
        load_sprite(ren, "data/scenery/eruption4.bmp", true),
        load_sprite(ren, "data/scenery/eruption5.bmp", true)
    };
    SDL_Texture* tex_bubble = load_sprite(ren, "data/gfx/bubble.png", true);
    SDL_Texture* tex_laser  = load_sprite(ren, "data/gfx/laser.bmp", true);
    SDL_Texture* tex_exp[6] = {
        load_sprite(ren, "data/gfx/explosion_big1.bmp", true),
        load_sprite(ren, "data/gfx/explosion_big2.bmp", true),
        load_sprite(ren, "data/gfx/explosion_big3.bmp", true),
        load_sprite(ren, "data/gfx/explosion_big4.bmp", true),
        load_sprite(ren, "data/gfx/explosion_big5.bmp", true),
        load_sprite(ren, "data/gfx/explosion_big6.bmp", true)
    };
    SDL_Texture* tex_enemy[8] = {
        load_sprite(ren, "data/enemies/saucer.bmp", true),
        load_sprite(ren, "data/enemies/bomber1.bmp", true),
        load_sprite(ren, "data/enemies/gunship.bmp", true),
        load_sprite(ren, "data/enemies/saucer_red.bmp", true),
        load_sprite(ren, "data/enemies/saucer2.png", true),
        load_sprite(ren, "data/enemies/mine.bmp", true),
        load_sprite(ren, "data/enemies/eyeball.png", true),
        load_sprite(ren, "data/enemies/blob.png", true)
    };
    SDL_Texture* tex_boss[5] = {
        load_sprite(ren, "data/enemies/boss1-1.bmp", true),
        load_sprite(ren, "data/enemies/boss2-head1.bmp", true),
        load_sprite(ren, "data/enemies/boss3-1.bmp", true),
        load_sprite(ren, "data/enemies/boss4.bmp", true),
        load_sprite(ren, "data/enemies/boss5head.bmp", true)
    };
    SDL_Texture* tex_boss2_body   = load_sprite(ren, "data/enemies/boss2-body1.bmp", true);
    SDL_Texture* tex_boss2_tail   = load_sprite(ren, "data/enemies/boss2-tail1.bmp", true);
    SDL_Texture* tex_boss3_base   = load_sprite(ren, "data/enemies/boss3-base1.bmp", true);
    SDL_Texture* tex_boss4_bln    = load_sprite(ren, "data/enemies/boss4balloon.bmp", true);
    SDL_Texture* tex_boss5_hurt   = load_sprite(ren, "data/enemies/boss5headhurt.bmp", true);
    SDL_Texture* tex_boss5_body   = load_sprite(ren, "data/enemies/boss5body.bmp", true);
    SDL_Texture* tex_boss5_tail   = load_sprite(ren, "data/enemies/boss5tail.bmp", true);

    SDL_Texture* tex_debris[4] = {
        load_sprite(ren, "data/gfx/debris1-1.png", true),
        load_sprite(ren, "data/gfx/debris2-1.png", true),
        load_sprite(ren, "data/gfx/debris3-1.png", true),
        load_sprite(ren, "data/gfx/debris4-1.png", true)
    };

    Mix_Music* bgm_title      = load_bgm("music/title.ogg");
    Mix_Music* bgm_levelselect = load_bgm("music/levelselect.ogg");
    Mix_Music* bgm_shipselect  = load_bgm("music/shipselect.ogg");
    Mix_Music* bgm_highscore  = load_bgm("music/highscore.ogg");
    Mix_Music* bgm_levels[5]  = {
        load_bgm("music/level1.ogg"),
        load_bgm("music/level2.ogg"),
        load_bgm("music/level3.ogg"),
        load_bgm("music/level4.ogg"),
        load_bgm("music/level5.ogg")
    };
    Mix_Chunk* sfx_move         = load_sfx("data/sound/points.ogg");
    Mix_Chunk* sfx_select       = load_sfx("data/sound/clunk.ogg");
    Mix_Chunk* sfx_bullet       = load_sfx("data/sound/bullet.ogg");
    Mix_Chunk* sfx_enemy_bullet = load_sfx("data/sound/enemybullet.ogg");
    Mix_Chunk* sfx_powerup      = load_sfx("data/sound/powerup.ogg");
    Mix_Chunk* sfx_3way         = load_sfx("data/sound/3way.ogg");
    Mix_Chunk* sfx_rapid        = load_sfx("data/sound/rapid.ogg");
    Mix_Chunk* sfx_pulse        = load_sfx("data/sound/pulse.ogg");
    Mix_Chunk* sfx_1up          = load_sfx("data/sound/fruit.ogg");
    Mix_Chunk* sfx_expl[6] = {
        load_sfx("data/sound/explosion1.ogg"),
        load_sfx("data/sound/explosion2.ogg"),
        load_sfx("data/sound/explosion3.ogg"),
        load_sfx("data/sound/explosion4.ogg"),
        load_sfx("data/sound/explosion5.ogg"),
        load_sfx("data/sound/explosion6.ogg")
    };
    Mix_Chunk* sfx_enemylaser   = load_sfx("data/sound/enemylaser.ogg");
    Mix_Chunk* sfx_enemymissile = load_sfx("data/sound/enemymissile.ogg");

    std::vector<LevelEvent> levels[5];
    for (int i = 0; i < 5; ++i) {
        levels[i] = load_level_dat(asset_path("data/levels/level" + std::to_string(i + 1) + ".dat"));
    }

    // Snowflakes for real Platypus 2 title / ship-select atmosphere
    std::vector<SnowFlake> snow(55);
    for (auto& s : snow) {
        s.x = static_cast<float>(std::rand() % SCREEN_W);
        s.y = static_cast<float>(std::rand() % SCREEN_H);
        s.vy = 28.0f + static_cast<float>(std::rand() % 55);
        s.drift = static_cast<float>((std::rand() % 40) - 20);
        s.sz = 2 + (std::rand() % 4);
    }

    bool music_on = true;
    bool auto_fire = false;
    float screen_flash = 0.0f;
    float rumble_timer = 0.0f;
    bool coop_mode = false;
    int difficulty = 0; // 0=EASY, 1=NORMAL, 2=HARD
    int start_level_pick = 0;
    int menu_cursor = 0; // 0=START, 1=PLAYERS, 2=START_LV, 3=DIFF, 4=MUSIC, 5=EXIT
    int selected_ship_type = 0; // 0..3 => TYPE-1..4

    auto play_music = [&](Mix_Music* m) {
        if (!m) return;
        Mix_PlayMusic(m, -1);
        Mix_VolumeMusic(music_on ? MIX_MAX_VOLUME : 0);
    };

    play_music(bgm_title);

    GameState state = GameState::TITLE;
    int current_level = 0;
    int weather_mode = 0; // 0=none, 1=snow(11), 2=soot(12), 3=rain(13)
    int water_mode = 0;   // 0=water(8), 1=lava(9), 2=yellow(10)
    bool show_planet = false;
    float planet_x = SCREEN_W * 0.65f;
    float planet_y = 95.0f;
    int planet_kind = 1;
    std::size_t script_idx = 0;
    float script_wait_frames = 0.0f;
    float level_elapsed = 0.0f;
    int next_boss_score = 2500;

    float px = 140.0f, py = SCREEN_H * 0.5f - 36.0f;
    float p2x = 140.0f, p2y = SCREEN_H * 0.5f + 80.0f;
    float p2_fire_cooldown = 0.0f;
    float p2_invuln_timer = 0.0f;
    int p2_tilt = 2;
    int lives = 3;
    bool shield_active = false;
    int score = 0;
    int p2_score = 0;
    int p2_lives = 3;
    int high_score = 0;
    int pause_cursor = 0;
    {
        FILE* hf = std::fopen(asset_path("highscore.dat").c_str(), "rb");
        if (hf) { std::fread(&high_score, sizeof(high_score), 1, hf); std::fclose(hf); }
    }
    auto save_high_score = [&]() {
        if (score > high_score) {
            high_score = score;
            FILE* hf = std::fopen(asset_path("highscore.dat").c_str(), "wb");
            if (hf) { std::fwrite(&high_score, sizeof(high_score), 1, hf); std::fclose(hf); }
        }
    };
    int weapon_mode = 0; // 0=twin, 1=3way, 2=rapid, 3=heavy
    float weapon_timer = 0.0f;
    float fire_cooldown = 0.0f;
    float bg_scroll = 0.0f;
    float invuln_timer = 0.0f;
    float anim_timer = 0.0f;
    float fallback_spawn_timer = 1.2f;
    int player_tilt = 2;
    PrevButtons prev{};

    std::vector<Bullet> bullets;
    std::vector<Enemy> enemies;
    std::vector<PowerUp> powerups;
    std::vector<DebrisParticle> debris;
    std::vector<FloatingText> popups;
    std::vector<HitSpark> sparks;
    std::vector<ExplosionAnim> explosions;
    int stage_spawned = 0;
    int stage_killed = 0;
    int stage_bonus = 0;
    float stage_clear_timer = 0.0f;
    float shake_timer = 0.0f;
    float shake_mag = 0.0f;
    float banner_timer = 0.0f;
    float boss_warning_timer = 0.0f;
    float muzzle_flash_timer = 0.0f;
    int combo_count = 0;
    float combo_timer = 0.0f;
    std::string banner_text;
    Boss boss;

    auto load_level_bg = [&](int lvl_idx) {
        int n = (lvl_idx % 5) + 1;
        SDL_Texture* f = load_sprite(ren, "data/layers/dune" + std::to_string(n) + "-3.bmp", true);
        SDL_Texture* m = load_sprite(ren, "data/layers/dune" + std::to_string(n) + "-1.bmp", true);
        SDL_Texture* nr = load_sprite(ren, "data/layers/dune" + std::to_string(n) + "-2.bmp", true);
        if (f)  { if (tex_layer_far)  SDL_DestroyTexture(tex_layer_far);  tex_layer_far  = f; }
        if (m)  { if (tex_layer_mid)  SDL_DestroyTexture(tex_layer_mid);  tex_layer_mid  = m; }
        if (nr) { if (tex_layer_near) SDL_DestroyTexture(tex_layer_near); tex_layer_near = nr; }
    };

    auto start_level = [&](int lvl_idx) {
        current_level = lvl_idx % 5;
        script_idx = 0;
        script_wait_frames = 30.0f;
        level_elapsed = 0.0f;
        stage_spawned = 0;
        stage_killed = 0;
        weather_mode = 0;
        water_mode = (current_level == 2) ? 1 : 0;
        show_planet = (current_level == 2);
        planet_x = SCREEN_W * 0.6f;
        load_level_bg(current_level);
        play_music(bgm_levels[current_level]);
        banner_text = th_font.loaded()
            ? (std::string(Lang::AREA.th) + " " + std::to_string(current_level + 1))
            : (std::string(Lang::AREA.en) + " " + std::to_string(current_level + 1));
        banner_timer = 2.4f;
    };

    auto reset_game = [&]() {
        px = 140.0f;
        py = SCREEN_H * 0.5f - 60.0f;
        p2x = 140.0f;
        p2y = SCREEN_H * 0.5f + 60.0f;
        p2_fire_cooldown = 0.0f;
        p2_invuln_timer = 1.5f;
        lives = (difficulty == 0) ? 4 : (difficulty == 1 ? 3 : 2);
        shield_active = false;
        score = 0;
        p2_score = 0;
        p2_lives = lives;
        next_boss_score = 2500;
        weapon_mode = selected_ship_type;
        weapon_timer = 0.0f;
        fire_cooldown = 0.0f;
        invuln_timer = 1.5f;
        fallback_spawn_timer = 1.2f;
        boss = Boss{};
        bullets.clear();
        enemies.clear();
        powerups.clear();
        debris.clear();
        popups.clear();
        sparks.clear();
        explosions.clear();
        stage_spawned = 0;
        stage_killed = 0;
        shake_timer = 0.0f;
        banner_timer = 0.0f;
        boss_warning_timer = 0.0f;
        muzzle_flash_timer = 0.0f;
        combo_count = 0;
        combo_timer = 0.0f;
        start_level(start_level_pick);
        state = GameState::PLAYING;
    };

    auto add_shake = [&](float dur, float mag) {
        if (dur > shake_timer) shake_timer = dur;
        if (mag > shake_mag) shake_mag = mag;
#ifdef __WIIU__
        if (mag >= 6.0f) {
            rumble_timer = std::max(rumble_timer, dur * 0.7f);
            static uint8_t pat[1] = { 0xFF };
            VPADControlMotor(VPAD_CHAN_0, pat, 8);
        }
#endif
    };
    auto add_popup = [&](float x, float y, const std::string& txt, SDL_Color col) {
        popups.push_back({x, y, -58.0f, 0.85f, 0.85f, txt, col, true});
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

        InputState in = poll_input(prev);
        if (in.exit_pressed) { running = false; break; }

        bg_scroll += (110.0f + current_level * 18.0f) * dt;
        anim_timer += dt * 10.0f;
        if (shake_timer > 0.0f) { shake_timer -= dt; if (shake_timer <= 0.0f) shake_mag = 0.0f; }
        if (banner_timer > 0.0f) banner_timer -= dt;
        if (screen_flash > 0.0f) screen_flash -= dt;
        if (rumble_timer > 0.0f) {
            rumble_timer -= dt;
#ifdef __WIIU__
            if (rumble_timer <= 0.0f) VPADStopMotor(VPAD_CHAN_0);
#endif
        }
        if (boss_warning_timer > 0.0f) boss_warning_timer -= dt;
        if (muzzle_flash_timer > 0.0f) muzzle_flash_timer -= dt;
        if (combo_timer > 0.0f) { combo_timer -= dt; if (combo_timer <= 0.0f) combo_count = 0; }

        // Update weather particles (menu snow + gameplay snow/soot/rain from level*.dat)
        if (state == GameState::TITLE || state == GameState::SHIP_SELECT || (state == GameState::PLAYING && weather_mode > 0)) {
            if (state == GameState::PLAYING && show_planet) {
                planet_x -= 14.0f * dt;
                if (planet_x < -480.0f) show_planet = false;
            }
            for (auto& s : snow) {
                s.x += s.drift * dt;
                s.y += s.vy * dt;
                if (s.y > SCREEN_H) { s.y = -6.0f; s.x = static_cast<float>(std::rand() % SCREEN_W); }
                if (s.x < 0) s.x += SCREEN_W;
                if (s.x > SCREEN_W) s.x -= SCREEN_W;
            }
        }

        if (state == GameState::TITLE) {
            if (in.up_pressed)   { menu_cursor = (menu_cursor + 5) % 6; if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0); }
            if (in.down_pressed) { menu_cursor = (menu_cursor + 1) % 6; if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0); }
            if (in.left_pressed || in.right_pressed) {
                int dir = in.right_pressed ? 1 : -1;
                if (menu_cursor == 1) { coop_mode = !coop_mode; if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0); }
                else if (menu_cursor == 2) { start_level_pick = (start_level_pick + 5 + dir) % 5; if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0); }
                else if (menu_cursor == 3) { difficulty = (difficulty + 3 + dir) % 3; if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0); }
                else if (menu_cursor == 4) { music_on = !music_on; Mix_VolumeMusic(music_on ? MIX_MAX_VOLUME : 0); if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0); }
            }
            if (in.ok_pressed) {
                if (sfx_select) Mix_PlayChannel(-1, sfx_select, 0);
                if (menu_cursor == 0) {
                    state = GameState::LEVEL_SELECT;
                    if (bgm_levelselect) play_music(bgm_levelselect);
                } else if (menu_cursor == 1) {
                    coop_mode = !coop_mode;
                } else if (menu_cursor == 2) {
                    start_level_pick = (start_level_pick + 1) % 5;
                } else if (menu_cursor == 3) {
                    difficulty = (difficulty + 1) % 3;
                } else if (menu_cursor == 4) {
                    music_on = !music_on;
                    Mix_VolumeMusic(music_on ? MIX_MAX_VOLUME : 0);
                } else if (menu_cursor == 5) {
                    running = false;
                    break;
                }
            }
        } else if (state == GameState::LEVEL_SELECT) {
            if (in.left_pressed || in.up_pressed)   { start_level_pick = (start_level_pick + 4) % 5; if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0); }
            if (in.right_pressed || in.down_pressed){ start_level_pick = (start_level_pick + 1) % 5; if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0); }
            if (in.back_pressed) {
                if (sfx_select) Mix_PlayChannel(-1, sfx_select, 0);
                state = GameState::TITLE;
                play_music(bgm_title);
            } else if (in.ok_pressed) {
                if (sfx_select) Mix_PlayChannel(-1, sfx_select, 0);
                state = GameState::SHIP_SELECT;
                if (bgm_shipselect) play_music(bgm_shipselect);
            }
        } else if (state == GameState::SHIP_SELECT) {
            if (in.up_pressed || in.left_pressed)    { selected_ship_type = (selected_ship_type + 3) % 4; if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0); }
            if (in.down_pressed || in.right_pressed) { selected_ship_type = (selected_ship_type + 1) % 4; if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0); }
            if (in.back_pressed) {
                if (sfx_select) Mix_PlayChannel(-1, sfx_select, 0);
                state = GameState::LEVEL_SELECT;
                if (bgm_levelselect) play_music(bgm_levelselect);
            } else if (in.ok_pressed) {
                reset_game();
            }
        } else if (state == GameState::PAUSED) {
            if (in.up_pressed)   { pause_cursor = (pause_cursor + 3) % 4; if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0); }
            if (in.down_pressed) { pause_cursor = (pause_cursor + 1) % 4; if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0); }
            if (in.back_pressed) { state = GameState::PLAYING; if (music_on) Mix_VolumeMusic(MIX_MAX_VOLUME); }
            else if (in.ok_pressed) {
                if (sfx_select) Mix_PlayChannel(-1, sfx_select, 0);
                if (pause_cursor == 0) { state = GameState::PLAYING; if (music_on) Mix_VolumeMusic(MIX_MAX_VOLUME); }
                else if (pause_cursor == 1) { auto_fire = !auto_fire; }
                else if (pause_cursor == 2) reset_game();
                else { save_high_score(); state = GameState::TITLE; play_music(bgm_title); }
            }
        } else if (state == GameState::STAGE_CLEAR) {
            stage_clear_timer += dt;
            if (in.ok_pressed || stage_clear_timer >= 5.0f) {
                if (sfx_select) Mix_PlayChannel(-1, sfx_select, 0);
                start_level(current_level + 1);
                state = GameState::PLAYING;
            }
        } else if (state == GameState::VICTORY || state == GameState::GAME_OVER) {
            if (in.ok_pressed) {
                state = GameState::TITLE;
                play_music(bgm_title);
            }
        } else if (state == GameState::PLAYING) {
            if (in.pause_pressed) { pause_cursor = 0; state = GameState::PAUSED; if (music_on) Mix_VolumeMusic(MIX_MAX_VOLUME / 3); }
            level_elapsed += dt;
            float diff_mult = (difficulty == 0) ? 0.85f : (difficulty == 1 ? 1.0f : 1.3f);

            const float speed = 440.0f;
            float p1_mx = in.move_x;
            float p1_my = in.move_y;
            bool p1_fire = in.fire;
            if (!coop_mode) {
                if (std::fabs(in.p2_move_x) > 0.18f) p1_mx = in.p2_move_x;
                if (std::fabs(in.p2_move_y) > 0.18f) p1_my = in.p2_move_y;
                p1_fire = p1_fire || in.p2_fire;
            }
            px += p1_mx * speed * dt;
            py += p1_my * speed * dt;
            if (coop_mode) {
                p2x += in.p2_move_x * speed * dt;
                p2y += in.p2_move_y * speed * dt;
                if (p2x < 16.0f) p2x = 16.0f;
                if (p2x > SCREEN_W - 120.0f) p2x = SCREEN_W - 120.0f;
                if (p2y < 16.0f) p2y = 16.0f;
                if (p2y > SCREEN_H - 90.0f) p2y = SCREEN_H - 90.0f;
                if (in.p2_move_y < -0.25f) p2_tilt = 0;
                else if (in.p2_move_y > 0.25f) p2_tilt = 4;
                else p2_tilt = 2;
                if (p2_fire_cooldown > 0.0f) p2_fire_cooldown -= dt;
                if ((in.p2_fire || auto_fire) && p2_fire_cooldown <= 0.0f) {
                    bullets.push_back({p2x + 96.0f, p2y + 22.0f, 900.0f, 0.0f, 1, false, true, 1, false});
                    bullets.push_back({p2x + 96.0f, p2y + 42.0f, 900.0f, 0.0f, 1, false, true, 1, false});
                    p2_fire_cooldown = 0.15f;
                    muzzle_flash_timer = 0.06f;
                if (weapon_mode == 3 && sfx_pulse) Mix_PlayChannel(-1, sfx_pulse, 0);
                else if (sfx_bullet) Mix_PlayChannel(-1, sfx_bullet, 0);
                }
            }
            if (px < 16.0f) px = 16.0f;
            if (px > SCREEN_W - 120.0f) px = SCREEN_W - 120.0f;
            if (py < 16.0f) py = 16.0f;
            if (py > SCREEN_H - 90.0f) py = SCREEN_H - 90.0f;

            if (p1_my < -0.25f) player_tilt = 0;
            else if (p1_my > 0.25f) player_tilt = 4;
            else player_tilt = 2;

            if (invuln_timer > 0.0f) invuln_timer -= dt;
            if (p2_invuln_timer > 0.0f) p2_invuln_timer -= dt;
            if (fire_cooldown > 0.0f) fire_cooldown -= dt;
            if (weapon_timer > 0.0f) {
                weapon_timer -= dt;
                if (weapon_timer <= 0.0f) weapon_mode = selected_ship_type;
            }

            if ((p1_fire || auto_fire) && fire_cooldown <= 0.0f) {
                if (weapon_mode == 1) {
                    // TYPE-2: 3-Way Spread
                    bullets.push_back({px + 96.0f, py + 32.0f, 880.0f,   0.0f, 1, false, true});
                    bullets.push_back({px + 92.0f, py + 24.0f, 840.0f, -190.0f, 1, false, true});
                    bullets.push_back({px + 92.0f, py + 40.0f, 840.0f,  190.0f, 1, false, true});
                    fire_cooldown = 0.17f;
                } else if (weapon_mode == 2) {
                    // TYPE-3: Rapid Fire
                    bullets.push_back({px + 96.0f, py + 32.0f, 940.0f, 0.0f, 1, false, true});
                    fire_cooldown = 0.075f;
                } else if (weapon_mode == 3) {
                    // TYPE-4: Green Crescent Energy Wave (piercing!)
                    bullets.push_back({px + 96.0f, py + 28.0f, 680.0f, 0.0f, 3, false, true, 0, true});
                    // Exact _fp2player_update (Platypus2.RWG 0x0187f2..0x018846): ship_type==3 && weapon==3 -> 7 frames
                    fire_cooldown = (selected_ship_type == 3) ? (7.0f / 60.0f) : 0.24f;
                } else {
                    // TYPE-1: Twin Shot
                    bullets.push_back({px + 96.0f, py + 22.0f, 900.0f, 0.0f, 1, false, true});
                    bullets.push_back({px + 96.0f, py + 42.0f, 900.0f, 0.0f, 1, false, true});
                    fire_cooldown = 0.16f;
                }
                muzzle_flash_timer = 0.06f;
                if (weapon_mode == 3 && sfx_pulse) Mix_PlayChannel(-1, sfx_pulse, 0);
                else if (weapon_mode == 2 && sfx_rapid) Mix_PlayChannel(-1, sfx_rapid, 0);
                else if (weapon_mode == 1 && sfx_3way) Mix_PlayChannel(-1, sfx_3way, 0);
                else if (sfx_bullet) Mix_PlayChannel(-1, sfx_bullet, 0);
            }

            if (!boss.active && score >= next_boss_score) {
                boss.active = true;
                boss.x = SCREEN_W + 60.0f;
                boss.y = SCREEN_H * 0.5f - 130.0f;
                boss.phase = 0.0f;
                boss.fire_cooldown = 1.2f;
                boss.max_hp = static_cast<int>((35 + current_level * 15) * diff_mult);
                boss.hp = boss.max_hp;
                boss_warning_timer = 2.4f;
            }

            if (!boss.active) {
                const auto& script = levels[current_level];
                if (!script.empty()) {
                    script_wait_frames -= dt * 60.0f;
                    int guard = 0;
                    while (script_wait_frames <= 0.0f && guard < 16) {
                        guard++;
                        if (script_idx >= script.size()) {
                            boss.active = true;
                            boss.x = SCREEN_W + 60.0f;
                            boss.y = SCREEN_H * 0.5f - 130.0f;
                            boss.max_hp = static_cast<int>((35 + current_level * 15) * diff_mult);
                            boss.hp = boss.max_hp;
                            boss_warning_timer = 2.4f;
                            break;
                        }
                        const LevelEvent& ev = script[script_idx++];
                        int delay = ev.frame_or_time;
                        if (delay > 0 && delay <= 600) {
                            script_wait_frames += static_cast<float>(delay) * 0.65f;
                        }
                        // Verified environment opcodes from Platypus2.RWG (_fp2level_commandnumber):
                        // 8=water, 9=lava, 10=wateryellow, 11=snow, 12=soot, 13=rain, 14=planet
                        if (ev.type_id == 8) water_mode = 0;
                        else if (ev.type_id == 9) water_mode = 1;
                        else if (ev.type_id == 10) water_mode = 2;
                        else if (ev.type_id == 11) weather_mode = 1;
                        else if (ev.type_id == 12) weather_mode = 2;
                        else if (ev.type_id == 13) weather_mode = 3;
                        else if (ev.type_id == 14) {
                            show_planet = true;
                            planet_kind = std::abs(ev.p[0]) % 3;
                            planet_x = SCREEN_W + 80.0f;
                            if (ev.p[2] > 10 && ev.p[2] < 280) planet_y = static_cast<float>(ev.p[2]);
                        }
                        // Verified directly from Platypus2.RWG (_fp2level_commandnumber):
                        // 24=coins, 25=x2, 26=pods, 27=shield, 28=life, 29=lightning
                        if (ev.type_id == 24 || ev.type_id == 26 || ev.type_id == 27 || ev.type_id == 28 || ev.type_id == 29) {
                            float py_spawn = 120.0f + static_cast<float>(std::rand() % (SCREEN_H - 260));
                            if (ev.p[1] > 20 && ev.p[1] < 460) py_spawn = static_cast<float>(ev.p[1]) * 1.5f;
                            int pu_kind = (ev.type_id == 27) ? 4 : ((ev.type_id == 29) ? 3 : ((ev.type_id == 26) ? 1 : 2));
                            powerups.push_back({SCREEN_W + 30.0f, py_spawn, -140.0f, pu_kind, true});
                        }
                        if (ev.type_id == 21 || ev.type_id == 22) {
                            // Mapped using verified Platypus2.RWG enemy table (offset from domeship/bullet tables):
                            // Triggers boss when reaching level boss entry IDs from level1..5.dat
                            int id = ev.p[0];
                            if (ev.type_id == 22 && (id == 60 || id == 58 || id == 63 || id == 62 || id == 82)) {
                                boss.active = true;
                                boss.x = SCREEN_W + 60.0f;
                                boss.y = SCREEN_H * 0.5f - 130.0f;
                                boss.phase = 0.0f;
                                boss.fire_cooldown = 1.2f;
                                boss.max_hp = static_cast<int>((42 + current_level * 18) * diff_mult);
                                boss.hp = boss.max_hp;
                                boss_warning_timer = 2.4f;
                                break;
                            }
                            int kind = 0;
                            if (id == 24 || id == 42) kind = 0;       // saucer
                            else if (id == 25 || id == 43) kind = 3;  // saucerred
                            else if (id == 26 || id == 44) kind = 4;  // saucer2
                            else if (id == 27 || id == 47 || id == 48) kind = 1; // bomber
                            else if (id == 28 || id == 50 || id == 52 || id == 53) kind = 2; // gunship
                            else if (id == 29 || id == 30 || id == 15 || id == 16) kind = 5; // mine
                            else if (id == 70 || id == 71 || id == 72 || id == 73) kind = 6; // eyeball
                            else if (id == 74 || id == 75 || id == 76 || id == 77) kind = 7; // blob
                            else kind = std::abs(id) % 8;
                            float spawn_y = 70.0f + static_cast<float>(std::rand() % (SCREEN_H - 180));
                            // Real PC level*.dat stores Y in ev.p[1] in 480p coords -> scale x1.5 to 720p
                            if (ev.type_id == 22 && ev.p[1] > 20 && ev.p[1] < 460) {
                                spawn_y = static_cast<float>(ev.p[1]) * 1.5f;
                            } else if (ev.p[2] > 40 && ev.p[2] < SCREEN_H - 100) {
                                spawn_y = static_cast<float>(ev.p[2]);
                            }
                            int count = (ev.type_id == 22) ? 2 : 1;
                            for (int c = 0; c < count; ++c) {
                                int hp = static_cast<int>(((kind == 2) ? 3 : (kind == 1 ? 2 : 1)) * diff_mult);
                                if (hp < 1) hp = 1;
                                float evx = (-210.0f - (kind * 35.0f) - (current_level * 15.0f)) * diff_mult;
                                stage_spawned++;
                                enemies.push_back({
                                    SCREEN_W + 40.0f + c * 90.0f,
                                    spawn_y + (c * 34.0f - (count > 1 ? 17.0f : 0.0f)),
                                    evx, 0.0f, hp, hp, kind,
                                    static_cast<float>(std::rand() % 628) / 100.0f,
                                    1.2f + (std::rand() % 180) / 100.0f,
                                    0.0f, true
                                });
                            }
                            fallback_spawn_timer = 1.8f;
                        }
                    }
                }

                fallback_spawn_timer -= dt;
                if (fallback_spawn_timer <= 0.0f) {
                    int kind = std::rand() % std::min(8, 4 + current_level);
                    float spawn_y = 80.0f + (std::rand() % (SCREEN_H - 200));
                    int hp = (kind == 2 || kind == 4 || kind == 6) ? 3 : ((kind == 1 || kind == 3 || kind == 7) ? 2 : 1);
                    stage_spawned++;
                    enemies.push_back({
                        SCREEN_W + 40.0f, spawn_y,
                        (-220.0f - kind * 30.0f) * diff_mult, 0.0f, hp, hp, kind,
                        static_cast<float>(std::rand() % 628) / 100.0f,
                        1.5f, 0.0f, true
                    });
                    fallback_spawn_timer = 1.4f;
                }
            }

            if (boss.active) {
                if (boss.hit_flash > 0.0f) boss.hit_flash -= dt;
                boss.phase += dt * 1.8f;
                if (boss.x > SCREEN_W - 310.0f) boss.x -= 140.0f * dt;
                else boss.y = (SCREEN_H * 0.5f - 138.0f) + std::sin(boss.phase) * 150.0f;
                boss.fire_cooldown -= dt;
                if (boss.fire_cooldown <= 0.0f) {
                    bool enraged = (boss.hp * 2 <= boss.max_hp);
                    int btype = current_level % 5;
                    if (btype == 0) {
                        // Boss 1: Classic 3-way / 4-way fan burst
                        int n = enraged ? 4 : 3;
                        for (int k = 0; k < n; ++k) {
                            float vy = (k - (n - 1) * 0.5f) * 95.0f * diff_mult;
                            bullets.push_back({boss.x, boss.y + 85.0f + k * 38.0f, -490.0f * diff_mult, vy, 1, true, true});
                        }
                        boss.fire_cooldown = (enraged ? 0.95f : 1.30f) / diff_mult;
                        if (sfx_enemy_bullet) Mix_PlayChannel(-1, sfx_enemy_bullet, 0);
                    } else if (btype == 1) {
                        // Boss 2: Twin heavy straight cannons + aimed center shot
                        bullets.push_back({boss.x, boss.y + 60.0f,  -560.0f * diff_mult, 0.0f, 1, true, true});
                        bullets.push_back({boss.x, boss.y + 180.0f, -560.0f * diff_mult, 0.0f, 1, true, true});
                        float dx = px - boss.x, dy = py - (boss.y + 120.0f);
                        float len = std::max(1.0f, std::sqrt(dx * dx + dy * dy));
                        bullets.push_back({boss.x, boss.y + 120.0f, (dx / len) * 460.0f * diff_mult, (dy / len) * 460.0f * diff_mult, 1, true, true});
                        boss.fire_cooldown = (enraged ? 0.85f : 1.25f) / diff_mult;
                        if (sfx_enemymissile) Mix_PlayChannel(-1, sfx_enemymissile, 0);
                    } else if (btype == 2) {
                        // Boss 3: Wide sweeping lava wave
                        int n = enraged ? 5 : 4;
                        for (int k = 0; k < n; ++k) {
                            float ang = (-0.55f + k * (1.10f / (n - 1)));
                            bullets.push_back({boss.x, boss.y + 120.0f, -std::cos(ang) * 440.0f * diff_mult, std::sin(ang) * 320.0f * diff_mult, 1, true, true});
                        }
                        boss.fire_cooldown = (enraged ? 1.00f : 1.40f) / diff_mult;
                        if (sfx_enemylaser) Mix_PlayChannel(-1, sfx_enemylaser, 0);
                    } else if (btype == 3) {
                        // Boss 4: Balloon bomber vertical rain + horizontal barrage
                        bullets.push_back({boss.x + 40.0f, boss.y + 150.0f, -260.0f * diff_mult, 220.0f, 1, true, true});
                        bullets.push_back({boss.x + 120.0f, boss.y + 150.0f, -310.0f * diff_mult, -200.0f, 1, true, true});
                        bullets.push_back({boss.x, boss.y + 110.0f, -540.0f * diff_mult, 0.0f, 1, true, true});
                        if (enraged) bullets.push_back({boss.x, boss.y + 170.0f, -580.0f * diff_mult, 60.0f, 1, true, true});
                        boss.fire_cooldown = (enraged ? 0.80f : 1.15f) / diff_mult;
                        if (sfx_enemymissile) Mix_PlayChannel(-1, sfx_enemymissile, 0);
                    } else {
                        // Boss 5: Fast alien spiral burst
                        int n = enraged ? 6 : 4;
                        for (int k = 0; k < n; ++k) {
                            float ang = boss.phase * 1.4f + k * (3.14159f / n) - 1.57f;
                            bullets.push_back({boss.x + 20.0f, boss.y + 125.0f, -std::fabs(std::cos(ang)) * 520.0f * diff_mult - 120.0f, std::sin(ang) * 280.0f * diff_mult, 1, true, true});
                        }
                        boss.fire_cooldown = (enraged ? 0.72f : 1.05f) / diff_mult;
                        if (sfx_enemylaser) Mix_PlayChannel(-1, sfx_enemylaser, 0);
                    }
                }
                for (auto& b : bullets) {
                    if (!b.active || b.from_enemy) continue;
                    if (rects_overlap(b.x, b.y, 44, 18, boss.x + 20, boss.y + 20, 210, 230)) {
                        if (!b.piercing) b.active = false;
                        boss.hp -= b.dmg;
                        boss.hit_flash = 0.08f;
                        sparks.push_back({b.x, b.y, 0.14f});
                        spawn_debris_burst(debris, b.x, b.y, 2);
                        if (boss.hp <= 0) {
                            boss.active = false;
                            int bpts = (current_level == 2) ? 5000 : 2000;
                            if (b.owner == 1 && coop_mode) {
                                int prev_s = p2_score;
                                p2_score += bpts;
                                if ((p2_score / 100000) > (prev_s / 100000)) { p2_lives++; if (sfx_powerup) Mix_PlayChannel(-1, sfx_powerup, 0); }
                            } else {
                                int prev_s = score;
                                score += bpts;
                                if ((score / 100000) > (prev_s / 100000)) { lives++; add_popup(px, py - 50.0f, "1UP!", {120, 255, 120, 255}); if (sfx_powerup) Mix_PlayChannel(-1, sfx_powerup, 0); }
                            }
                            next_boss_score = score + 2500;
                            add_shake(0.5f, 12.0f);
                            screen_flash = 0.35f;
                            add_popup(boss.x + 80.0f, boss.y + 90.0f, "+" + std::to_string(bpts), {255, 235, 80, 255});
                            {
                                int pct_eval = (stage_spawned > 0) ? std::min(100, (stage_killed * 100) / stage_spawned) : 100;
                                // Exact _fp2level_evaluate (Platypus2.RWG 0x0106d7..0x01079e)
                                if      (pct_eval >= 100) stage_bonus = 50000;
                                else if (pct_eval >=  95) stage_bonus = 25000;
                                else if (pct_eval >=  90) stage_bonus = 10000;
                                else if (pct_eval >=  75) stage_bonus =  5000;
                                else if (pct_eval >=  50) stage_bonus =  2000;
                                else if (pct_eval >=  25) stage_bonus =  1000;
                                else                      stage_bonus =     0;
                                score += stage_bonus;
                            }
                            if (lives < 5) { lives++; if (sfx_1up) Mix_PlayChannel(-1, sfx_1up, 0); banner_text = th_font.loaded() ? "ผ่านด่าน! +1 ชีวิต" : "STAGE CLEAR! +1UP"; banner_timer = 2.2f; }
                            explosions.push_back({boss.x + 120.0f, boss.y + 120.0f, 340.0f, 0.0f, 0.72f});
                            spawn_debris_burst(debris, boss.x + 120.0f, boss.y + 120.0f, 24);
                            if (sfx_expl[2]) Mix_PlayChannel(-1, sfx_expl[2], 0);
                            if (sfx_expl[0]) Mix_PlayChannel(-1, sfx_expl[0], 0);
                            if (current_level >= 4) {
                                score += 1000;
                                save_high_score();
                                state = GameState::VICTORY;
                                if (bgm_highscore) play_music(bgm_highscore);
                            } else {
                                stage_clear_timer = 0.0f;
                                state = GameState::STAGE_CLEAR;
                            }
                            break;
                        }
                    }
                }
            }

            for (auto& b : bullets) {
                if (!b.active) continue;
                b.x += b.vx * dt;
                b.y += b.vy * dt;
                if (b.x > SCREEN_W + 50.0f || b.x < -50.0f || b.y < -50.0f || b.y > SCREEN_H + 50.0f) {
                    b.active = false;
                }
                if (b.from_enemy) {
                    bool hit_p1 = (lives > 0 && invuln_timer <= 0.0f && rects_overlap(b.x, b.y, 18, 14, px + 14, py + 12, 74, 44));
                    bool hit_p2 = (coop_mode && p2_lives > 0 && p2_invuln_timer <= 0.0f && rects_overlap(b.x, b.y, 18, 14, p2x + 14, p2y + 12, 74, 44));
                    if (hit_p1 || hit_p2) {
                        b.active = false;
                        if (shield_active) {
                            shield_active = false;
                            if (hit_p1) invuln_timer = 1.2f;
                            if (hit_p2) p2_invuln_timer = 1.2f;
                            add_shake(0.18f, 6.0f);
                            if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0);
                            banner_text = th_font.loaded() ? Lang::SHIELD_BREAK.th : Lang::SHIELD_BREAK.en;
                            banner_timer = 1.2f;
                        } else {
                            add_shake(0.32f, 9.0f);
                            float ex = hit_p1 ? px + 40.0f : p2x + 40.0f;
                            float ey = hit_p1 ? py + 30.0f : p2y + 30.0f;
                            spawn_debris_burst(debris, ex, ey, 10);
                            if (sfx_expl[0]) Mix_PlayChannel(-1, sfx_expl[0], 0);
                            if (hit_p1) { lives = std::max(0, lives - 1); invuln_timer = 1.5f; weapon_mode = selected_ship_type; weapon_timer = 0.0f; }
                            if (hit_p2) { p2_lives = std::max(0, p2_lives - 1); p2_invuln_timer = 1.5f; }
                        }
                        if (lives <= 0 && (!coop_mode || p2_lives <= 0)) {
                            save_high_score();
                            state = GameState::GAME_OVER;
                            play_music(bgm_title);
                        }
                    }
                }
            }

            for (auto& en : enemies) {
                if (!en.active) continue;
                if (en.hit_flash > 0.0f) { en.hit_flash -= dt; if (en.hit_flash < 0.0f) en.hit_flash = 0.0f; }
                en.phase += dt * 3.0f;
                en.x += en.vx * dt;
                en.y += std::sin(en.phase) * 70.0f * dt;
                en.fire_cooldown -= dt;
                if (en.fire_cooldown <= 0.0f && en.x < SCREEN_W - 80.0f && en.x > 180.0f) {
                    if (en.kind >= 1) {
                        float aim_vy = 0.0f;
                        if (en.kind == 2) {
                            float dx = (px - en.x);
                            float dy = (py - en.y);
                            float len = std::sqrt(dx * dx + dy * dy);
                            if (len > 1.0f) aim_vy = (dy / len) * 280.0f * diff_mult;
                        }
                        bullets.push_back({en.x - 10.0f, en.y + 24.0f, -430.0f * diff_mult, aim_vy, 1, true, true});
                        if (sfx_enemy_bullet) Mix_PlayChannel(-1, sfx_enemy_bullet, 0);
                    }
                    en.fire_cooldown = (1.8f + (std::rand() % 120) / 100.0f) / diff_mult;
                }
                if (en.x < -140.0f) en.active = false;

                float ew = (en.kind == 2) ? 104.0f : 90.0f;
                float eh = (en.kind == 2) ? 88.0f : 56.0f;

                for (auto& b : bullets) {
                    if (!b.active || b.from_enemy) continue;
                    if (rects_overlap(b.x, b.y, 44, 24, en.x, en.y, ew, eh)) {
                        if (!b.piercing) b.active = false;
                        en.hp -= b.dmg;
                        en.hit_flash = 0.08f;
                        sparks.push_back({b.x + 12.0f, b.y + 8.0f, 0.12f});
                        if (en.hp <= 0) {
                            en.active = false;
                            combo_count++;
                            combo_timer = 2.6f;
                            int mult = std::min(4, 1 + (combo_count / 3));
                            int base_pts = (en.kind == 1) ? 500 : ((en.kind == 2) ? 250 : ((en.kind == 0 || en.kind == 3) ? 100 : 200));
                            int pts = base_pts * mult;
                            if (b.owner == 1 && coop_mode) {
                                int prev_s = p2_score;
                                p2_score += pts;
                                if ((p2_score / 100000) > (prev_s / 100000)) { p2_lives++; if (sfx_powerup) Mix_PlayChannel(-1, sfx_powerup, 0); }
                            } else {
                                int prev_s = score;
                                score += pts;
                                if ((score / 100000) > (prev_s / 100000)) { lives++; add_popup(px, py - 50.0f, "1UP!", {120, 255, 120, 255}); if (sfx_powerup) Mix_PlayChannel(-1, sfx_powerup, 0); }
                            }
                            // Avoid Wii U GX2 viewport flicker on every normal enemy kill
                            add_popup(en.x + 12.0f, en.y, "+" + std::to_string(pts), {255, 225, 95, 255});
                            stage_killed++;
                            explosions.push_back({en.x + ew * 0.5f, en.y + eh * 0.5f, ew * 1.45f, 0.0f, 0.42f});
                            spawn_debris_burst(debris, en.x + ew * 0.5f, en.y + eh * 0.5f, 8);
                            int s_idx = std::rand() % 6;
                            if (sfx_expl[s_idx]) Mix_PlayChannel(-1, sfx_expl[s_idx], 0);
                            if ((std::rand() % 100) < 18) {
                                powerups.push_back({en.x, en.y + 10.0f, -140.0f, 1 + (std::rand() % 4), true});
                            }
                            break;
                        }
                    }
                }

                if (en.active && invuln_timer <= 0.0f &&
                    (rects_overlap(px + 12, py + 12, 76, 44, en.x + 8, en.y + 8, ew - 16, eh - 16) ||
                     (coop_mode && rects_overlap(p2x + 12, p2y + 12, 76, 44, en.x + 8, en.y + 8, ew - 16, eh - 16)))) {
                    en.active = false;
                    if (shield_active) {
                        shield_active = false;
                        invuln_timer = 1.2f;
                        add_shake(0.18f, 6.0f);
                        if (sfx_move) Mix_PlayChannel(-1, sfx_move, 0);
                        banner_text = th_font.loaded() ? Lang::SHIELD_BREAK.th : Lang::SHIELD_BREAK.en;
                        banner_timer = 1.2f;
                    } else {
                        add_shake(0.32f, 9.0f);
                        spawn_debris_burst(debris, px + 40.0f, py + 30.0f, 10);
                        if (sfx_expl[0]) Mix_PlayChannel(-1, sfx_expl[0], 0);
                        lives--;
                        invuln_timer = 1.5f; weapon_mode = selected_ship_type; weapon_timer = 0.0f;
                    }
                    if (lives <= 0) {
                        save_high_score();
                        state = GameState::GAME_OVER;
                        play_music(bgm_title);
                    }
                }
            }

            for (auto& pu : powerups) {
                if (!pu.active) continue;
                pu.x += pu.vx * dt;
                if (pu.x < -60.0f) pu.active = false;
                if (rects_overlap(pu.x, pu.y, 44, 52, px, py, 102, 74) ||
                    (coop_mode && rects_overlap(pu.x, pu.y, 44, 52, p2x, p2y, 102, 74))) {
                    pu.active = false;
                    if (pu.kind == 4) {
                        shield_active = true;
                        banner_text = th_font.loaded() ? Lang::SHIELD_ON.th : Lang::SHIELD_ON.en;
                    } else {
                        // Exact _fp2player_setweapon (Platypus2.RWG 0x017830): reset cooldown on switch, +599f capped at 2969f
                        if (pu.kind != weapon_mode) fire_cooldown = 0.0f;
                        weapon_mode = pu.kind;
                        weapon_timer = std::min(weapon_timer + (599.0f / 60.0f), (2969.0f / 60.0f));
                        if (pu.kind == 1) banner_text = th_font.loaded() ? "ได้ปืน 3 ทาง!" : "3-WAY SPREAD!";
                        else if (pu.kind == 2) banner_text = th_font.loaded() ? "ได้ปืนรัว!" : "RAPID FIRE!";
                        else banner_text = th_font.loaded() ? "ได้ปืนพลังสูง!" : "HEAVY PULSE!";
                    }
                    banner_timer = 1.6f;
                    score += 250;
                    add_popup(pu.x, pu.y - 10.0f, "+250", {120, 255, 160, 255});
                    if (sfx_powerup) Mix_PlayChannel(-1, sfx_powerup, 0);
                    if (pu.kind == 2 && sfx_rapid) Mix_PlayChannel(-1, sfx_rapid, 0);
                    if (pu.kind == 1 && sfx_3way) Mix_PlayChannel(-1, sfx_3way, 0);
                    if (pu.kind == 3 && sfx_pulse) Mix_PlayChannel(-1, sfx_pulse, 0);
                }
            }

            for (auto& ex : explosions) ex.timer += dt;
            explosions.erase(std::remove_if(explosions.begin(), explosions.end(), [](const ExplosionAnim& e){ return e.timer >= e.dur; }), explosions.end());

            for (auto& sp : sparks) sp.life -= dt;
            sparks.erase(std::remove_if(sparks.begin(), sparks.end(), [](const HitSpark& s){ return s.life <= 0.0f; }), sparks.end());

            for (auto& fp : popups) {
                if (!fp.active) continue;
                fp.y += fp.vy * dt;
                fp.life -= dt;
                if (fp.life <= 0.0f) fp.active = false;
            }

            for (auto& d : debris) {
                if (!d.active) continue;
                d.x += d.vx * dt;
                d.y += d.vy * dt;
                d.vy += 420.0f * dt;
                d.angle += d.spin * dt;
                d.life -= dt;
                if (d.life <= 0.0f) d.active = false;
            }
        }

        // ---- RENDER ----
        // Smooth clamped viewport shake (prevents GX2 black-edge flicker on Wii U)
        SDL_RenderSetViewport(ren, nullptr);
        bool on_menu = (state == GameState::TITLE || state == GameState::SHIP_SELECT);
        draw_sky_and_sea(ren, current_level, on_menu, on_menu ? -1 : water_mode);
        if (tex_balloon && !on_menu) {
            int bx1 = SCREEN_W - (static_cast<int>(bg_scroll * 0.22f) % (SCREEN_W + 180));
            int bx2 = SCREEN_W - (static_cast<int>(bg_scroll * 0.16f + 640) % (SCREEN_W + 180));
            int by1 = 110 + static_cast<int>(std::sin(anim_timer * 0.2f) * 14.0f);
            int by2 = 165 + static_cast<int>(std::cos(anim_timer * 0.18f) * 12.0f);
            SDL_Rect br1{bx1, by1, 96, 46};
            SDL_Rect br2{bx2, by2, 76, 36};
            SDL_RenderCopy(ren, tex_balloon, nullptr, &br1);
            SDL_RenderCopy(ren, tex_balloon, nullptr, &br2);
        }
        if (show_planet && !on_menu && tex_planet[planet_kind % 3]) {
            SDL_Texture* pt = tex_planet[planet_kind % 3];
            int pw = 0, ph = 0;
            SDL_QueryTexture(pt, nullptr, nullptr, &pw, &ph);
            if (pw > 0 && ph > 0) {
                SDL_Rect pr{static_cast<int>(planet_x), static_cast<int>(planet_y), pw, ph};
                SDL_RenderCopy(ren, pt, nullptr, &pr);
            }
        }
        if (tex_cloud && !on_menu) {
            int cx1 = SCREEN_W - (static_cast<int>(bg_scroll * 0.14f) % (SCREEN_W + 320));
            int cx2 = SCREEN_W - (static_cast<int>(bg_scroll * 0.10f + 680) % (SCREEN_W + 320));
            SDL_Rect cr1{cx1, 86, 290, 84};
            SDL_Rect cr2{cx2, 148, 230, 66};
            SDL_RenderCopy(ren, tex_cloud, nullptr, &cr1);
            SDL_RenderCopy(ren, tex_cloud, nullptr, &cr2);
        }
        draw_scrolling_layer(ren, tex_layer_far,  bg_scroll * 0.25f, SCREEN_H - 460, 320);
        if (tex_boat && !on_menu && (current_level % 5) == 0) {
            int bx = SCREEN_W - (static_cast<int>(bg_scroll * 0.35f + 220) % (SCREEN_W + 300));
            SDL_Rect br{bx, SCREEN_H - 228, 208, 71};
            SDL_RenderCopy(ren, tex_boat, nullptr, &br);
        }
        if (tex_buoy && !on_menu && (current_level % 5) == 0) {
            int bux = SCREEN_W - (static_cast<int>(bg_scroll * 0.72f + 560) % (SCREEN_W + 260));
            int bob = static_cast<int>(std::sin(anim_timer * 0.5f) * 5.0f);
            SDL_Rect bur{bux, SCREEN_H - 188 + bob, 64, 90};
            SDL_RenderCopy(ren, tex_buoy, nullptr, &bur);
        }
        if (tex_dish && !on_menu && ((current_level % 5) == 1 || (current_level % 5) == 3)) {
            int dx = SCREEN_W - (static_cast<int>(bg_scroll * 0.45f + 380) % (SCREEN_W + 320));
            SDL_Rect dr{dx, SCREEN_H - 260, 96, 112};
            SDL_RenderCopy(ren, tex_dish, nullptr, &dr);
        }
        if (!on_menu && (current_level % 5) == 2) {
            int ef = static_cast<int>(anim_timer * 0.8f) % 5;
            if (tex_erupt[ef]) {
                int ex = SCREEN_W - (static_cast<int>(bg_scroll * 0.25f + 420) % (SCREEN_W + 360));
                SDL_Rect er{ex, SCREEN_H - 356, 220, 176};
                SDL_RenderCopy(ren, tex_erupt[ef], nullptr, &er);
            }
        }
        draw_scrolling_layer(ren, tex_layer_mid,  bg_scroll * 0.65f, SCREEN_H - 300, 220);
        draw_scrolling_layer(ren, tex_layer_near, bg_scroll * 1.15f, SCREEN_H - 120, 128);

        if (!on_menu && weather_mode > 0) {
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
            for (const auto& s : snow) {
                if (weather_mode == 1) {
                    SDL_SetRenderDrawColor(ren, 255, 255, 255, 215);
                    SDL_Rect sf{static_cast<int>(s.x), static_cast<int>(s.y), s.sz, s.sz};
                    SDL_RenderFillRect(ren, &sf);
                } else if (weather_mode == 2) {
                    SDL_SetRenderDrawColor(ren, 45, 35, 35, 200);
                    SDL_Rect sf{static_cast<int>(s.x), static_cast<int>(s.y), s.sz + 1, s.sz + 1};
                    SDL_RenderFillRect(ren, &sf);
                } else {
                    SDL_SetRenderDrawColor(ren, 175, 215, 255, 190);
                    SDL_RenderDrawLine(ren, static_cast<int>(s.x), static_cast<int>(s.y),
                                       static_cast<int>(s.x) - 6, static_cast<int>(s.y) + 16);
                }
            }
        }
        if (on_menu) {
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
            for (std::size_t i = 0; i < snow.size(); ++i) {
                const auto& s = snow[i];
                Uint8 alpha = (i % 3 == 0) ? 160 : 235;
                SDL_SetRenderDrawColor(ren, 255, 255, 255, alpha);
                SDL_Rect sf{static_cast<int>(s.x), static_cast<int>(s.y), s.sz, s.sz};
                SDL_RenderFillRect(ren, &sf);
            }
            // Twinkling static stars in night sky matching original PC title/ship-select
            for (int i = 0; i < 42; ++i) {
                int sx = (i * 197 + 43) % SCREEN_W;
                int sy = (i * 113 + 19) % (SCREEN_H - 210);
                bool blink = ((static_cast<int>(anim_timer * 0.45f) + i) % 5) != 0;
                if (blink) {
                    SDL_SetRenderDrawColor(ren, 255, 255, 245, 210);
                    int stz = (i % 4 == 0) ? 3 : 2;
                    SDL_Rect st{sx, sy, stz, stz};
                    SDL_RenderFillRect(ren, &st);
                }
            }
        }

        if (state == GameState::TITLE) {
            if (tex_logo) {
                int logo_bob = static_cast<int>(std::sin(anim_timer * 0.25f) * 8.0f);
                SDL_Rect lr{SCREEN_W / 2 - 260, 24 + logo_bob, 520, 260};
                SDL_RenderCopy(ren, tex_logo, nullptr, &lr);
            }

            const UiText diff_lbl = (difficulty == 0) ? Lang::DIFF_EASY :
                                    (difficulty == 1) ? Lang::DIFF_NORMAL : Lang::DIFF_HARD;
            const UiText mus_lbl  = music_on ? Lang::ON : Lang::OFF;

            const UiText pl_lbl = coop_mode ? Lang::P2_COOP : Lang::P1_ONLY;
            std::string items_th[6] = {
                Lang::MENU_START.th,
                std::string(Lang::MENU_PLAYERS.th) + ": " + pl_lbl.th,
                std::string(Lang::START_LEVEL.th) + ": " + std::to_string(start_level_pick + 1),
                std::string(Lang::MENU_DIFF.th) + ": " + diff_lbl.th,
                std::string(Lang::MENU_MUSIC.th) + ": " + mus_lbl.th,
                Lang::MENU_EXIT.th
            };
            std::string items_en[6] = {
                Lang::MENU_START.en,
                std::string(Lang::MENU_PLAYERS.en) + ": " + pl_lbl.en,
                std::string(Lang::START_LEVEL.en) + ": " + std::to_string(start_level_pick + 1),
                std::string(Lang::MENU_DIFF.en) + ": " + diff_lbl.en,
                std::string(Lang::MENU_MUSIC.en) + ": " + mus_lbl.en,
                Lang::MENU_EXIT.en
            };

            for (int i = 0; i < 6; ++i) {
                int y = 282 + i * 54;
                bool sel = (i == menu_cursor);
                if (sel) {
                    SDL_Rect bar{SCREEN_W / 2 - 360, y - 4, 720, 46};
                    if (tex_bar) {
                        SDL_RenderCopy(ren, tex_bar, nullptr, &bar);
                    } else {
                        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
                        SDL_SetRenderDrawColor(ren, 210, 215, 225, 95);
                        SDL_RenderFillRect(ren, &bar);
                    }
                }
                SDL_Color col = sel ? SDL_Color{255, 255, 255, 255} : SDL_Color{255, 175, 45, 255};
                if (th_font.loaded()) {
                    th_font.draw(ren, th_font.med, items_th[i], 0, y, col, true, SCREEN_W);
                } else if (clay_font.loaded()) {
                    clay_font.draw(ren, items_en[i], 0, y, 1.65f, col.r, col.g, col.b, true, SCREEN_W);
                } else {
                    draw_text_centered(ren, items_en[i], SCREEN_W, y + 6, 3, col.r, col.g, col.b);
                }
            }

            if (tex_citric) {
                SDL_Rect cr{36, SCREEN_H - 130, 120, 104};
                SDL_RenderCopy(ren, tex_citric, nullptr, &cr);
            }
            if (th_font.loaded()) {
                th_font.draw(ren, th_font.sm, std::string(Lang::HIGH_SCORE.th) + " " + format_score_padded(high_score),
                             0, SCREEN_H - 58, {255, 235, 110, 255}, true, SCREEN_W);
            } else {
                draw_text_centered(ren, std::string(Lang::HIGH_SCORE.en) + " " + format_score_padded(high_score),
                                   SCREEN_W, SCREEN_H - 48, 2, 255, 235, 110);
            }
            if (tex_idigicon) {
                SDL_Rect ir{SCREEN_W - 180, SCREEN_H - 96, 140, 58};
                SDL_RenderCopy(ren, tex_idigicon, nullptr, &ir);
            }
        } else if (state == GameState::LEVEL_SELECT) {
            SDL_SetRenderDrawColor(ren, 5, 6, 14, 255);
            SDL_RenderClear(ren);
            int map_w = 960, map_h = SCREEN_H;
            if (tex_levels_bg) {
                int tw = 0, th = 0;
                SDL_QueryTexture(tex_levels_bg, nullptr, nullptr, &tw, &th);
                if (tw > 0 && th > 0) {
                    map_w = static_cast<int>(static_cast<float>(tw) * (static_cast<float>(SCREEN_H) / static_cast<float>(th)));
                }
                SDL_Rect mr{(SCREEN_W - map_w) / 2, 0, map_w, map_h};
                SDL_RenderCopy(ren, tex_levels_bg, nullptr, &mr);
            }
            if (th_font.loaded()) {
                th_font.draw(ren, th_font.big, Lang::LEVEL_SELECT_TITLE.th, 0, 20, {255, 95, 70, 255}, true, SCREEN_W);
            } else if (clay_font.loaded()) {
                clay_font.draw(ren, "Select Starting Level", 0, 20, 1.95f, 255, 85, 60, true, SCREEN_W);
            } else {
                draw_text_centered(ren, Lang::LEVEL_SELECT_TITLE.en, SCREEN_W, 28, 4, 255, 95, 70);
            }
            // Normalized node coordinates mapped to the real levels1.png planet image
            const int ox = (SCREEN_W - map_w) / 2;
            const float nx[5] = { 0.249f, 0.232f, 0.590f, 0.783f, 0.502f };
            const float ny[5] = { 0.372f, 0.730f, 0.861f, 0.539f, 0.203f };
            int mx[5], my[5];
            for (int i = 0; i < 5; ++i) {
                mx[i] = ox + static_cast<int>(nx[i] * map_w);
                my[i] = static_cast<int>(ny[i] * map_h);
            }
            for (int i = 0; i < 5; ++i) {
                bool sel = (i == start_level_pick);
                int msz = sel ? 78 : 66;
                if (tex_marker) {
                    SDL_Rect msrc{0, sel ? 48 : 144, 48, 48};
                    SDL_Rect mdst{mx[i] - msz / 2, my[i] - msz / 2, msz, msz};
                    SDL_RenderCopy(ren, tex_marker, &msrc, &mdst);
                } else {
                    int rad = sel ? 34 : 26;
                    SDL_SetRenderDrawColor(ren, 18, 18, 22, 255);
                    draw_filled_circle(ren, mx[i], my[i], rad + 4);
                    SDL_SetRenderDrawColor(ren, sel ? 255 : 130, sel ? 235 : 135, sel ? 40 : 145, 255);
                    draw_filled_circle(ren, mx[i], my[i], rad);
                }
                std::string num = std::to_string(i + 1);
                if (clay_font.loaded()) {
                    clay_font.draw(ren, num, mx[i] - 13, my[i] - 19, 1.75f, sel ? 190 : 30, sel ? 25 : 30, sel ? 25 : 35);
                } else if (th_font.loaded()) {
                    th_font.draw(ren, th_font.med, num, mx[i] - 9, my[i] - 18, sel ? SDL_Color{180, 25, 25, 255} : SDL_Color{255, 255, 255, 255});
                } else {
                    draw_text(ren, num, mx[i] - 8, my[i] - 11, 3, sel ? 180 : 255, sel ? 25 : 255, sel ? 25 : 255);
                }
            }
            if (tex_player) {
                int bob = static_cast<int>(std::sin(anim_timer * 0.5f) * 6.0f);
                SDL_Rect src{120, 0, 60, 49};
                SDL_Rect dst{mx[start_level_pick] + 44, my[start_level_pick] - 34 + bob, 92, 75};
                SDL_RenderCopy(ren, tex_player, &src, &dst);
            }
            if (th_font.loaded()) {
                th_font.draw(ren, th_font.sm, Lang::LEVEL_SELECT_HINT.th, 0, SCREEN_H - 44, {255, 240, 190, 255}, true, SCREEN_W);
            } else {
                draw_text_centered(ren, Lang::LEVEL_SELECT_HINT.en, SCREEN_W, SCREEN_H - 36, 2, 255, 240, 190);
            }
        } else if (state == GameState::SHIP_SELECT) {
            if (th_font.loaded()) {
                th_font.draw(ren, th_font.big, Lang::SHIP_TITLE.th, 0, 26, {255, 95, 75, 255}, true, SCREEN_W);
            } else {
                draw_text_centered(ren, Lang::SHIP_TITLE.en, SCREEN_W, 34, 5, 255, 95, 75);
            }

            // A / W / P badges cleanly positioned above the 640x150 shiptypeN.png banner (no overlap)
            const int star_x[3] = { SCREEN_W / 2 - 300, SCREEN_W / 2, SCREEN_W / 2 + 300 };
            const char* badges[3] = { "A", "W", "P" };
            const SDL_Color bcols[3] = { {110, 145, 255, 255}, {255, 210, 60, 255}, {95, 225, 95, 255} };
            for (int k = 0; k < 3; ++k) {
                int bx = star_x[k];
                int by = 128;
                SDL_SetRenderDrawColor(ren, 20, 20, 30, 210);
                draw_filled_circle(ren, bx, by, 24);
                SDL_SetRenderDrawColor(ren, bcols[k].r, bcols[k].g, bcols[k].b, 255);
                draw_filled_circle(ren, bx, by, 20);
                if (clay_font.loaded()) clay_font.draw(ren, badges[k], bx - 11, by - 16, 1.4f, 30, 35, 50);
                else draw_text(ren, badges[k], bx - 7, by - 10, 3, 25, 30, 45);
            }

            // Real 640x150 Platypus 2 PC shiptype banner scaled cleanly with exact aspect ratio (930x218)
            if (tex_shiptype[selected_ship_type]) {
                SDL_Rect st{SCREEN_W / 2 - 465, 160, 930, 218};
                SDL_RenderCopy(ren, tex_shiptype[selected_ship_type], nullptr, &st);
            }

            if (th_font.loaded()) {
                th_font.draw(ren, th_font.med, Lang::SHIP_MODEL.th, 0, 390, {255, 100, 75, 255}, true, SCREEN_W);
            } else if (clay_font.loaded()) {
                clay_font.draw(ren, "F-27 \"Platypus\"", 0, 392, 1.6f, 255, 85, 65, true, SCREEN_W);
            } else {
                draw_text_centered(ren, Lang::SHIP_MODEL.en, SCREEN_W, 394, 3, 255, 100, 75);
            }

            for (int i = 0; i < 4; ++i) {
                int y = 446 + i * 54;
                bool sel = (i == selected_ship_type);
                if (sel) {
                    SDL_Rect bar{SCREEN_W / 2 - 360, y - 4, 720, 44};
                    if (tex_bar) {
                        SDL_RenderCopy(ren, tex_bar, nullptr, &bar);
                    } else {
                        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
                        SDL_SetRenderDrawColor(ren, 210, 215, 225, 95);
                        SDL_RenderFillRect(ren, &bar);
                    }
                }
                SDL_Color col = sel ? SDL_Color{255, 255, 255, 255} : SDL_Color{255, 175, 45, 255};
                std::string lbl_en = "TYPE-" + std::to_string(i + 1);
                if (th_font.loaded()) {
                    th_font.draw(ren, th_font.med, Lang::SHIP_TYPE[i].th, 0, y, col, true, SCREEN_W);
                } else if (clay_font.loaded()) {
                    clay_font.draw(ren, lbl_en, 0, y, 1.65f, col.r, col.g, col.b, true, SCREEN_W);
                } else {
                    draw_text_centered(ren, Lang::SHIP_TYPE[i].en, SCREEN_W, y + 6, 3, col.r, col.g, col.b);
                }
            }

            if (th_font.loaded()) {
                th_font.draw(ren, th_font.sm, Lang::SHIP_HINT.th, 0, SCREEN_H - 46, {255, 240, 190, 255}, true, SCREEN_W);
            } else {
                draw_text_centered(ren, Lang::SHIP_HINT.en, SCREEN_W, SCREEN_H - 38, 2, 255, 240, 190);
            }
        } else {
            // Exact _fp2player_draw (0x01afb8..0x01b098): flash white only if invuln > 0, (invuln % 4) >= 2, and no shield bubble
            int invuln_frames = static_cast<int>(invuln_timer * 60.0f);
            bool flash_white = (!shield_active) && (invuln_frames > 0) && ((invuln_frames % 4) >= 2);
            if (state == GameState::PLAYING && tex_player) {
                int fl = 14 + (static_cast<int>(anim_timer * 6.0f) % 14);
                SDL_SetRenderDrawColor(ren, 255, 210, 80, 220);
                SDL_Rect ex1{static_cast<int>(px) - fl, static_cast<int>(py) + 36, fl, 14};
                SDL_RenderFillRect(ren, &ex1);
                SDL_SetRenderDrawColor(ren, 255, 110, 30, 200);
                SDL_Rect ex2{static_cast<int>(px) - fl - 8, static_cast<int>(py) + 39, 10, 8};
                SDL_RenderFillRect(ren, &ex2);

                SDL_Rect src{player_tilt * 60, 0, 60, 49};
                SDL_Rect dst{static_cast<int>(px), static_cast<int>(py), 102, 83};
                SDL_Texture* ptex = (flash_white && tex_player_white) ? tex_player_white : tex_player;
                SDL_RenderCopy(ren, ptex, &src, &dst);

                if (shield_active && tex_bubble) {
                    // Exact _fp2player_draw (0x01b1aa..0x01b1c6): 7 - ((t >> 1) % 8)
                    int bframe = 7 - ((static_cast<int>(anim_timer * 30.0f)) % 8);
                    SDL_Rect bsrc{bframe * 64, 0, 64, 64};
                    SDL_Rect bdst{static_cast<int>(px) - 10, static_cast<int>(py) - 13, 122, 112};
                    SDL_SetTextureAlphaMod(tex_bubble, 205);
                    SDL_RenderCopy(ren, tex_bubble, &bsrc, &bdst);
                }
                if (muzzle_flash_timer > 0.0f) {
                    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
                    SDL_SetRenderDrawColor(ren, 255, 250, 190, 150);
                    SDL_Rect mf{static_cast<int>(px) + 96, static_cast<int>(py) + 33, 12, 8};
                    SDL_RenderFillRect(ren, &mf);
                }
            }
            if (coop_mode && state == GameState::PLAYING && tex_player2) {
                int fl2 = 12 + (static_cast<int>(anim_timer * 6.0f + 5.0f) % 12);
                SDL_SetRenderDrawColor(ren, 255, 195, 90, 210);
                SDL_Rect ex2a{static_cast<int>(p2x) - fl2, static_cast<int>(p2y) + 36, fl2, 12};
                SDL_RenderFillRect(ren, &ex2a);

                SDL_Rect src2{p2_tilt * 60, 0, 60, 49};
                SDL_Rect dst2{static_cast<int>(p2x), static_cast<int>(p2y), 102, 83};
                SDL_RenderCopy(ren, tex_player2, &src2, &dst2);
                draw_text(ren, "P1", static_cast<int>(px) + 34, static_cast<int>(py) - 20, 2, 255, 220, 80);
                draw_text(ren, "P2", static_cast<int>(p2x) + 34, static_cast<int>(p2y) - 20, 2, 255, 130, 170);
            }

            for (const auto& b : bullets) {
                if (!b.active) continue;
                if (b.from_enemy) {
                    int ef = static_cast<int>(anim_timer) % 16;
                    SDL_Rect src{ef * 15, 0, 15, 12};
                    SDL_Rect dst{static_cast<int>(b.x), static_cast<int>(b.y), 24, 19};
                    if (tex_enemy_bullet) SDL_RenderCopy(ren, tex_enemy_bullet, &src, &dst);
                } else {
                    int frame_y = 16; // straight blue
                    if (b.vy < -30.0f) frame_y = 48;      // gold angled up (spread)
                    else if (b.vy > 30.0f) frame_y = 80;  // gold angled down (spread)
                    else if (weapon_mode == 1) frame_y = 64; // gold straight
                    SDL_Rect src{0, frame_y, 37, 16};
                    int bw = (b.dmg >= 3) ? 72 : 52;
                    int bh = (b.dmg >= 3) ? 30 : 22;
                    SDL_Rect dst{static_cast<int>(b.x), static_cast<int>(b.y), bw, bh};
                    if (b.piercing) {
                        // Green crescent energy wave matching PC screenshot image_cedf64.png
                        int cx = static_cast<int>(b.x) - 10;
                        int cy = static_cast<int>(b.y) + 10;
                        SDL_SetRenderDrawColor(ren, 110, 255, 85, 240);
                        draw_circle_outline(ren, cx, cy, 46, 4);
                        SDL_SetRenderDrawColor(ren, 235, 255, 195, 245);
                        draw_circle_outline(ren, cx + 2, cy, 44, 2);
                    } else if (b.dmg >= 3 && tex_laser) {
                        SDL_Rect lsrc{0, 0, 64, 32}; SDL_RenderCopy(ren, tex_laser, &lsrc, &dst);
                    } else if (tex_bullet) {
                        SDL_RenderCopy(ren, tex_bullet, &src, &dst);
                    }
                }
            }

            for (const auto& pu : powerups) {
                if (!pu.active) continue;
                SDL_Rect dst{static_cast<int>(pu.x), static_cast<int>(pu.y), 48, 58};
                if (tex_crate) SDL_RenderCopy(ren, tex_crate, nullptr, &dst);
            }

            for (const auto& en : enemies) {
                if (!en.active) continue;
                SDL_Rect src{0, 0, 60, 35};
                SDL_Rect dst{static_cast<int>(en.x), static_cast<int>(en.y), 96, 56};
                if (en.kind == 0 || en.kind == 3 || en.kind == 4) {
                    int f = static_cast<int>(anim_timer * 0.7f + en.phase) % 5;
                    src = {f * 60, 0, 60, 35};
                    if (en.kind == 4) dst = {static_cast<int>(en.x), static_cast<int>(en.y), 104, 62};
                } else if (en.kind == 1) {
                    int f = static_cast<int>(anim_timer * 0.8f + en.phase) % 2;
                    src = {f * 65, 0, 65, 35};
                } else if (en.kind == 2) {
                    int f = static_cast<int>(anim_timer * 0.6f + en.phase) % 3;
                    src = {f * 106, 0, 106, 103};
                    dst = {static_cast<int>(en.x), static_cast<int>(en.y), 112, 108};
                } else if (en.kind == 5) {
                    src = {0, 0, 50, 60};
                    dst = {static_cast<int>(en.x), static_cast<int>(en.y), 58, 70};
                } else if (en.kind == 6) {
                    int f = static_cast<int>(anim_timer * 0.6f + en.phase) % 2;
                    src = {f * 96, 0, 96, 82};
                    dst = {static_cast<int>(en.x), static_cast<int>(en.y), 92, 78};
                } else {
                    int f = static_cast<int>(anim_timer * 0.7f + en.phase) % 4;
                    src = {f * 64, 0, 64, 60};
                    dst = {static_cast<int>(en.x), static_cast<int>(en.y), 78, 72};
                }
                if (tex_enemy[en.kind]) {
                    if (en.hit_flash > 0.0f) SDL_SetTextureColorMod(tex_enemy[en.kind], 255, 180, 180);
                    else SDL_SetTextureColorMod(tex_enemy[en.kind], 255, 255, 255);
                    SDL_RenderCopy(ren, tex_enemy[en.kind], &src, &dst);
                    if (en.max_hp >= 2 && en.hp < en.max_hp) {
                        int bw = dst.w - 16;
                        int fw = static_cast<int>(static_cast<float>(en.hp) / static_cast<float>(en.max_hp) * bw);
                        SDL_SetRenderDrawColor(ren, 30, 15, 15, 200);
                        SDL_Rect hbg{dst.x + 8, dst.y - 8, bw, 5};
                        SDL_RenderFillRect(ren, &hbg);
                        SDL_SetRenderDrawColor(ren, 255, 85, 85, 255);
                        SDL_Rect hfg{dst.x + 8, dst.y - 8, std::max(0, fw), 5};
                        SDL_RenderFillRect(ren, &hfg);
                    }
                }
            }

            if (boss.active) {
                SDL_Texture* bt = tex_boss[current_level % 5] ? tex_boss[current_level % 5] : tex_boss[0];
                int bw = 260, bh = 280;
                if (bt) {
                    int tw = 0, th = 0;
                    SDL_QueryTexture(bt, nullptr, nullptr, &tw, &th);
                    if (tw > 0 && th > 0) {
                        float sc = std::min(280.0f / tw, 310.0f / th);
                        bw = static_cast<int>(tw * sc);
                        bh = static_cast<int>(th * sc);
                    }
                    int bl = current_level % 5;
                    if (bl == 1 && tex_boss2_body && tex_boss2_tail) {
                        SDL_Rect tail_dst{static_cast<int>(boss.x + bw * 0.7f), static_cast<int>(boss.y + bh * 0.25f), static_cast<int>(bw * 0.7f), static_cast<int>(bh * 0.55f)};
                        SDL_Rect body_dst{static_cast<int>(boss.x + bw * 0.4f), static_cast<int>(boss.y + bh * 0.15f), static_cast<int>(bw * 0.55f), static_cast<int>(bh * 0.7f)};
                        SDL_RenderCopy(ren, tex_boss2_tail, nullptr, &tail_dst);
                        SDL_RenderCopy(ren, tex_boss2_body, nullptr, &body_dst);
                    } else if (bl == 2 && tex_boss3_base) {
                        SDL_Rect base_dst{static_cast<int>(boss.x + 12), static_cast<int>(boss.y + 18), bw, bh};
                        SDL_RenderCopy(ren, tex_boss3_base, nullptr, &base_dst);
                    } else if (bl == 3 && tex_boss4_bln) {
                        SDL_Rect bln_dst{static_cast<int>(boss.x + 10), static_cast<int>(boss.y - bh * 0.65f), bw, bh};
                        SDL_RenderCopy(ren, tex_boss4_bln, nullptr, &bln_dst);
                    } else if (bl == 4 && tex_boss5_body && tex_boss5_tail) {
                        SDL_Rect t5{static_cast<int>(boss.x + bw * 0.85f), static_cast<int>(boss.y + 20), bw, bh};
                        SDL_Rect b5{static_cast<int>(boss.x + bw * 0.55f), static_cast<int>(boss.y + bh * 0.35f), bw, bh / 3};
                        SDL_RenderCopy(ren, tex_boss5_tail, nullptr, &t5);
                        SDL_RenderCopy(ren, tex_boss5_body, nullptr, &b5);
                        if (boss.hit_flash > 0.0f && tex_boss5_hurt) bt = tex_boss5_hurt;
                    }
                    if (boss.hit_flash > 0.0f) SDL_SetTextureColorMod(bt, 255, 160, 160);
                    else SDL_SetTextureColorMod(bt, 255, 255, 255);
                    SDL_Rect dst{static_cast<int>(boss.x), static_cast<int>(boss.y), bw, bh};
                    SDL_RenderCopy(ren, bt, nullptr, &dst);
                }
                int bar_w = 420;
                int fill_w = static_cast<int>(static_cast<float>(boss.hp) / static_cast<float>(boss.max_hp) * bar_w);
                SDL_SetRenderDrawColor(ren, 40, 20, 20, 200);
                SDL_Rect bg_bar{SCREEN_W / 2 - bar_w / 2, 82, bar_w, 16};
                SDL_RenderFillRect(ren, &bg_bar);
                SDL_SetRenderDrawColor(ren, 255, 70, 70, 255);
                SDL_Rect fg_bar{SCREEN_W / 2 - bar_w / 2, 82, fill_w, 16};
                SDL_RenderFillRect(ren, &fg_bar);
                if (th_font.loaded()) {
                    th_font.draw(ren, th_font.sm, Lang::BOSS.th, 0, 56, {255,110,110,255}, true, SCREEN_W);
                } else {
                    draw_text_centered(ren, Lang::BOSS.en, SCREEN_W, 60, 2, 255, 110, 110);
                }
            }

            // Real PC clay explosion animation (explosion_big1..6.bmp)
            for (const auto& ex : explosions) {
                int idx = std::min(5, static_cast<int>((ex.timer / ex.dur) * 6.0f));
                if (tex_exp[idx]) {
                    int s = static_cast<int>(ex.size);
                    SDL_Rect edst{static_cast<int>(ex.x - s * 0.5f), static_cast<int>(ex.y - s * 0.5f), s, s};
                    SDL_RenderCopy(ren, tex_exp[idx], nullptr, &edst);
                }
            }

            // White spiky impact sparks matching PC screenshot image_cedf64.png
            for (const auto& sp : sparks) {
                int sx = static_cast<int>(sp.x), sy = static_cast<int>(sp.y);
                int r = static_cast<int>(10 + (sp.life / 0.14f) * 14);
                SDL_SetRenderDrawColor(ren, 255, 255, 255, 245);
                SDL_RenderDrawLine(ren, sx - r, sy, sx + r, sy);
                SDL_RenderDrawLine(ren, sx, sy - r, sx, sy + r);
                SDL_RenderDrawLine(ren, sx - r * 7 / 10, sy - r * 7 / 10, sx + r * 7 / 10, sy + r * 7 / 10);
                SDL_RenderDrawLine(ren, sx - r * 7 / 10, sy + r * 7 / 10, sx + r * 7 / 10, sy - r * 7 / 10);
            }

            for (const auto& d : debris) {
                if (!d.active) continue;
                SDL_Texture* dt_tex = tex_debris[d.tex_idx % 4];
                if (dt_tex) {
                    Uint8 alpha = static_cast<Uint8>(255.0f * (d.life / d.max_life));
                    SDL_SetTextureAlphaMod(dt_tex, alpha);
                    SDL_Rect dst{static_cast<int>(d.x - 24), static_cast<int>(d.y - 12), 48, 25};
                    SDL_RenderCopyEx(ren, dt_tex, nullptr, &dst, d.angle, nullptr, SDL_FLIP_NONE);
                }
            }

            if (boss_warning_timer > 0.0f && state == GameState::PLAYING && ((SDL_GetTicks() / 160) % 2 == 0)) {
                SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(ren, 210, 30, 30, 150);
                SDL_Rect wb{0, SCREEN_H / 2 - 42, SCREEN_W, 84};
                SDL_RenderFillRect(ren, &wb);
                if (th_font.loaded()) th_font.draw(ren, th_font.big, "คำเตือน! บอสกำลังมา", 0, SCREEN_H / 2 - 30, {255, 255, 140, 255}, true, SCREEN_W);
                else draw_text_centered(ren, "WARNING! BOSS APPROACHING", SCREEN_W, SCREEN_H / 2 - 16, 4, 255, 255, 140);
            }

            if (banner_timer > 0.0f && state == GameState::PLAYING) {
                if (th_font.loaded()) th_font.draw(ren, th_font.med, banner_text, 0, 118, {255, 245, 130, 255}, true, SCREEN_W);
                else draw_text_centered(ren, banner_text, SCREEN_W, 122, 3, 255, 245, 130);
            }

            for (const auto& fp : popups) {
                if (!fp.active) continue;
                if (th_font.loaded()) th_font.draw(ren, th_font.sm, fp.text, static_cast<int>(fp.x), static_cast<int>(fp.y), fp.color);
                else draw_text(ren, fp.text, static_cast<int>(fp.x), static_cast<int>(fp.y), 2, fp.color.r, fp.color.g, fp.color.b);
            }

            if (clay_font.loaded()) {
                // Exact PC top HUD: P1 score (orange-yellow left), P2 score (red center when coop)
                clay_font.draw(ren, format_score_padded(score), 44, 16, 1.85f, 255, 180, 40);
                if (coop_mode) {
                    clay_font.draw(ren, format_score_padded(p2_score), 0, 16, 1.85f, 255, 70, 55, true, SCREEN_W);
                }
                if (level_elapsed < 10.0f) {
                    clay_font.draw(ren, format_timer(level_elapsed), 0, 118, 1.55f, 255, 255, 255, true, SCREEN_W);
                }
                if (combo_count >= 3) {
                    int mult = std::min(4, 1 + (combo_count / 3));
                    clay_font.draw(ren, "x" + std::to_string(mult), SCREEN_W - 110, 56, 1.35f, 255, 195, 65);
                }
                if (weapon_timer > 0.0f) {
                    int pw = std::min(140, static_cast<int>((weapon_timer / (2969.0f / 60.0f)) * 140.0f));
                    SDL_SetRenderDrawColor(ren, 20, 20, 30, 180);
                    SDL_Rect pbg{360, 56, 140, 8};
                    SDL_RenderFillRect(ren, &pbg);
                    SDL_SetRenderDrawColor(ren, 120, 240, 255, 255);
                    SDL_Rect pfg{360, 56, pw, 8};
                    SDL_RenderFillRect(ren, &pfg);
                }
            } else if (th_font.loaded()) {
                th_font.draw(ren, th_font.med, std::string(Lang::SCORE.th) + " " + format_score_padded(score),
                             36, 18, {255, 210, 60, 255});
                th_font.draw(ren, th_font.med, format_timer(level_elapsed), 0, 18, {255, 255, 255, 255}, true, SCREEN_W);
                th_font.draw(ren, th_font.med, std::string(Lang::LEVEL.th) + " " + std::to_string(current_level + 1),
                             SCREEN_W - 140, 18, {255, 255, 255, 255});
                if (weapon_mode == 1) th_font.draw(ren, th_font.med, Lang::THREE_WAY.th, 360, 20, {255, 180, 60, 255});
                else if (weapon_mode == 2) th_font.draw(ren, th_font.med, Lang::RAPID.th, 360, 20, {90, 240, 255, 255});
                else if (weapon_mode == 3) th_font.draw(ren, th_font.med, Lang::HEAVY.th, 360, 20, {150, 255, 120, 255});
                if (combo_count >= 3) {
                    int mult = std::min(4, 1 + (combo_count / 3));
                    th_font.draw(ren, th_font.med, "คอมโบ x" + std::to_string(mult), SCREEN_W - 220, 62, {255, 190, 60, 255});
                }
                if (weapon_timer > 0.0f) {
                    int pw = std::min(140, static_cast<int>((weapon_timer / (2969.0f / 60.0f)) * 140.0f));
                    SDL_SetRenderDrawColor(ren, 20, 20, 30, 180);
                    SDL_Rect pbg{360, 56, 140, 8};
                    SDL_RenderFillRect(ren, &pbg);
                    SDL_SetRenderDrawColor(ren, 120, 240, 255, 255);
                    SDL_Rect pfg{360, 56, pw, 8};
                    SDL_RenderFillRect(ren, &pfg);
                }
            } else {
                draw_text(ren, format_score_padded(score), 36, 22, 4, 255, 195, 50);
                draw_text_centered(ren, format_timer(level_elapsed), SCREEN_W, 24, 4, 255, 255, 255);
                draw_text(ren, "LV:" + std::to_string(current_level + 1), SCREEN_W - 140, 24, 4, 255, 255, 255);
            }

            if (!boss.active && state == GameState::PLAYING && !clay_font.loaded()) {
                int target_s = std::max(1, next_boss_score);
                int prev_s = std::max(0, next_boss_score - 2500);
                float prog = std::clamp(static_cast<float>(score - prev_s) / static_cast<float>(target_s - prev_s), 0.0f, 1.0f);
                SDL_SetRenderDrawColor(ren, 20, 20, 35, 190);
                SDL_Rect sbg{SCREEN_W - 220, SCREEN_H - 36, 184, 12};
                SDL_RenderFillRect(ren, &sbg);
                SDL_SetRenderDrawColor(ren, 255, 205, 65, 255);
                SDL_Rect sfg{SCREEN_W - 220, SCREEN_H - 36, static_cast<int>(184 * prog), 12};
                SDL_RenderFillRect(ren, &sfg);
                if (th_font.loaded()) th_font.draw(ren, th_font.sm, Lang::BOSS_PROGRESS.th, SCREEN_W - 220, SCREEN_H - 64, {255, 235, 160, 255});
                else draw_text(ren, Lang::BOSS_PROGRESS.en, SCREEN_W - 220, SCREEN_H - 54, 2, 255, 235, 160);
            }

            // Slot 1: P1 hearts + orange ship icon + xLives + weapon type / timer
            for (int i = 0; i < lives; ++i) {
                SDL_Rect hr{46 + i * 44, SCREEN_H - 102, 34, 34};
                if (tex_heart) SDL_RenderCopy(ren, tex_heart, nullptr, &hr);
            }
            if (tex_player) {
                SDL_Rect sicon_src{120, 0, 60, 49};
                SDL_Rect sicon_dst{44, SCREEN_H - 60, 58, 46};
                SDL_RenderCopy(ren, tex_player, &sicon_src, &sicon_dst);
            }
            if (clay_font.loaded()) {
                clay_font.draw(ren, "x" + std::to_string(lives), 110, SCREEN_H - 52, 1.55f, 255, 195, 50);
                if (weapon_timer > 0.0f) {
                    clay_font.draw(ren, std::to_string(static_cast<int>(weapon_timer) + 1), 192, SCREEN_H - 52, 1.55f, 255, 75, 55);
                } else {
                    clay_font.draw(ren, "T" + std::to_string(selected_ship_type + 1), 192, SCREEN_H - 52, 1.45f, 240, 245, 255);
                }
            } else {
                draw_text(ren, "x" + std::to_string(lives) + "  T" + std::to_string(weapon_mode + 1), 110, SCREEN_H - 46, 3, 255, 220, 80);
            }

            // Slot 2: P2 (hearts + red ship when coop, else red "Press FIRE to Join")
            if (coop_mode) {
                for (int i = 0; i < p2_lives; ++i) {
                    SDL_Rect hr2{SCREEN_W / 2 - 140 + i * 44, SCREEN_H - 102, 34, 34};
                    if (tex_heart) SDL_RenderCopy(ren, tex_heart, nullptr, &hr2);
                }
                if (tex_player2) {
                    SDL_Rect s2_src{120, 0, 60, 49};
                    SDL_Rect s2_dst{SCREEN_W / 2 - 142, SCREEN_H - 60, 58, 46};
                    SDL_RenderCopy(ren, tex_player2, &s2_src, &s2_dst);
                }
                if (clay_font.loaded()) {
                    clay_font.draw(ren, "x" + std::to_string(p2_lives), SCREEN_W / 2 - 76, SCREEN_H - 52, 1.55f, 255, 85, 60);
                    clay_font.draw(ren, "T" + std::to_string(selected_ship_type + 1), SCREEN_W / 2 + 8, SCREEN_H - 52, 1.45f, 240, 245, 255);
                }
            } else if (state == GameState::PLAYING) {
                if (th_font.loaded()) {
                    th_font.draw(ren, th_font.sm, "ต่อจอย Pro", SCREEN_W / 2 - 65, SCREEN_H - 84, {255, 85, 65, 240});
                    th_font.draw(ren, th_font.sm, "เพื่อร่วมเล่น", SCREEN_W / 2 - 68, SCREEN_H - 54, {255, 85, 65, 240});
                } else if (clay_font.loaded()) {
                    clay_font.draw(ren, "Press FIRE", SCREEN_W / 2 - 90, SCREEN_H - 86, 1.35f, 255, 80, 60);
                    clay_font.draw(ren, "to Join", SCREEN_W / 2 - 64, SCREEN_H - 50, 1.35f, 255, 80, 60);
                } else {
                    draw_text_centered(ren, Lang::PRESS_FIRE_JOIN.en, SCREEN_W, SCREEN_H - 36, 2, 255, 115, 95);
                }
            }

            // Slot 3: P3 green join slot matching PC layout
            if (state == GameState::PLAYING) {
                if (th_font.loaded()) {
                    th_font.draw(ren, th_font.sm, "กดปุ่มเพื่อร่วมเล่น", SCREEN_W - 260, SCREEN_H - 68, {115, 240, 95, 240});
                } else if (clay_font.loaded()) {
                    clay_font.draw(ren, "Press FIRE", SCREEN_W - 285, SCREEN_H - 86, 1.35f, 115, 240, 95);
                    clay_font.draw(ren, "to Join", SCREEN_W - 245, SCREEN_H - 50, 1.35f, 115, 240, 95);
                }
            }

            if (state == GameState::PAUSED) {
                SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(ren, 10, 14, 28, 175);
                SDL_Rect dim{0, 0, SCREEN_W, SCREEN_H};
                SDL_RenderFillRect(ren, &dim);
                if (th_font.loaded()) {
                    th_font.draw(ren, th_font.big, Lang::PAUSED.th, 0, 170, {255, 225, 90, 255}, true, SCREEN_W);
                } else {
                    draw_text_centered(ren, Lang::PAUSED.en, SCREEN_W, 180, 6, 255, 225, 90);
                }
                const UiText af_lbl = auto_fire ? Lang::ON : Lang::OFF;
                std::string p_th[4] = { Lang::PAUSE_RESUME.th, std::string(Lang::MENU_AUTO_FIRE.th) + ": " + af_lbl.th, Lang::PAUSE_RESTART.th, Lang::PAUSE_MENU.th };
                std::string p_en[4] = { Lang::PAUSE_RESUME.en, std::string(Lang::MENU_AUTO_FIRE.en) + ": " + af_lbl.en, Lang::PAUSE_RESTART.en, Lang::PAUSE_MENU.en };
                for (int i = 0; i < 4; ++i) {
                    int y = 285 + i * 64;
                    if (i == pause_cursor) {
                        SDL_SetRenderDrawColor(ren, 255, 255, 255, 95);
                        SDL_Rect bar{SCREEN_W / 2 - 240, y - 6, 480, 48};
                        SDL_RenderFillRect(ren, &bar);
                    }
                    SDL_Color col = (i == pause_cursor) ? SDL_Color{255,255,255,255} : SDL_Color{255,195,55,255};
                    if (th_font.loaded()) th_font.draw(ren, th_font.med, p_th[i], 0, y, col, true, SCREEN_W);
                    else draw_text_centered(ren, p_en[i], SCREEN_W, y + 6, 3, col.r, col.g, col.b);
                }
            }
            if (state == GameState::STAGE_CLEAR) {
                SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(ren, 12, 18, 34, 180);
                SDL_Rect dim{0, 0, SCREEN_W, SCREEN_H};
                SDL_RenderFillRect(ren, &dim);
                int pct = (stage_spawned > 0) ? std::min(100, (stage_killed * 100) / stage_spawned) : 100;
                if (th_font.loaded()) {
                    th_font.draw(ren, th_font.big, "สรุปผลด่าน " + std::to_string(current_level + 1), 0, 170, {255, 195, 60, 255}, true, SCREEN_W);
                    th_font.draw(ren, th_font.med, "กำจัดศัตรูได้: " + std::to_string(pct) + "%", 0, 280, {255, 255, 255, 255}, true, SCREEN_W);
                    th_font.draw(ren, th_font.med, "คะแนนรวม: " + format_score_padded(score), 0, 340, {255, 235, 110, 255}, true, SCREEN_W);
                    th_font.draw(ren, th_font.med, "โบนัสผ่านด่าน: +" + std::to_string(stage_bonus) + " (+1 ชีวิต)", 0, 400, {120, 255, 140, 255}, true, SCREEN_W);
                    th_font.draw(ren, th_font.sm, "กด A เพื่อไปด่าน " + std::to_string(current_level + 2), 0, 495, {255, 240, 190, 255}, true, SCREEN_W);
                } else if (clay_font.loaded()) {
                    clay_font.draw(ren, "EVALUATION", 0, 180, 1.9f, 255, 195, 60, true, SCREEN_W);
                    clay_font.draw(ren, "TARGETS: " + std::to_string(pct) + "%", 0, 290, 1.6f, 255, 255, 255, true, SCREEN_W);
                    clay_font.draw(ren, format_score_padded(score), 0, 360, 1.6f, 255, 235, 110, true, SCREEN_W);
                }
            }
            if (state == GameState::VICTORY) {
                SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(ren, 12, 22, 48, 175);
                SDL_Rect dim{0, 0, SCREEN_W, SCREEN_H};
                SDL_RenderFillRect(ren, &dim);
                if (th_font.loaded()) {
                    th_font.draw(ren, th_font.big, Lang::VICTORY.th, 0, SCREEN_H / 2 - 90, {120,255,140,255}, true, SCREEN_W);
                    th_font.draw(ren, th_font.med, std::string(Lang::SCORE.th) + " " + format_score_padded(score),
                                 0, SCREEN_H / 2 - 4, {255,230,90,255}, true, SCREEN_W);
                    th_font.draw(ren, th_font.med, std::string(Lang::HIGH_SCORE.th) + " " + format_score_padded(high_score),
                                 0, SCREEN_H / 2 + 44, {160,235,255,255}, true, SCREEN_W);
                    if ((SDL_GetTicks() / 500) % 2 == 0) {
                        th_font.draw(ren, th_font.med, Lang::VICTORY_HINT.th, 0, SCREEN_H / 2 + 110, {255,255,255,255}, true, SCREEN_W);
                    }
                } else {
                    draw_text_centered(ren, Lang::VICTORY.en, SCREEN_W, SCREEN_H / 2 - 70, 7, 120, 255, 140);
                    draw_text_centered(ren, format_score_padded(score), SCREEN_W, SCREEN_H / 2 + 16, 4, 255, 230, 90);
                    if ((SDL_GetTicks() / 500) % 2 == 0) {
                        draw_text_centered(ren, Lang::VICTORY_HINT.en, SCREEN_W, SCREEN_H / 2 + 90, 3, 255, 255, 255);
                    }
                }
            }
            if (state == GameState::GAME_OVER) {
                if (th_font.loaded()) {
                    th_font.draw(ren, th_font.big, Lang::GAME_OVER.th, 0, SCREEN_H / 2 - 70, {255,70,70,255}, true, SCREEN_W);
                    th_font.draw(ren, th_font.med, std::string(Lang::SCORE.th) + " " + format_score_padded(score),
                                 0, SCREEN_H / 2 + 12, {255,230,90,255}, true, SCREEN_W);
                    if ((SDL_GetTicks() / 500) % 2 == 0) {
                        th_font.draw(ren, th_font.med, Lang::RETRY.th, 0, SCREEN_H / 2 + 80, {255,255,255,255}, true, SCREEN_W);
                    }
                } else {
                    draw_text_centered(ren, Lang::GAME_OVER.en, SCREEN_W, SCREEN_H / 2 - 60, 7, 255, 70, 70);
                    draw_text_centered(ren, format_score_padded(score), SCREEN_W, SCREEN_H / 2 + 20, 4, 255, 230, 90);
                    if ((SDL_GetTicks() / 500) % 2 == 0) {
                        draw_text_centered(ren, Lang::RETRY.en, SCREEN_W, SCREEN_H / 2 + 90, 3, 255, 255, 255);
                    }
                }
            }
        }

        if (screen_flash > 0.0f) {
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
            Uint8 fa = static_cast<Uint8>(std::min(220.0f, screen_flash * 620.0f));
            SDL_SetRenderDrawColor(ren, 255, 255, 240, fa);
            SDL_Rect fr{0, 0, SCREEN_W, SCREEN_H};
            SDL_RenderFillRect(ren, &fr);
        }
        SDL_RenderSetViewport(ren, nullptr);
        SDL_RenderPresent(ren);
    }

    clay_font.close();
    th_font.close();
    if (bgm_title) Mix_FreeMusic(bgm_title);
    if (bgm_levelselect) Mix_FreeMusic(bgm_levelselect);
    if (bgm_shipselect) Mix_FreeMusic(bgm_shipselect);
    if (bgm_highscore) Mix_FreeMusic(bgm_highscore);
    for (int i = 0; i < 5; ++i) if (bgm_levels[i]) Mix_FreeMusic(bgm_levels[i]);
    if (sfx_move) Mix_FreeChunk(sfx_move);
    if (sfx_select) Mix_FreeChunk(sfx_select);
    if (sfx_bullet) Mix_FreeChunk(sfx_bullet);
    if (sfx_enemy_bullet) Mix_FreeChunk(sfx_enemy_bullet);
    if (sfx_powerup) Mix_FreeChunk(sfx_powerup);
    if (sfx_3way) Mix_FreeChunk(sfx_3way);
    if (sfx_rapid) Mix_FreeChunk(sfx_rapid);
    if (sfx_pulse) Mix_FreeChunk(sfx_pulse);
    if (sfx_1up) Mix_FreeChunk(sfx_1up);
    for (int i = 0; i < 6; ++i) if (sfx_expl[i]) Mix_FreeChunk(sfx_expl[i]);
    if (sfx_enemylaser) Mix_FreeChunk(sfx_enemylaser);
    if (sfx_enemymissile) Mix_FreeChunk(sfx_enemymissile);

    if (tex_layer_far)  SDL_DestroyTexture(tex_layer_far);
    if (tex_layer_mid)  SDL_DestroyTexture(tex_layer_mid);
    if (tex_layer_near) SDL_DestroyTexture(tex_layer_near);
    if (tex_logo)       SDL_DestroyTexture(tex_logo);
    if (tex_levels_bg)  SDL_DestroyTexture(tex_levels_bg);
    if (tex_citric)     SDL_DestroyTexture(tex_citric);
    if (tex_idigicon)   SDL_DestroyTexture(tex_idigicon);
    if (tex_heart)      SDL_DestroyTexture(tex_heart);
    if (tex_crate)      SDL_DestroyTexture(tex_crate);
    for (int i = 0; i < 4; ++i) if (tex_shiptype[i]) SDL_DestroyTexture(tex_shiptype[i]);
    if (tex_player)       SDL_DestroyTexture(tex_player);
    if (tex_player_white) SDL_DestroyTexture(tex_player_white);
    if (tex_bar)          SDL_DestroyTexture(tex_bar);
    if (tex_marker)       SDL_DestroyTexture(tex_marker);
    if (tex_player2)    SDL_DestroyTexture(tex_player2);
    if (tex_bullet)       SDL_DestroyTexture(tex_bullet);
    if (tex_enemy_bullet) SDL_DestroyTexture(tex_enemy_bullet);
    if (tex_balloon) SDL_DestroyTexture(tex_balloon);
    if (tex_boat)    SDL_DestroyTexture(tex_boat);
    if (tex_buoy)    SDL_DestroyTexture(tex_buoy);
    if (tex_dish)    SDL_DestroyTexture(tex_dish);
    if (tex_cloud)   SDL_DestroyTexture(tex_cloud);
    for (int i = 0; i < 3; ++i) if (tex_planet[i]) SDL_DestroyTexture(tex_planet[i]);
    for (int i = 0; i < 5; ++i) if (tex_erupt[i]) SDL_DestroyTexture(tex_erupt[i]);
    if (tex_bubble) SDL_DestroyTexture(tex_bubble);
    if (tex_laser) SDL_DestroyTexture(tex_laser);
    for (int i = 0; i < 6; ++i) if (tex_exp[i]) SDL_DestroyTexture(tex_exp[i]);
    for (int i = 0; i < 8; ++i) if (tex_enemy[i]) SDL_DestroyTexture(tex_enemy[i]);
    for (int i = 0; i < 5; ++i) if (tex_boss[i]) SDL_DestroyTexture(tex_boss[i]);
    if (tex_boss2_body) SDL_DestroyTexture(tex_boss2_body);
    if (tex_boss2_tail) SDL_DestroyTexture(tex_boss2_tail);
    if (tex_boss3_base) SDL_DestroyTexture(tex_boss3_base);
    if (tex_boss4_bln)  SDL_DestroyTexture(tex_boss4_bln);
    if (tex_boss5_hurt) SDL_DestroyTexture(tex_boss5_hurt);
    if (tex_boss5_body) SDL_DestroyTexture(tex_boss5_body);
    if (tex_boss5_tail) SDL_DestroyTexture(tex_boss5_tail);
    for (int i = 0; i < 4; ++i) if (tex_debris[i]) SDL_DestroyTexture(tex_debris[i]);

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    Mix_CloseAudio();
    TTF_Quit();
    IMG_Quit();
    SDL_Quit();

#ifdef __WIIU__
    VPADStopMotor(VPAD_CHAN_0);
    WPADShutdown();
    WHBProcShutdown();
#endif
    return 0;
}
