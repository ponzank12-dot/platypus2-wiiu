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
    int kind;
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

    SDL_Texture* tex_layer_far  = load_sprite(ren, "data/layers/dune1-3.bmp", true);
    SDL_Texture* tex_layer_mid  = load_sprite(ren, "data/layers/dune1-1.bmp", true);
    SDL_Texture* tex_layer_near = load_sprite(ren, "data/layers/dune1-2.bmp", true);

    SDL_Texture* tex_logo  = load_sprite(ren, "data/interface/title_masked.png", true);
    SDL_Texture* tex_heart = load_sprite(ren, "data/interface/heart.png", false);
    SDL_Texture* tex_crate = load_sprite(ren, "data/gfx/crate.bmp", true);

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
    int player_tilt = 2;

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

            if (in.move_y < -0.25f) player_tilt = 0;
            else if (in.move_y > 0.25f) player_tilt = 4;
            else player_tilt = 2;

            if (invuln_timer > 0.0f) invuln_timer -= dt;
            if (fire_cooldown > 0.0f) fire_cooldown -= dt;
            if (weapon_timer > 0.0f) {
                weapon_timer -= dt;
                if (weapon_timer <= 0.0f) weapon_mode = 0;
            }

            if (in.fire && fire_cooldown <= 0.0f) {
                if (weapon_mode == 2) {
                    bullets.push_back({px + 96.0f, py + 32.0f, 880.0f,   0.0f, false, true});
                    bullets.push_back({px + 92.0f, py + 24.0f, 840.0f, -190.0f, false, true});
                    bullets.push_back({px + 92.0f, py + 40.0f, 840.0f,  190.0f, false, true});
                    fire_cooldown = 0.16f;
                } else {
                    bullets.push_back({px + 96.0f, py + 32.0f, 900.0f, 0.0f, false, true});
                    fire_cooldown = (weapon_mode == 1) ? 0.075f : 0.14f;
                }
                if (sfx_bullet) Mix_PlayChannel(-1, sfx_bullet, 0);
            }

            const auto& script = levels[current_level];
            if (!script.empty()) {
                script_wait_frames -= dt * 60.0f;
                int guard = 0;
                while (script_wait_frames <= 0.0f && guard < 16) {
                    guard++;
                    if (script_idx >= script.size()) {
                        start_level(current_level + 1);
                        break;
                    }
                    const LevelEvent& ev = script[script_idx++];
                    int delay = ev.frame_or_time;
                    if (delay > 0 && delay <= 600) {
                        script_wait_frames += static_cast<float>(delay) * 0.65f;
                    }
                    if (ev.type_id == 21 || ev.type_id == 22) {
                        int kind = std::abs(ev.p[0]) % 3;
                        float spawn_y = 70.0f + static_cast<float>(std::rand() % (SCREEN_H - 180));
                        if (ev.p[2] > 40 && ev.p[2] < SCREEN_H - 100) spawn_y = static_cast<float>(ev.p[2]);
                        int count = (ev.type_id == 22) ? 2 : 1;
                        for (int c = 0; c < count; ++c) {
                            int hp = (kind == 2) ? 3 : (kind == 1 ? 2 : 1);
                            float evx = -210.0f - (kind * 35.0f) - (current_level * 15.0f);
                            enemies.push_back({
                                SCREEN_W + 40.0f + c * 90.0f,
                                spawn_y + (c * 34.0f - (count > 1 ? 17.0f : 0.0f)),
                                evx, 0.0f, hp, kind,
                                static_cast<float>(std::rand() % 628) / 100.0f,
                                1.2f + (std::rand() % 180) / 100.0f,
                                true
                            });
                        }
                        fallback_spawn_timer = 1.8f;
                    }
                }
            }

            fallback_spawn_timer -= dt;
            if (fallback_spawn_timer <= 0.0f) {
                int kind = std::rand() % 3;
                float spawn_y = 80.0f + (std::rand() % (SCREEN_H - 200));
                int hp = (kind == 2) ? 3 : (kind == 1 ? 2 : 1);
                enemies.push_back({
                    SCREEN_W + 40.0f, spawn_y,
                    -220.0f - kind * 30.0f, 0.0f, hp, kind,
                    static_cast<float>(std::rand() % 628) / 100.0f,
                    1.5f, true
                });
                fallback_spawn_timer = 1.4f;
            }

            for (auto& b : bullets) {
                if (!b.active) continue;
                b.x += b.vx * dt;
                b.y += b.vy * dt;
                if (b.x > SCREEN_W + 50.0f || b.x < -50.0f || b.y < -50.0f || b.y > SCREEN_H + 50.0f) {
                    b.active = false;
                }
                if (b.from_enemy && invuln_timer <= 0.0f &&
                    rects_overlap(b.x, b.y, 18, 14, px + 14, py + 12, 74, 44)) {
                    b.active = false;
                    explosions.push_back({px + 20.0f, py + 10.0f, 0.45f, true});
                    if (sfx_expl[0]) Mix_PlayChannel(-1, sfx_expl[0], 0);
                    lives--;
                    invuln_timer = 2.0f;
                    if (lives <= 0) {
                        state = GameState::GAME_OVER;
                        if (bgm_title) Mix_PlayMusic(bgm_title, -1);
                    }
                }
            }

            for (auto& en : enemies) {
                if (!en.active) continue;
                en.phase += dt * 3.0f;
                en.x += en.vx * dt;
                en.y += std::sin(en.phase) * 70.0f * dt;
                en.fire_timer -= dt;
                if (en.fire_timer <= 0.0f && en.x < SCREEN_W - 80.0f && en.x > 180.0f) {
                    if (en.kind >= 1) {
                        bullets.push_back({en.x - 10.0f, en.y + 24.0f, -430.0f, 0.0f, true, true});
                        if (sfx_enemy_bullet) Mix_PlayChannel(-1, sfx_enemy_bullet, 0);
                    }
                    en.fire_timer = 1.8f + (std::rand() % 120) / 100.0f;
                }
                if (en.x < -140.0f) en.active = false;

                float ew = (en.kind == 2) ? 104.0f : 90.0f;
                float eh = (en.kind == 2) ? 88.0f : 56.0f;

                for (auto& b : bullets) {
                    if (!b.active || b.from_enemy) continue;
                    if (rects_overlap(b.x, b.y, 44, 18, en.x, en.y, ew, eh)) {
                        b.active = false;
                        en.hp--;
                        if (en.hp <= 0) {
                            en.active = false;
                            score += (en.kind + 1) * 100;
                            explosions.push_back({en.x + 12.0f, en.y, 0.35f, true});
                            int s_idx = std::rand() % 3;
                            if (sfx_expl[s_idx]) Mix_PlayChannel(-1, sfx_expl[s_idx], 0);
                            if ((std::rand() % 100) < 18) {
                                powerups.push_back({en.x, en.y + 10.0f, -140.0f, std::rand() % 2, true});
                            }
                            break;
                        }
                    }
                }

                if (en.active && invuln_timer <= 0.0f &&
                    rects_overlap(px + 12, py + 12, 76, 44, en.x + 8, en.y + 8, ew - 16, eh - 16)) {
                    en.active = false;
                    explosions.push_back({px + 20.0f, py + 10.0f, 0.45f, true});
                    if (sfx_expl[0]) Mix_PlayChannel(-1, sfx_expl[0], 0);
                    lives--;
                    invuln_timer = 2.0f;
                    if (lives <= 0) {
                        state = GameState::GAME_OVER;
                        if (bgm_title) Mix_PlayMusic(bgm_title, -1);
                    }
                }
            }

            for (auto& pu : powerups) {
                if (!pu.active) continue;
                pu.x += pu.vx * dt;
                if (pu.x < -60.0f) pu.active = false;
                if (rects_overlap(pu.x, pu.y, 44, 52, px, py, 102, 74)) {
                    pu.active = false;
                    weapon_mode = (pu.kind == 0) ? 1 : 2;
                    weapon_timer = 12.0f;
                    score += 250;
                    if (sfx_powerup) Mix_PlayChannel(-1, sfx_powerup, 0);
                    if (pu.kind == 0 && sfx_rapid) Mix_PlayChannel(-1, sfx_rapid, 0);
                    if (pu.kind == 1 && sfx_3way) Mix_PlayChannel(-1, sfx_3way, 0);
                }
            }

            for (auto& ex : explosions) {
                if (!ex.active) continue;
                ex.timer -= dt;
                if (ex.timer <= 0.0f) ex.active = false;
            }
        }

        draw_sky_and_sea(ren);

        draw_scrolling_layer(ren, tex_layer_far,  bg_scroll * 0.25f, SCREEN_H - 460, 320);
        draw_scrolling_layer(ren, tex_layer_mid,  bg_scroll * 0.65f, SCREEN_H - 300, 210);
        draw_scrolling_layer(ren, tex_layer_near, bg_scroll * 1.15f, SCREEN_H - 130, 120);

        if (state == GameState::TITLE) {
            if (tex_logo) {
                SDL_Rect lr{SCREEN_W / 2 - 280, 90, 560, 280};
                SDL_RenderCopy(ren, tex_logo, nullptr, &lr);
            } else {
                draw_text_centered(ren, "PLATYPUS 2 WII U", SCREEN_W, 200, 7, 255, 210, 60);
            }
            if ((SDL_GetTicks() / 500) % 2 == 0) {
                draw_text_centered(ren, "PRESS A OR + TO START", SCREEN_W, 450, 4, 255, 255, 255);
            }
            draw_text_centered(ren, "V0.4 ASSETS:" + std::to_string(g_loaded_assets) + "/13", SCREEN_W, 635, 3,
                               g_loaded_assets > 0 ? 180 : 255,
                               g_loaded_assets > 0 ? 255 : 120,
                               140);
        } else {
            bool visible = (invuln_timer <= 0.0f) || ((static_cast<int>(invuln_timer * 10) % 2) == 0);
            if (visible && state == GameState::PLAYING) {
                int pframe = static_cast<int>(anim_timer) % 3;
                SDL_Texture* pt = tex_player[pframe] ? tex_player[pframe] : tex_player[0];
                SDL_Rect src{player_tilt * 60, 0, 60, 49};
                SDL_Rect dst{static_cast<int>(px), static_cast<int>(py), 102, 83};
                if (pt) {
                    SDL_RenderCopy(ren, pt, &src, &dst);
                } else {
                    SDL_SetRenderDrawColor(ren, 90, 220, 255, 255);
                    SDL_RenderFillRect(ren, &dst);
                }
            }

            for (const auto& b : bullets) {
                if (!b.active) continue;
                if (b.from_enemy) {
                    int ef = static_cast<int>(anim_timer) % 16;
                    SDL_Rect src{ef * 15, 0, 15, 12};
                    SDL_Rect dst{static_cast<int>(b.x), static_cast<int>(b.y), 24, 19};
                    if (tex_enemy_bullet) {
                        SDL_RenderCopy(ren, tex_enemy_bullet, &src, &dst);
                    } else {
                        SDL_SetRenderDrawColor(ren, 255, 80, 80, 255);
                        SDL_RenderFillRect(ren, &dst);
                    }
                } else {
                    SDL_Rect src{0, 0, 37, 16};
                    SDL_Rect dst{static_cast<int>(b.x), static_cast<int>(b.y), 52, 22};
                    if (tex_bullet) {
                        SDL_RenderCopy(ren, tex_bullet, &src, &dst);
                    } else {
                        SDL_SetRenderDrawColor(ren, 255, 240, 90, 255);
                        SDL_RenderFillRect(ren, &dst);
                    }
                }
            }

            for (const auto& pu : powerups) {
                if (!pu.active) continue;
                SDL_Rect dst{static_cast<int>(pu.x), static_cast<int>(pu.y), 48, 58};
                if (tex_crate) {
                    SDL_RenderCopy(ren, tex_crate, nullptr, &dst);
                } else {
                    SDL_SetRenderDrawColor(ren, pu.kind == 0 ? 80 : 255, 230, 80, 255);
                    SDL_RenderFillRect(ren, &dst);
                }
            }

            for (const auto& en : enemies) {
                if (!en.active) continue;
                SDL_Rect src{0, 0, 60, 35};
                SDL_Rect dst{static_cast<int>(en.x), static_cast<int>(en.y), 96, 56};
                if (en.kind == 0) {
                    int f = static_cast<int>(anim_timer + en.phase) % 5;
                    src = {f * 60, 0, 60, 35};
                } else if (en.kind == 1) {
                    int f = static_cast<int>(anim_timer + en.phase) % 2;
                    src = {f * 65, 0, 65, 35};
                } else {
                    int f = static_cast<int>(anim_timer * 0.5f + en.phase) % 6;
                    src = {(f % 3) * 106, (f / 3) * 103, 106, 103};
                    dst = {static_cast<int>(en.x), static_cast<int>(en.y), 112, 106};
                }
                SDL_Texture* et = tex_enemy[en.kind];
                if (et) {
                    SDL_RenderCopy(ren, et, &src, &dst);
                } else {
                    SDL_SetRenderDrawColor(ren, 240, 80, 90, 255);
                    SDL_RenderFillRect(ren, &dst);
                }
            }

            for (const auto& ex : explosions) {
                if (!ex.active) continue;
                int sz = static_cast<int>(40 + (0.45f - ex.timer) * 160);
                SDL_SetRenderDrawColor(ren, 255, 160, 40, 220);
                SDL_Rect xr{static_cast<int>(ex.x), static_cast<int>(ex.y), sz, sz};
                SDL_RenderFillRect(ren, &xr);
            }

            for (int i = 0; i < lives; ++i) {
                SDL_Rect hr{28 + i * 48, 24, 38, 38};
                if (tex_heart) {
                    SDL_RenderCopy(ren, tex_heart, nullptr, &hr);
                } else {
                    SDL_SetRenderDrawColor(ren, 255, 70, 90, 255);
                    SDL_RenderFillRect(ren, &hr);
                }
            }
            draw_text(ren, "LV:" + std::to_string(current_level + 1), 220, 28, 3, 255, 255, 255);
            draw_text(ren, "SCORE:" + std::to_string(score), 940, 28, 3, 255, 230, 90);
            if (weapon_mode == 1) draw_text(ren, "RAPID", 560, 28, 3, 90, 240, 255);
            else if (weapon_mode == 2) draw_text(ren, "3-WAY", 560, 28, 3, 255, 180, 60);

            if (state == GameState::GAME_OVER) {
                draw_text_centered(ren, "GAME OVER", SCREEN_W, SCREEN_H / 2 - 60, 7, 255, 70, 70);
                draw_text_centered(ren, "SCORE:" + std::to_string(score), SCREEN_W, SCREEN_H / 2 + 20, 4, 255, 230, 90);
                if ((SDL_GetTicks() / 500) % 2 == 0) {
                    draw_text_centered(ren, "PRESS A OR + TO RETRY", SCREEN_W, SCREEN_H / 2 + 90, 3, 255, 255, 255);
                }
            }
        }

        SDL_RenderPresent(ren);
    }

    if (bgm_title) Mix_FreeMusic(bgm_title);
    for (int i = 0; i < 5; ++i) if (bgm_levels[i]) Mix_FreeMusic(bgm_levels[i]);
    if (sfx_bullet) Mix_FreeChunk(sfx_bullet);
    if (sfx_enemy_bullet) Mix_FreeChunk(sfx_enemy_bullet);
    if (sfx_powerup) Mix_FreeChunk(sfx_powerup);
    if (sfx_3way) Mix_FreeChunk(sfx_3way);
    if (sfx_rapid) Mix_FreeChunk(sfx_rapid);
    for (int i = 0; i < 3; ++i) if (sfx_expl[i]) Mix_FreeChunk(sfx_expl[i]);

    if (tex_layer_far)  SDL_DestroyTexture(tex_layer_far);
    if (tex_layer_mid)  SDL_DestroyTexture(tex_layer_mid);
    if (tex_layer_near) SDL_DestroyTexture(tex_layer_near);
    if (tex_logo)       SDL_DestroyTexture(tex_logo);
    if (tex_heart)      SDL_DestroyTexture(tex_heart);
    if (tex_crate)      SDL_DestroyTexture(tex_crate);
    for (int i = 0; i < 3; ++i) if (tex_player[i]) SDL_DestroyTexture(tex_player[i]);
    if (tex_bullet)       SDL_DestroyTexture(tex_bullet);
    if (tex_enemy_bullet) SDL_DestroyTexture(tex_enemy_bullet);
    for (int i = 0; i < 3; ++i) if (tex_enemy[i]) SDL_DestroyTexture(tex_enemy[i]);

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    Mix_CloseAudio();
    IMG_Quit();
    SDL_Quit();

#ifdef __WIIU__
    WPADShutdown();
    WHBProcShutdown();
#endif
    return 0;
}
