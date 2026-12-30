// Platypus 2 - Native Clean-Room Engine v0.5 (PC + Wii U SDL2)
// Real assets: multi-path auto-detect, BMP auto-colorkey (handles 248,248,248 & 0,0,0),
// animated sprite sheets, hit-flash, varied enemy flight patterns, additive explosions,
// parallax layers with planet wrap, level1..5.dat timeline runner, OGG/WAV SFX fallback,
// L/R edge-detection, player-enemy body collision, and missing-asset HUD indicator.

#include "level_loader.hpp"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_mixer.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#ifdef __WIIU__
#include <whb/proc.h>
#endif

static constexpr int LOGIC_W = 640;
static constexpr int LOGIC_H = 480;

enum class GameState { Title, Playing, Paused, GameOver };

static bool file_exists(const std::string& path) {
    std::ifstream ifs(path, std::ios::binary);
    return ifs.good();
}

static std::string detect_asset_root() {
#ifdef __WIIU__
    const char* candidates[] = {
        "fs:/vol/external01/wiiu/apps/Platypus2/assets/",
        "fs:/vol/external01/wiiu/apps/Platypus2/assets/Platypus.2/",
        "fs:/vol/external01/wiiu/apps/Platypus2/",
        "assets/"
    };
#else
    const char* candidates[] = {
        "assets/",
        "assets/Platypus.2/",
        "Platypus.2/"
    };
#endif
    for (const char* c : candidates) {
        std::string root = c;
        if (file_exists(root + "data/gfx/sky.bmp") ||
            file_exists(root + "data/levels/level1.dat")) {
            return root;
        }
    }
    return candidates[0];
}

struct Tex {
    SDL_Texture* t = nullptr;
    int w = 0, h = 0;
    void destroy() {
        if (t) { SDL_DestroyTexture(t); t = nullptr; }
        w = h = 0;
    }
};

struct Bullet {
    float x, y, vx, vy;
    bool from_player;
    bool active;
};

struct Enemy {
    int type_id;
    int sprite_idx;
    int pattern;      // 0: sine, 1: straight fast, 2: slow bomber, 3: swoop
    float x, y, vx, vy, base_y, phase;
    int hp;
    int hit_flash;
    int shoot_cd;
    int anim_tick;
    bool active;
};

struct Explosion {
    float x, y;
    int frame; // 0..11
    int tick;
    bool big;
    bool active;
};

struct PowerUp {
    float x, y, vx, phase;
    bool active;
};

// Automatically samples pixel (0,0) as colorkey for 24-bit BMPs:
// - Clay sprites (player1.bmp, greenie.bmp) use (248,248,248)
// - Bullets & explosions use (0,0,0)
static Tex load_tex(SDL_Renderer* ren, const std::string& path,
                    bool auto_colorkey = false, bool additive = false) {
    Tex out;
    SDL_Surface* raw = IMG_Load(path.c_str());
    if (!raw) return out;

    SDL_Surface* s = raw;
    if (auto_colorkey) {
        SDL_Surface* conv = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0);
        SDL_FreeSurface(raw);
        if (!conv) return out;
        s = conv;
        SDL_LockSurface(s);
        Uint32* px = static_cast<Uint32*>(s->pixels);
        Uint32 key = px[0];
        Uint8 kr, kg, kb, ka;
        SDL_GetRGBA(key, s->format, &kr, &kg, &kb, &ka);
        // Make corner-matching pixels (within small tolerance for BMP compression/dither) transparent
        const int total = s->w * s->h;
        for (int i = 0; i < total; ++i) {
            Uint8 r, g, b, a;
            SDL_GetRGBA(px[i], s->format, &r, &g, &b, &a);
            if (std::abs(int(r) - int(kr)) <= 6 &&
                std::abs(int(g) - int(kg)) <= 6 &&
                std::abs(int(b) - int(kb)) <= 6) {
                px[i] = SDL_MapRGBA(s->format, r, g, b, 0);
            }
        }
        SDL_UnlockSurface(s);
    }

    out.t = SDL_CreateTextureFromSurface(ren, s);
    out.w = s->w;
    out.h = s->h;
    SDL_FreeSurface(s);

    if (out.t) {
        SDL_SetTextureBlendMode(out.t, additive ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND);
    }
    return out;
}

static int calc_sheet_frames(const Tex& t) {
    if (!t.t || t.w <= 0 || t.h <= 0) return 1;
    if (t.w >= (t.h * 3) / 2) {
        int f = (t.w + t.h / 2) / t.h;
        return std::clamp(f, 1, 16);
    }
    return 1;
}

static void draw_sprite_centered(SDL_Renderer* ren, const Tex& tex,
                                 float cx, float cy, float scale = 1.0f,
                                 SDL_Rect* src = nullptr) {
    if (!tex.t) return;
    int sw = src ? src->w : tex.w;
    int sh = src ? src->h : tex.h;
    SDL_Rect dst{
        int(cx - (sw * scale) * 0.5f),
        int(cy - (sh * scale) * 0.5f),
        int(sw * scale),
        int(sh * scale)
    };
    SDL_RenderCopy(ren, tex.t, src, &dst);
}

static void draw_sheet_frame_centered(SDL_Renderer* ren, const Tex& tex,
                                      int frame_idx, float cx, float cy, float scale = 1.0f,
                                      bool flash = false) {
    if (!tex.t) return;
    int frames = calc_sheet_frames(tex);
    int fi = ((frame_idx % frames) + frames) % frames;
    int fw = std::max(1, tex.w / frames);
    SDL_Rect src{fi * fw, 0, fw, tex.h};

    if (flash) {
        SDL_SetTextureColorMod(tex.t, 255, 255, 255);
        SDL_SetTextureAlphaMod(tex.t, 220);
        // Additive white highlight pulse on hit
        SDL_SetTextureBlendMode(tex.t, SDL_BLENDMODE_ADD);
        draw_sprite_centered(ren, tex, cx, cy, scale, &src);
        SDL_SetTextureBlendMode(tex.t, SDL_BLENDMODE_BLEND);
        SDL_SetTextureAlphaMod(tex.t, 255);
    } else {
        draw_sprite_centered(ren, tex, cx, cy, scale, &src);
    }
}

// Simple 5x7 digit/HUD renderer so score & level show cleanly without needing SDL_ttf
static const uint8_t DIGITS[10][7] = {
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, // 0
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, // 1
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}, // 2
    {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}, // 3
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, // 4
    {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, // 5
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, // 6
    {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, // 7
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, // 8
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, // 9
};

static void draw_number(SDL_Renderer* ren, int value, int x, int y, int px = 3) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d", value);
    SDL_SetRenderDrawColor(ren, 255, 232, 120, 255);
    for (int i = 0; buf[i]; ++i) {
        int d = buf[i] - '0';
        if (d < 0 || d > 9) continue;
        for (int r = 0; r < 7; ++r) {
            for (int c = 0; c < 5; ++c) {
                if (DIGITS[d][r] & (1 << (4 - c))) {
                    SDL_Rect pr{x + c * px, y + r * px, px, px};
                    SDL_RenderFillRect(ren, &pr);
                }
            }
        }
        x += 6 * px;
    }
}

struct App {
    SDL_Window* win = nullptr;
    SDL_Renderer* ren = nullptr;
    SDL_GameController* pad = nullptr;

    std::string asset_root;
    int assets_loaded = 0;
    bool core_assets_ok = false;

    GameState state = GameState::Title;
    int current_level = 1;

    Tex sky, stars, planet, logo, life_icon;
    Tex layer_bg[3];
    Tex ship[3];       // player1, player2, player3
    Tex bullet_tex;
    Tex exp_small[12];
    Tex exp_big[12];
    std::vector<Tex> enemy_tex;

    Mix_Music* bgm = nullptr;
    Mix_Chunk* sfx_bullet = nullptr;
    Mix_Chunk* sfx_exp[4] = {nullptr};

    p2::LevelData level;
    size_t cmd_idx = 0;
    int wait_ticks = 0;

    float ship_x = 96.0f;
    float ship_y = LOGIC_H * 0.5f;
    float ship_vy = 0.0f;
    int ship_anim_tick = 0;
    int lives = 3;
    int weapon_level = 1; // 1: single, 2: twin, 3: 3-way spread
    int invuln_ticks = 0;
    int shake_ticks = 0;
    int fire_cd = 0;
    int score = 0;
    float bg_scroll = 0.0f;
    float planet_x = 540.0f;

    std::vector<Bullet> bullets;
    std::vector<Enemy> enemies;
    std::vector<Explosion> exps;
    std::vector<PowerUp> powerups;

    void play_music(const std::string& rel) {
        if (bgm) { Mix_FreeMusic(bgm); bgm = nullptr; }
        bgm = Mix_LoadMUS((asset_root + rel).c_str());
        if (bgm) Mix_PlayMusic(bgm, -1);
    }

    void load_level_theme(int lv) {
        static const char* THEMES[6] = {"dune", "dune", "hill", "lava", "snow", "mountain"};
        const char* th = THEMES[std::clamp(lv, 0, 5)];
        for (int i = 0; i < 3; ++i) layer_bg[i].destroy();
        layer_bg[0] = load_tex(ren, asset_root + "data/layers/" + th + "1-1.bmp", true);
        layer_bg[1] = load_tex(ren, asset_root + "data/layers/" + th + "2-1.bmp", true);
        layer_bg[2] = load_tex(ren, asset_root + "data/layers/" + th + "3-1.bmp", true);
        planet.destroy();
        planet = load_tex(ren, asset_root + "data/planets/planet" + std::to_string(std::clamp(lv, 1, 7)) + ".bmp", true);
        planet_x = LOGIC_W + 60.0f;
    }

    void start_level(int lv) {
        current_level = std::clamp(lv, 1, 5);
        level.load(asset_root + "data/levels/level" + std::to_string(current_level) + ".dat", current_level);
        cmd_idx = 0;
        wait_ticks = 0;
        bullets.clear();
        enemies.clear();
        exps.clear();
        powerups.clear();
        ship_x = 96.0f;
        ship_y = LOGIC_H * 0.5f;
        invuln_ticks = 90;
        load_level_theme(current_level);
        play_music("music/level" + std::to_string(current_level) + ".ogg");
        state = GameState::Playing;
    }
};

static Mix_Chunk* load_sfx_fallback(const std::string& base_no_ext) {
    if (Mix_Chunk* c = Mix_LoadWAV((base_no_ext + ".ogg").c_str())) return c;
    return Mix_LoadWAV((base_no_ext + ".wav").c_str());
}

static void load_assets(App& app) {
    app.asset_root = detect_asset_root();
    const std::string& r = app.asset_root;
    app.assets_loaded = 0;

    auto track = [&](const Tex& t) {
        if (t.t) ++app.assets_loaded;
        return t;
    };

    app.sky = track(load_tex(app.ren, r + "data/gfx/sky.bmp"));
    app.stars = track(load_tex(app.ren, r + "data/gfx/stars.bmp", true));
    app.logo = track(load_tex(app.ren, r + "data/interface/logo1.png"));
    app.life_icon = track(load_tex(app.ren, r + "data/interface/life.bmp", true));

    app.ship[0] = track(load_tex(app.ren, r + "data/gfx/player1.bmp", true));
    app.ship[1] = track(load_tex(app.ren, r + "data/gfx/player2.bmp", true));
    app.ship[2] = track(load_tex(app.ren, r + "data/gfx/player3.bmp", true));
    app.bullet_tex = track(load_tex(app.ren, r + "data/gfx/bulletfront.bmp", true, true));

    for (int i = 0; i < 12; ++i) {
        std::string n = std::to_string(i + 1);
        app.exp_small[i] = track(load_tex(app.ren, r + "data/gfx/explosion_small" + n + ".bmp", true, true));
        app.exp_big[i] = track(load_tex(app.ren, r + "data/gfx/explosion_big" + n + ".bmp", true, true));
    }

    static const char* ENEMY_FILES[] = {
        "greenie.bmp", "reddie.bmp", "yellowie.bmp", "saucer.bmp", "saucer_red.bmp",
        "bomber1.bmp", "gunship.bmp", "lasership.bmp", "zipper.bmp", "orb.bmp", "ray.bmp"
    };
    for (const char* fn : ENEMY_FILES) {
        Tex t = load_tex(app.ren, r + "data/enemies/" + fn, true);
        if (t.t) ++app.assets_loaded;
        app.enemy_tex.push_back(t);
    }

    app.sfx_bullet = load_sfx_fallback(r + "data/sound/bullet");
    for (int i = 0; i < 4; ++i) {
        app.sfx_exp[i] = load_sfx_fallback(r + "data/sound/explosion" + std::to_string(i + 1));
    }

    app.load_level_theme(1);
    app.core_assets_ok = (app.sky.t != nullptr && app.ship[1].t != nullptr);
    std::fprintf(stderr, "[Platypus2] asset_root=%s loaded_tex=%d core_ok=%d\n",
                 r.c_str(), app.assets_loaded, app.core_assets_ok ? 1 : 0);
    app.play_music("music/title.ogg");
}

static void step_level(App& app) {
    if (app.wait_ticks > 0) { --app.wait_ticks; return; }
    while (app.cmd_idx < app.level.commands.size()) {
        const auto& c = app.level.commands[app.cmd_idx++];
        if (c.delay > 0) app.wait_ticks = std::min(c.delay, 180);
        if (c.opcode == 21 || c.opcode == 22) {
            Enemy e;
            e.type_id = c.p[0];
            e.sprite_idx = app.enemy_tex.empty() ? 0 : (std::abs(c.p[0]) % int(app.enemy_tex.size()));
            e.pattern = std::abs(c.p[0]) % 4;
            e.x = LOGIC_W + 48.0f;
            e.y = (c.opcode == 22)
                ? std::clamp(float(c.p[1]), 44.0f, float(LOGIC_H - 64))
                : (64.0f + float((app.cmd_idx * 73) % (LOGIC_H - 140)));
            e.base_y = e.y;
            e.phase = float(app.cmd_idx) * 0.7f;
            if (e.pattern == 1) {
                e.vx = -3.4f; // fast interceptor
            } else if (e.pattern == 2) {
                e.vx = -1.4f; // heavy bomber
            } else if (e.pattern == 3) {
                e.vx = -2.5f; // swooper
            } else {
                e.vx = (c.opcode == 22) ? -2.4f : -2.0f;
            }
            e.vy = 0.0f;
            e.hp = (e.pattern == 2) ? 4 : (2 + (std::abs(c.p[0]) % 2));
            e.hit_flash = 0;
            e.shoot_cd = 60 + int(app.cmd_idx % 90);
            e.anim_tick = int(app.cmd_idx * 3);
            e.active = true;
            app.enemies.push_back(e);
        }
        if (app.wait_ticks > 0) break;
    }
    // Loop level smoothly after script ends
    if (app.cmd_idx >= app.level.commands.size() && app.enemies.empty()) {
        app.start_level((app.current_level % 5) + 1);
    }
}

int main(int, char**) {
#ifdef __WIIU__
    WHBProcInit();
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) return 1;
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048);
    Mix_AllocateChannels(16);

    App app;
    app.win = SDL_CreateWindow("Platypus 2 (Wii U Port v0.5)",
                               SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                               1280, 720, SDL_WINDOW_SHOWN);
    app.ren = SDL_CreateRenderer(app.win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_RenderSetLogicalSize(app.ren, LOGIC_W, LOGIC_H);

    if (SDL_NumJoysticks() > 0 && SDL_IsGameController(0)) {
        app.pad = SDL_GameControllerOpen(0);
    }

    load_assets(app);

    bool running = true;
    bool prev_start = false;
    bool prev_pause = false;
    bool prev_l = false;
    bool prev_r = false;

    while (running) {
#ifdef __WIIU__
        if (!WHBProcIsRunning()) break;
#endif
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            if (ev.type == SDL_CONTROLLERDEVICEADDED && !app.pad && SDL_IsGameController(ev.cdevice.which)) {
                app.pad = SDL_GameControllerOpen(ev.cdevice.which);
            }
            if (ev.type == SDL_CONTROLLERDEVICEREMOVED && app.pad) {
                if (ev.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(app.pad))) {
                    SDL_GameControllerClose(app.pad);
                    app.pad = nullptr;
                }
            }
            if (ev.type == SDL_KEYDOWN) {
                if (ev.key.keysym.sym == SDLK_ESCAPE) running = false;
                if (ev.key.keysym.sym >= SDLK_1 && ev.key.keysym.sym <= SDLK_5) {
                    app.score = (app.state == GameState::Playing) ? app.score : 0;
                    app.lives = 3;
                    app.start_level(ev.key.keysym.sym - SDLK_0);
                }
            }
        }

        const Uint8* ks = SDL_GetKeyboardState(nullptr);
        float dx = 0.0f, dy = 0.0f;
        bool fire = ks[SDL_SCANCODE_SPACE] || ks[SDL_SCANCODE_Z];
        bool start_btn = ks[SDL_SCANCODE_RETURN] || ks[SDL_SCANCODE_P] || fire;
        bool pause_btn = ks[SDL_SCANCODE_P] || ks[SDL_SCANCODE_RETURN];

        if (ks[SDL_SCANCODE_LEFT] || ks[SDL_SCANCODE_A]) dx -= 1.0f;
        if (ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D]) dx += 1.0f;
        if (ks[SDL_SCANCODE_UP] || ks[SDL_SCANCODE_W]) dy -= 1.0f;
        if (ks[SDL_SCANCODE_DOWN] || ks[SDL_SCANCODE_S]) dy += 1.0f;

        if (app.pad) {
            if (SDL_GameControllerGetButton(app.pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT)) dx -= 1.0f;
            if (SDL_GameControllerGetButton(app.pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) dx += 1.0f;
            if (SDL_GameControllerGetButton(app.pad, SDL_CONTROLLER_BUTTON_DPAD_UP)) dy -= 1.0f;
            if (SDL_GameControllerGetButton(app.pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN)) dy += 1.0f;
            Sint16 ax = SDL_GameControllerGetAxis(app.pad, SDL_CONTROLLER_AXIS_LEFTX);
            Sint16 ay = SDL_GameControllerGetAxis(app.pad, SDL_CONTROLLER_AXIS_LEFTY);
            if (std::abs(ax) > 8000) dx += float(ax) / 32768.0f;
            if (std::abs(ay) > 8000) dy += float(ay) / 32768.0f;
            if (SDL_GameControllerGetButton(app.pad, SDL_CONTROLLER_BUTTON_A) ||
                SDL_GameControllerGetButton(app.pad, SDL_CONTROLLER_BUTTON_B)) fire = true;
            if (SDL_GameControllerGetButton(app.pad, SDL_CONTROLLER_BUTTON_START)) {
                start_btn = true;
                pause_btn = true;
            }
        }

        bool l_btn = app.pad && SDL_GameControllerGetButton(app.pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
        bool r_btn = app.pad && SDL_GameControllerGetButton(app.pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
        bool l_pressed = l_btn && !prev_l;
        bool r_pressed = r_btn && !prev_r;
        prev_l = l_btn;
        prev_r = r_btn;

        if (app.state == GameState::Playing) {
            if (l_pressed) app.start_level(std::max(1, app.current_level - 1));
            if (r_pressed) app.start_level(std::min(5, app.current_level + 1));
        }

        bool start_pressed = start_btn && !prev_start;
        prev_start = start_btn;
        bool pause_pressed = pause_btn && !prev_pause;
        prev_pause = pause_btn;

        if (app.state != GameState::Paused) {
            app.bg_scroll = std::fmod(app.bg_scroll + 1.5f, float(LOGIC_W));
            app.planet_x -= 0.22f;
            if (app.planet_x < -140.0f) app.planet_x = LOGIC_W + 160.0f;
            ++app.ship_anim_tick;
        }

        if (app.state == GameState::Title || app.state == GameState::GameOver) {
            if (start_pressed) {
                app.score = 0;
                app.lives = 3;
                app.weapon_level = 1;
                app.start_level(1);
            }
        } else if (app.state == GameState::Paused) {
            if (pause_pressed) app.state = GameState::Playing;
        } else {
            if (pause_pressed) {
                app.state = GameState::Paused;
            }
            if (app.shake_ticks > 0) --app.shake_ticks;
            if (app.state == GameState::Playing) {
            // Player movement
            dx = std::clamp(dx, -1.0f, 1.0f);
            dy = std::clamp(dy, -1.0f, 1.0f);
            app.ship_x = std::clamp(app.ship_x + dx * 4.5f, 28.0f, LOGIC_W - 60.0f);
            app.ship_y = std::clamp(app.ship_y + dy * 4.5f, 28.0f, LOGIC_H - 36.0f);
            app.ship_vy = dy;
            if (app.invuln_ticks > 0) --app.invuln_ticks;

            if (app.fire_cd > 0) --app.fire_cd;
            if (fire && app.fire_cd == 0) {
                if (app.weapon_level == 1) {
                    app.bullets.push_back({app.ship_x + 24.0f, app.ship_y, 11.0f, 0.0f, true, true});
                } else if (app.weapon_level == 2) {
                    app.bullets.push_back({app.ship_x + 24.0f, app.ship_y - 8.0f, 11.5f, 0.0f, true, true});
                    app.bullets.push_back({app.ship_x + 24.0f, app.ship_y + 8.0f, 11.5f, 0.0f, true, true});
                } else {
                    app.bullets.push_back({app.ship_x + 24.0f, app.ship_y, 12.0f, 0.0f, true, true});
                    app.bullets.push_back({app.ship_x + 20.0f, app.ship_y - 8.0f, 11.0f, -2.2f, true, true});
                    app.bullets.push_back({app.ship_x + 20.0f, app.ship_y + 8.0f, 11.0f, 2.2f, true, true});
                }
                app.fire_cd = 7;
                if (app.sfx_bullet) Mix_PlayChannel(-1, app.sfx_bullet, 0);
            }

            step_level(app);

            // Update bullets
            for (auto& b : app.bullets) {
                b.x += b.vx; b.y += b.vy;
                if (b.x > LOGIC_W + 40 || b.x < -40) b.active = false;
                if (!b.from_player && app.invuln_ticks == 0 && b.active) {
                    if (std::fabs(b.x - app.ship_x) < 18.0f && std::fabs(b.y - app.ship_y) < 14.0f) {
                        b.active = false;
                        app.exps.push_back({app.ship_x, app.ship_y, 0, 0, true, true});
                        if (app.sfx_exp[0]) Mix_PlayChannel(-1, app.sfx_exp[0], 0);
                        app.invuln_ticks = 90;
                        app.shake_ticks = 14;
                        app.weapon_level = std::max(1, app.weapon_level - 1);
                        if (--app.lives <= 0) {
                            app.state = GameState::GameOver;
                            app.play_music("music/highscore.ogg");
                        }
                    }
                }
            }

            // Update enemies
            for (auto& e : app.enemies) {
                e.x += e.vx;
                e.phase += 0.06f;
                ++e.anim_tick;
                if (e.hit_flash > 0) --e.hit_flash;

                if (e.pattern == 0) {
                    e.y = e.base_y + std::sin(e.phase) * 28.0f;
                } else if (e.pattern == 1) {
                    e.y = e.base_y + std::sin(e.phase * 0.5f) * 10.0f;
                } else if (e.pattern == 2) {
                    e.y = e.base_y + std::sin(e.phase * 0.35f) * 16.0f;
                } else {
                    e.y = e.base_y + std::sin(e.phase * 1.4f) * 48.0f;
                }
                e.y = std::clamp(e.y, 32.0f, float(LOGIC_H - 40));

                if (e.x < -64) e.active = false;

                if (--e.shoot_cd <= 0 && e.x < LOGIC_W - 20 && e.x > 100) {
                    float bvy = (e.pattern == 3) ? ((app.ship_y - e.y) * 0.015f) : 0.0f;
                    bvy = std::clamp(bvy, -2.5f, 2.5f);
                    app.bullets.push_back({e.x - 16.0f, e.y, -4.8f, bvy, false, true});
                    e.shoot_cd = (e.pattern == 2) ? 85 : 110;
                }

                // Player-enemy body collision
                if (e.active && app.invuln_ticks == 0 &&
                    std::fabs(e.x - app.ship_x) < 26.0f &&
                    std::fabs(e.y - app.ship_y) < 20.0f) {
                    e.active = false;
                    app.exps.push_back({app.ship_x, app.ship_y, 0, 0, true, true});
                    if (app.sfx_exp[0]) Mix_PlayChannel(-1, app.sfx_exp[0], 0);
                    app.invuln_ticks = 90;
                    app.shake_ticks = 14;
                    app.weapon_level = std::max(1, app.weapon_level - 1);
                    if (--app.lives <= 0) {
                        app.state = GameState::GameOver;
                        app.play_music("music/highscore.ogg");
                        break;
                    }
                }

                // Player bullet collision
                for (auto& b : app.bullets) {
                    if (!b.active || !b.from_player || !e.active) continue;
                    if (std::fabs(b.x - e.x) < 24.0f && std::fabs(b.y - e.y) < 20.0f) {
                        b.active = false;
                        e.hit_flash = 4;
                        if (--e.hp <= 0) {
                            e.active = false;
                            app.score += (e.pattern == 2) ? 200 : 100;
                            app.exps.push_back({e.x, e.y, 0, 0, e.pattern == 2, true});
                            if (e.pattern == 2) {
                                app.shake_ticks = 6;
                                app.powerups.push_back({e.x, e.y, -1.8f, 0.0f, true});
                            }
                            Mix_Chunk* sx = app.sfx_exp[(app.score / 100) % 4];
                            if (sx) Mix_PlayChannel(-1, sx, 0);
                        }
                    }
                }
            }

            // Update explosions
            for (auto& ex : app.exps) {
                if (++ex.tick >= 3) {
                    ex.tick = 0;
                    if (++ex.frame >= 12) ex.active = false;
                }
            }

            // Update power-ups
            for (auto& p : app.powerups) {
                p.x += p.vx;
                p.phase += 0.08f;
                p.y += std::sin(p.phase) * 0.8f;
                if (p.x < -30) p.active = false;
                if (p.active && std::fabs(p.x - app.ship_x) < 24.0f && std::fabs(p.y - app.ship_y) < 22.0f) {
                    p.active = false;
                    app.weapon_level = std::min(3, app.weapon_level + 1);
                    app.score += 150;
                }
            }

            app.bullets.erase(std::remove_if(app.bullets.begin(), app.bullets.end(), [](const Bullet& x){ return !x.active; }), app.bullets.end());
            app.enemies.erase(std::remove_if(app.enemies.begin(), app.enemies.end(), [](const Enemy& x){ return !x.active; }), app.enemies.end());
            app.exps.erase(std::remove_if(app.exps.begin(), app.exps.end(), [](const Explosion& x){ return !x.active; }), app.exps.end());
            app.powerups.erase(std::remove_if(app.powerups.begin(), app.powerups.end(), [](const PowerUp& x){ return !x.active; }), app.powerups.end());
            }
        }

        // ---- Render ----
        SDL_SetRenderDrawColor(app.ren, 20, 32, 56, 255);
        SDL_RenderClear(app.ren);

        if (app.sky.t) {
            SDL_Rect full{0, 0, LOGIC_W, LOGIC_H};
            SDL_RenderCopy(app.ren, app.sky.t, nullptr, &full);
        }
        if (app.stars.t) {
            SDL_Rect sdst{-int(app.bg_scroll * 0.15f), 0, LOGIC_W, LOGIC_H};
            SDL_RenderCopy(app.ren, app.stars.t, nullptr, &sdst);
            sdst.x += LOGIC_W;
            SDL_RenderCopy(app.ren, app.stars.t, nullptr, &sdst);
        }
        if (app.planet.t) {
            draw_sprite_centered(app.ren, app.planet, app.planet_x, 120.0f, 0.55f);
        }

        // Scrolling parallax ground layers
        for (int li = 0; li < 3; ++li) {
            if (!app.layer_bg[li].t) continue;
            float sp = 0.35f + li * 0.45f;
            int lw = std::max(1, app.layer_bg[li].w);
            int lh = std::min(app.layer_bg[li].h, 220);
            int ox = -int(std::fmod(app.bg_scroll * sp, float(lw)));
            if (ox > 0) ox -= lw;
            for (int x = ox; x < LOGIC_W; x += lw) {
                SDL_Rect dst{x, LOGIC_H - lh + li * 16, lw, lh};
                SDL_RenderCopy(app.ren, app.layer_bg[li].t, nullptr, &dst);
            }
        }

        if (app.state == GameState::Title) {
            if (app.logo.t) {
                draw_sprite_centered(app.ren, app.logo, LOGIC_W * 0.5f, 190.0f, 0.85f);
            } else {
                draw_number(app.ren, 2, LOGIC_W / 2 - 12, 165, 6);
            }
            // Attract-mode ship preview gliding on Title screen
            if (app.ship[1].t) {
                float bob = std::sin(app.ship_anim_tick * 0.06f) * 14.0f;
                draw_sheet_frame_centered(app.ren, app.ship[1], app.ship_anim_tick / 6,
                                          LOGIC_W * 0.5f, 295.0f + bob, 0.78f);
            }
            // Blinking Start prompt bar
            if ((SDL_GetTicks() / 450) % 2 == 0) {
                SDL_SetRenderDrawColor(app.ren, 255, 210, 64, 255);
                SDL_Rect bar{LOGIC_W / 2 - 90, 355, 180, 14};
                SDL_RenderFillRect(app.ren, &bar);
            }
            // Asset diagnostic badge: green dot if core PC assets loaded, red if missing
            SDL_SetRenderDrawColor(app.ren, app.core_assets_ok ? 60 : 235,
                                   app.core_assets_ok ? 210 : 65,
                                   app.core_assets_ok ? 95 : 65, 255);
            SDL_Rect dot{14, LOGIC_H - 26, 12, 12};
            SDL_RenderFillRect(app.ren, &dot);
            draw_number(app.ren, app.assets_loaded, 34, LOGIC_H - 28, 2);
        } else {
            // Player ship (blink while invulnerable, play sprite-sheet frames)
            if ((app.invuln_ticks / 4) % 2 == 0) {
                int sidx = (app.ship_vy < -0.2f) ? 0 : (app.ship_vy > 0.2f ? 2 : 1);
                if (app.ship[sidx].t) {
                    draw_sheet_frame_centered(app.ren, app.ship[sidx], app.ship_anim_tick / 5,
                                              app.ship_x, app.ship_y, 0.72f);
                } else {
                    SDL_SetRenderDrawColor(app.ren, 255, 210, 64, 255);
                    SDL_Rect sr{int(app.ship_x - 18), int(app.ship_y - 10), 36, 20};
                    SDL_RenderFillRect(app.ren, &sr);
                }
            }

            // Bullets
            for (const auto& b : app.bullets) {
                if (b.from_player && app.bullet_tex.t) {
                    draw_sprite_centered(app.ren, app.bullet_tex, b.x, b.y, 0.45f);
                } else {
                    SDL_SetRenderDrawColor(app.ren, b.from_player ? 120 : 255, b.from_player ? 240 : 90, b.from_player ? 255 : 60, 255);
                    SDL_Rect br{int(b.x - 6), int(b.y - 3), 12, 6};
                    SDL_RenderFillRect(app.ren, &br);
                }
            }

            // Enemies (animated sprite sheets + hit-flash)
            for (const auto& e : app.enemies) {
                if (!app.enemy_tex.empty() && app.enemy_tex[e.sprite_idx].t) {
                    const Tex& et = app.enemy_tex[e.sprite_idx];
                    draw_sheet_frame_centered(app.ren, et, e.anim_tick / 6,
                                              e.x, e.y, 0.55f, e.hit_flash > 0);
                } else {
                    SDL_SetRenderDrawColor(app.ren, e.hit_flash > 0 ? 255 : 235,
                                           e.hit_flash > 0 ? 255 : 85,
                                           e.hit_flash > 0 ? 255 : 95, 255);
                    SDL_Rect er{int(e.x - 16), int(e.y - 12), 32, 24};
                    SDL_RenderFillRect(app.ren, &er);
                }
            }

            // Explosions
            for (const auto& ex : app.exps) {
                const Tex& et = ex.big ? app.exp_big[ex.frame] : app.exp_small[ex.frame];
                if (et.t) {
                    draw_sprite_centered(app.ren, et, ex.x, ex.y, ex.big ? 1.0f : 0.75f);
                } else {
                    SDL_SetRenderDrawColor(app.ren, 255, 160, 40, 255);
                    int rr = 8 + ex.frame * 2;
                    SDL_Rect er{int(ex.x - rr), int(ex.y - rr), rr * 2, rr * 2};
                    SDL_RenderFillRect(app.ren, &er);
                }
            }

            // Power-ups (glowing diamond/orb)
            for (const auto& p : app.powerups) {
                int ox = (app.shake_ticks > 0) ? ((app.shake_ticks % 2 == 0) ? 3 : -3) : 0;
                SDL_SetRenderDrawColor(app.ren, 80, 240, 140, 255);
                SDL_Rect outer{int(p.x - 9) + ox, int(p.y - 9), 18, 18};
                SDL_RenderFillRect(app.ren, &outer);
                SDL_SetRenderDrawColor(app.ren, 235, 255, 190, 255);
                SDL_Rect inner{int(p.x - 4) + ox, int(p.y - 4), 8, 8};
                SDL_RenderFillRect(app.ren, &inner);
            }

            // Level progress bar at very top
            if (!app.level.commands.empty()) {
                float prog = std::clamp(float(app.cmd_idx) / float(app.level.commands.size()), 0.0f, 1.0f);
                SDL_SetRenderDrawColor(app.ren, 40, 48, 70, 180);
                SDL_Rect pbg{0, 0, LOGIC_W, 5};
                SDL_RenderFillRect(app.ren, &pbg);
                SDL_SetRenderDrawColor(app.ren, 255, 210, 64, 255);
                SDL_Rect pfg{0, 0, int(LOGIC_W * prog), 5};
                SDL_RenderFillRect(app.ren, &pfg);
            }

            // Weapon tier pips below life icons
            for (int w = 0; w < app.weapon_level; ++w) {
                SDL_SetRenderDrawColor(app.ren, 80, 240, 140, 255);
                SDL_Rect wp{14 + w * 14, 34, 10, 6};
                SDL_RenderFillRect(app.ren, &wp);
            }

            // HUD: lives + score + level
            for (int i = 0; i < app.lives; ++i) {
                if (app.life_icon.t) {
                    draw_sprite_centered(app.ren, app.life_icon, 26.0f + i * 32.0f, 22.0f, 0.6f);
                } else {
                    SDL_SetRenderDrawColor(app.ren, 255, 210, 64, 255);
                    SDL_Rect lr{14 + i * 28, 12, 20, 12};
                    SDL_RenderFillRect(app.ren, &lr);
                }
            }
            draw_number(app.ren, app.score, LOGIC_W - 140, 12, 3);
            draw_number(app.ren, app.current_level, LOGIC_W / 2 - 8, 12, 3);
        }

        if (app.state == GameState::Paused || app.state == GameState::GameOver) {
            SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(app.ren, 10, 14, 24, app.state == GameState::Paused ? 120 : 165);
            SDL_Rect ov{0, 0, LOGIC_W, LOGIC_H};
            SDL_RenderFillRect(app.ren, &ov);
            if (app.state == GameState::GameOver) {
                draw_number(app.ren, app.score, LOGIC_W / 2 - 42, LOGIC_H / 2 - 20, 5);
            }
            if ((SDL_GetTicks() / 450) % 2 == 0) {
                SDL_SetRenderDrawColor(app.ren, 255, 210, 64, 255);
                SDL_Rect bar{LOGIC_W / 2 - 75, LOGIC_H / 2 + 40, 150, 12};
                SDL_RenderFillRect(app.ren, &bar);
            }
        }

        SDL_RenderPresent(app.ren);
    }

    if (app.sfx_bullet) Mix_FreeChunk(app.sfx_bullet);
    for (int i = 0; i < 4; ++i) if (app.sfx_exp[i]) Mix_FreeChunk(app.sfx_exp[i]);
    if (app.bgm) Mix_FreeMusic(app.bgm);
    if (app.pad) SDL_GameControllerClose(app.pad);
    SDL_DestroyRenderer(app.ren);
    SDL_DestroyWindow(app.win);
    Mix_CloseAudio();
    IMG_Quit();
    SDL_Quit();
#ifdef __WIIU__
    WHBProcShutdown();
#endif
    return 0;
}
