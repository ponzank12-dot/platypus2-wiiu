// Platypus 2 - Native Clean-Room Engine v0.2 (PC + Wii U SDL2)
// Real assets: BMP auto-colorkey (handles 248,248,248 & 0,0,0), additive explosions,
// parallax layers, level1..5.dat timeline runner, OGG music & SFX, Title/Play/GameOver loop.

#include "level_loader.hpp"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_mixer.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#ifdef __WIIU__
#include <whb/proc.h>
#define ASSET_ROOT "fs:/vol/external01/wiiu/apps/Platypus2/assets/"
#else
#define ASSET_ROOT "assets/"
#endif

static constexpr int LOGIC_W = 640;
static constexpr int LOGIC_H = 480;

enum class GameState { Title, Playing, GameOver };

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
    float x, y, vx, vy, base_y, phase;
    int hp;
    int shoot_cd;
    bool active;
};

struct Explosion {
    float x, y;
    int frame; // 0..11
    int tick;
    bool big;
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
    int lives = 3;
    int invuln_ticks = 0;
    int fire_cd = 0;
    int score = 0;
    float bg_scroll = 0.0f;

    std::vector<Bullet> bullets;
    std::vector<Enemy> enemies;
    std::vector<Explosion> exps;

    void play_music(const std::string& rel) {
        if (bgm) { Mix_FreeMusic(bgm); bgm = nullptr; }
        bgm = Mix_LoadMUS((std::string(ASSET_ROOT) + rel).c_str());
        if (bgm) Mix_PlayMusic(bgm, -1);
    }

    void load_level_theme(int lv) {
        static const char* THEMES[6] = {"dune", "dune", "hill", "lava", "snow", "mountain"};
        const char* th = THEMES[std::clamp(lv, 0, 5)];
        for (int i = 0; i < 3; ++i) layer_bg[i].destroy();
        std::string root = ASSET_ROOT;
        layer_bg[0] = load_tex(ren, root + "data/layers/" + th + "1-1.bmp", true);
        layer_bg[1] = load_tex(ren, root + "data/layers/" + th + "2-1.bmp", true);
        layer_bg[2] = load_tex(ren, root + "data/layers/" + th + "3-1.bmp", true);
        planet.destroy();
        planet = load_tex(ren, root + "data/planets/planet" + std::to_string(std::clamp(lv, 1, 7)) + ".bmp", true);
    }

    void start_level(int lv) {
        current_level = std::clamp(lv, 1, 5);
        std::string root = ASSET_ROOT;
        level.load(root + "data/levels/level" + std::to_string(current_level) + ".dat", current_level);
        cmd_idx = 0;
        wait_ticks = 0;
        bullets.clear();
        enemies.clear();
        exps.clear();
        ship_x = 96.0f;
        ship_y = LOGIC_H * 0.5f;
        invuln_ticks = 90;
        load_level_theme(current_level);
        play_music("music/level" + std::to_string(current_level) + ".ogg");
        state = GameState::Playing;
    }
};

static void load_assets(App& app) {
    const std::string r = ASSET_ROOT;
    app.sky = load_tex(app.ren, r + "data/gfx/sky.bmp");
    app.stars = load_tex(app.ren, r + "data/gfx/stars.bmp", true);
    app.logo = load_tex(app.ren, r + "data/interface/logo1.png");
    app.life_icon = load_tex(app.ren, r + "data/interface/life.bmp", true);

    app.ship[0] = load_tex(app.ren, r + "data/gfx/player1.bmp", true);
    app.ship[1] = load_tex(app.ren, r + "data/gfx/player2.bmp", true);
    app.ship[2] = load_tex(app.ren, r + "data/gfx/player3.bmp", true);
    app.bullet_tex = load_tex(app.ren, r + "data/gfx/bulletfront.bmp", true, true);

    for (int i = 0; i < 12; ++i) {
        std::string n = std::to_string(i + 1);
        app.exp_small[i] = load_tex(app.ren, r + "data/gfx/explosion_small" + n + ".bmp", true, true);
        app.exp_big[i] = load_tex(app.ren, r + "data/gfx/explosion_big" + n + ".bmp", true, true);
    }

    static const char* ENEMY_FILES[] = {
        "greenie.bmp", "reddie.bmp", "yellowie.bmp", "saucer.bmp", "saucer_red.bmp",
        "bomber1.bmp", "gunship.bmp", "lasership.bmp", "zipper.bmp", "orb.bmp", "ray.bmp"
    };
    for (const char* fn : ENEMY_FILES) {
        app.enemy_tex.push_back(load_tex(app.ren, r + "data/enemies/" + fn, true));
    }

    app.sfx_bullet = Mix_LoadWAV((r + "data/sound/bullet.ogg").c_str());
    for (int i = 0; i < 4; ++i) {
        app.sfx_exp[i] = Mix_LoadWAV((r + "data/sound/explosion" + std::to_string(i + 1) + ".ogg").c_str());
    }

    app.load_level_theme(1);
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
            e.x = LOGIC_W + 48.0f;
            e.y = (c.opcode == 22)
                ? std::clamp(float(c.p[1]), 44.0f, float(LOGIC_H - 64))
                : (64.0f + float((app.cmd_idx * 73) % (LOGIC_H - 140)));
            e.base_y = e.y;
            e.phase = float(app.cmd_idx) * 0.7f;
            e.vx = (c.opcode == 22) ? -2.4f : -2.0f;
            e.vy = 0.0f;
            e.hp = 2 + (std::abs(c.p[0]) % 3);
            e.shoot_cd = 60 + int(app.cmd_idx % 90);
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
    app.win = SDL_CreateWindow("Platypus 2 (Wii U Port v0.2)",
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
    while (running) {
#ifdef __WIIU__
        if (!WHBProcIsRunning()) break;
#endif
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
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
        bool start_btn = ks[SDL_SCANCODE_RETURN] || fire;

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
            if (SDL_GameControllerGetButton(app.pad, SDL_CONTROLLER_BUTTON_START)) start_btn = true;
            if (SDL_GameControllerGetButton(app.pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) && app.state == GameState::Playing)
                app.start_level(std::max(1, app.current_level - 1));
            if (SDL_GameControllerGetButton(app.pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) && app.state == GameState::Playing)
                app.start_level(std::min(5, app.current_level + 1));
        }

        bool start_pressed = start_btn && !prev_start;
        prev_start = start_btn;

        app.bg_scroll = std::fmod(app.bg_scroll + 1.5f, float(LOGIC_W));

        if (app.state == GameState::Title || app.state == GameState::GameOver) {
            if (start_pressed) {
                app.score = 0;
                app.lives = 3;
                app.start_level(1);
            }
        } else {
            // Player movement
            dx = std::clamp(dx, -1.0f, 1.0f);
            dy = std::clamp(dy, -1.0f, 1.0f);
            app.ship_x = std::clamp(app.ship_x + dx * 4.5f, 28.0f, LOGIC_W - 60.0f);
            app.ship_y = std::clamp(app.ship_y + dy * 4.5f, 28.0f, LOGIC_H - 36.0f);
            app.ship_vy = dy;
            if (app.invuln_ticks > 0) --app.invuln_ticks;

            if (app.fire_cd > 0) --app.fire_cd;
            if (fire && app.fire_cd == 0) {
                app.bullets.push_back({app.ship_x + 24.0f, app.ship_y, 11.0f, 0.0f, true, true});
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
                e.y = e.base_y + std::sin(e.phase) * 28.0f;
                if (e.x < -64) e.active = false;

                if (--e.shoot_cd <= 0 && e.x < LOGIC_W - 20 && e.x > 100) {
                    app.bullets.push_back({e.x - 16.0f, e.y, -4.8f, 0.0f, false, true});
                    e.shoot_cd = 110;
                }

                // Player bullet collision
                for (auto& b : app.bullets) {
                    if (!b.active || !b.from_player || !e.active) continue;
                    if (std::fabs(b.x - e.x) < 24.0f && std::fabs(b.y - e.y) < 20.0f) {
                        b.active = false;
                        if (--e.hp <= 0) {
                            e.active = false;
                            app.score += 100;
                            app.exps.push_back({e.x, e.y, 0, 0, false, true});
                            Mix_Chunk* sx = app.sfx_exp[app.score / 100 % 4];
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

            app.bullets.erase(std::remove_if(app.bullets.begin(), app.bullets.end(), [](const Bullet& x){ return !x.active; }), app.bullets.end());
            app.enemies.erase(std::remove_if(app.enemies.begin(), app.enemies.end(), [](const Enemy& x){ return !x.active; }), app.enemies.end());
            app.exps.erase(std::remove_if(app.exps.begin(), app.exps.end(), [](const Explosion& x){ return !x.active; }), app.exps.end());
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
            draw_sprite_centered(app.ren, app.planet, 510.0f - app.bg_scroll * 0.08f, 120.0f, 0.55f);
        }

        // Scrolling parallax ground layers
        for (int li = 0; li < 3; ++li) {
            if (!app.layer_bg[li].t) continue;
            float sp = 0.35f + li * 0.45f;
            int lw = std::max(1, app.layer_bg[li].w);
            int lh = std::min(app.layer_bg[li].h, 220);
            int ox = -int(std::fmod(app.bg_scroll * sp, float(lw)));
            for (int x = ox; x < LOGIC_W; x += lw) {
                SDL_Rect dst{x, LOGIC_H - lh + li * 16, lw, lh};
                SDL_RenderCopy(app.ren, app.layer_bg[li].t, nullptr, &dst);
            }
        }

        if (app.state == GameState::Title) {
            if (app.logo.t) {
                draw_sprite_centered(app.ren, app.logo, LOGIC_W * 0.5f, 200.0f, 0.85f);
            } else {
                draw_number(app.ren, 2, LOGIC_W / 2 - 12, 180, 6);
            }
            // Blinking Start prompt bar
            if ((SDL_GetTicks() / 450) % 2 == 0) {
                SDL_SetRenderDrawColor(app.ren, 255, 210, 64, 255);
                SDL_Rect bar{LOGIC_W / 2 - 90, 340, 180, 16};
                SDL_RenderFillRect(app.ren, &bar);
            }
        } else {
            // Player ship (blink while invulnerable)
            if ((app.invuln_ticks / 4) % 2 == 0) {
                int sidx = (app.ship_vy < -0.2f) ? 0 : (app.ship_vy > 0.2f ? 2 : 1);
                if (app.ship[sidx].t) {
                    // player*.bmp is a horizontal sprite sheet (e.g. 300x49) -> show first frame
                    int fw = std::min(app.ship[sidx].w, app.ship[sidx].h * 2);
                    SDL_Rect src{0, 0, fw, app.ship[sidx].h};
                    draw_sprite_centered(app.ren, app.ship[sidx], app.ship_x, app.ship_y, 0.72f, &src);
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

            // Enemies
            for (const auto& e : app.enemies) {
                if (!app.enemy_tex.empty() && app.enemy_tex[e.sprite_idx].t) {
                    const Tex& et = app.enemy_tex[e.sprite_idx];
                    // Pick first cell of sprite sheet
                    int cols = std::max(1, et.w / std::max(1, std::min(et.w, et.h)));
                    int fw = et.w / cols;
                    int fh = std::min(et.h, fw);
                    SDL_Rect src{0, 0, fw, fh};
                    draw_sprite_centered(app.ren, et, e.x, e.y, 0.55f, &src);
                } else {
                    SDL_SetRenderDrawColor(app.ren, 235, 85, 95, 255);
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
