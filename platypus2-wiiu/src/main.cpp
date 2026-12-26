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

#ifdef __WIIU__
static const char* BASE_DIR = "fs:/vol/external01/wiiu/apps/Platypus2/";
#else
static const char* BASE_DIR = "./";
#endif

static std::string asset_path(const std::string& rel) {
    return std::string(BASE_DIR) + rel;
}

static SDL_Texture* load_sprite(SDL_Renderer* r, const std::string& rel, bool color_key_bmp = true) {
    std::string full = asset_path(rel);
    SDL_Surface* surf = IMG_Load(full.c_str());
    if (!surf) {
        std::printf("[WARN] Failed to load %s: %s\n", full.c_str(), IMG_GetError());
        return nullptr;
    }

    if (color_key_bmp && full.size() > 4 &&
        (full.substr(full.size() - 4) == ".bmp" || full.substr(full.size() - 4) == ".BMP")) {
        Uint32 key = SDL_MapRGB(surf->format, 255, 0, 255);
        SDL_SetColorKey(surf, SDL_TRUE, key);

        if (surf->format->BitsPerPixel >= 24 && surf->w > 0 && surf->h > 0) {
            Uint8* p = static_cast<Uint8*>(surf->pixels);
            Uint32 first = 0;
            if (surf->format->BytesPerPixel == 3) {
#if SDL_BYTEORDER == SDL_BIG_ENDIAN
                first = (p[0] << 16) | (p[1] << 8) | p[2];
#else
                first = p[0] | (p[1] << 8) | (p[2] << 16);
#endif
            } else if (surf->format->BytesPerPixel == 4) {
                first = *reinterpret_cast<Uint32*>(p);
            }
            Uint8 rr = 0, gg = 0, bb = 0;
            SDL_GetRGB(first, surf->format, &rr, &gg, &bb);
            if ((rr < 10 && gg < 10 && bb < 10) || (rr > 245 && gg < 10 && bb > 245)) {
                SDL_SetColorKey(surf, SDL_TRUE, SDL_MapRGB(surf->format, rr, gg, bb));
            }
        }
    }

    SDL_Texture* tex = SDL_CreateTextureFromSurface(r, surf);
    SDL_FreeSurface(surf);
    return tex;
}

static Mix_Chunk* load_sfx(const std::string& rel) {
    std::string full = asset_path(rel);
    Mix_Chunk* c = Mix_LoadWAV(full.c_str());
    if (!c) {
        std::printf("[WARN] Failed to load SFX %s: %s\n", full.c_str(), Mix_GetError());
    }
    return c;
}

static Mix_Music* load_bgm(const std::string& rel) {
    std::string full = asset_path(rel);
    Mix_Music* m = Mix_LoadMUS(full.c_str());
    if (!m) {
        std::printf("[WARN] Failed to load BGM %s: %s\n", full.c_str(), Mix_GetError());
    }
    return m;
}

struct Bullet {
    float x, y, vx, vy;
    bool from_enemy;
    bool active;
};

struct Enemy {
    float x, y, vx, vy;
    int hp;
    int kind; // 0 = saucer, 1 = bomber, 2 = gunship
    float phase;
    float fire_timer;
    bool active;
};

struct PowerUp {
    float x, y, vx;
    int kind; // 0 = rapid, 1 = 3-way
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
        if (e.type == SDL_QUIT) {
            in.exit_pressed = true;
        }
    }

    bool start_down = false;

#ifdef __WIIU__
    // Wii U GamePad (VPAD)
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

        if (vpad.hold & (VPAD_BUTTON_A | VPAD_BUTTON_B | VPAD_BUTTON_Y | VPAD_BUTTON_ZR)) {
            in.fire = true;
        }
        if (vpad.hold & (VPAD_BUTTON_PLUS | VPAD_BUTTON_A)) {
            start_down = true;
        }
        if (vpad.hold & VPAD_BUTTON_MINUS) {
            in.exit_pressed = true;
        }
    }

    // Wii U Pro Controller (KPAD channel 0)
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

        if (kpad.pro.hold & (WPAD_PRO_BUTTON_A | WPAD_PRO_BUTTON_B | WPAD_PRO_BUTTON_Y | WPAD_PRO_TRIGGER_ZR)) {
            in.fire = true;
        }
        if (kpad.pro.hold & (WPAD_PRO_BUTTON_PLUS | WPAD_PRO_BUTTON_A)) {
            start_down = true;
        }
        if (kpad.pro.hold & WPAD_PRO_BUTTON_MINUS) {
            in.exit_pressed = true;
        }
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
    VPADInit();
    KPADInit();
    WPADEnableURCC(1); // Enable Wii U Pro Controller
#endif

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) < 0) {
        std::printf("SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048);

    SDL_Window* win = SDL_CreateWindow("Platypus 2 Wii U",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        SCREEN_W, SCREEN_H, SDL_WINDOW_SHOWN);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    // Sprites from real PC Platypus 2 folder
    SDL_Texture* tex_bg_stars = load_sprite(ren, "data/gfx/stars.bmp", false);
    SDL_Texture* tex_bg_dune  = load_sprite(ren, "data/layers/dune1-1.bmp", true);
    SDL_Texture* tex_logo     = load_sprite(ren, "data/interface/logo1.png", false);
    SDL_Texture* tex_heart    = load_sprite(ren, "data/interface/heart.png", false);
    SDL_Texture* tex_crate    = load_sprite(ren, "data/gfx/crate.bmp", true);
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

    // Music & SFX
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

    // Load all 5 PC binary level scripts (byte-swapped for Wii U PowerPC Big-Endian)
    std::vector<LevelEvent> levels[5];
    for (int i = 0; i < 5; ++i) {
        levels[i] = load_level_dat(asset_path("data/levels/level" + std::to_string(i + 1) + ".dat"));
        std::printf("[INFO] level%d.dat: %zu records\n", i + 1, levels[i].size());
    }

    if (bgm_title) {
        Mix_PlayMusic(bgm_title, -1);
    }

    GameState state = GameState::TITLE;
    int current_level = 0; // 0..4 => Level 1..5
    std::size_t script_idx = 0;
    float script_wait_frames = 0.0f;

    float px = 140.0f, py = SCREEN_H * 0.5f - 24.0f;
    int lives = 3;
    int score = 0;
    int weapon_mode = 0; // 0 = normal, 1 = rapid, 2 = 3-way
    float weapon_timer = 0.0f;
    float fire_cooldown = 0.0f;
    float bg_scroll = 0.0f;
    float invuln_timer = 0.0f;
    float anim_timer = 0.0f;
    float fallback_spawn_timer = 1.2f;
    bool prev_start = false;

    std::vector<Bullet> bullets;
    std::vector<Enemy> enemies;
    std::vector<PowerUp> powerups;
    std::vector<Explosion> explosions;

    auto start_level = [&](int lvl_idx) {
        current_level = lvl_idx % 5;
        script_idx = 0;
        script_wait_frames = 30.0f;
        if (bgm_levels[current_level]) {
            Mix_PlayMusic(bgm_levels[current_level], -1);
        }
    };

    auto reset_game = [&]() {
        px = 140.0f;
        py = SCREEN_H * 0.5f - 24.0f;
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

        bg_scroll += (120.0f + current_level * 20.0f) * dt;
        if (bg_scroll >= SCREEN_W) bg_scroll -= SCREEN_W;
        anim_timer += dt * 10.0f;

        if (state == GameState::TITLE || state == GameState::GAME_OVER) {
            if (in.start_pressed) {
                reset_game();
            }
        } else if (state == GameState::PLAYING) {
            // Player movement
            const float speed = 440.0f;
            px += in.move_x * speed * dt;
            py += in.move_y * speed * dt;
            if (px < 16.0f) px = 16.0f;
            if (px > SCREEN_W - 110.0f) px = SCREEN_W - 110.0f;
            if (py < 16.0f) py = 16.0f;
            if (py > SCREEN_H - 72.0f) py = SCREEN_H - 72.0f;

            if (invuln_timer > 0.0f) invuln_timer -= dt;
            if (fire_cooldown > 0.0f) fire_cooldown -= dt;
            if (weapon_timer > 0.0f) {
                weapon_timer -= dt;
                if (weapon_timer <= 0.0f) weapon_mode = 0;
            }

            if (in.fire && fire_cooldown <= 0.0f) {
                if (weapon_mode == 2) {
                    // 3-way spread
                    bullets.push_back({px + 78.0f, py + 22.0f, 880.0f,   0.0f, false, true});
                    bullets.push_back({px + 74.0f, py + 16.0f, 840.0f, -190.0f, false, true});
                    bullets.push_back({px + 74.0f, py + 28.0f, 840.0f,  190.0f, false, true});
                    fire_cooldown = 0.16f;
                } else {
                    bullets.push_back({px + 78.0f, py + 22.0f, 900.0f, 0.0f, false, true});
                    fire_cooldown = (weapon_mode == 1) ? 0.075f : 0.14f;
                }
                if (sfx_bullet) Mix_PlayChannel(-1, sfx_bullet, 0);
            }

            // Execute PC level*.dat script sequentially:
            // r[0] = delay_frames, r[1] = opcode (1=WAIT, 21=SPAWN_ENEMY, 22=SPAWN_GROUP)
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
                        // Scale down long waits slightly for snappy arcade pacing
                        script_wait_frames += static_cast<float>(delay) * 0.65f;
                    }
                    if (ev.type_id == 21 || ev.type_id == 22) {
                        int kind = std::abs(ev.p[0]) % 3;
                        float spawn_y = 70.0f + static_cast<float>(std::rand() % (SCREEN_H - 160));
                        if (ev.p[2] > 40 && ev.p[2] < SCREEN_H - 80) {
                            spawn_y = static_cast<float>(ev.p[2]);
                        }
                        int count = (ev.type_id == 22) ? 2 : 1;
                        for (int c = 0; c < count; ++c) {
                            int hp = (kind == 2) ? 3 : (kind == 1 ? 2 : 1);
                            float evx = -210.0f - (kind * 35.0f) - (current_level * 15.0f);
                            enemies.push_back({
                                SCREEN_W + 40.0f + c * 75.0f,
                                spawn_y + (c * 28.0f - (count > 1 ? 14.0f : 0.0f)),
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

            // Fallback wave if script has a long scenery-only gap
            fallback_spawn_timer -= dt;
            if (fallback_spawn_timer <= 0.0f) {
                int kind = std::rand() % 3;
                float spawn_y = 80.0f + (std::rand() % (SCREEN_H - 180));
                int hp = (kind == 2) ? 3 : (kind == 1 ? 2 : 1);
                enemies.push_back({
                    SCREEN_W + 40.0f, spawn_y,
                    -220.0f - kind * 30.0f, 0.0f, hp, kind,
                    static_cast<float>(std::rand() % 628) / 100.0f,
                    1.5f, true
                });
                fallback_spawn_timer = 1.4f;
            }

            // Update bullets
            for (auto& b : bullets) {
                if (!b.active) continue;
                b.x += b.vx * dt;
                b.y += b.vy * dt;
                if (b.x > SCREEN_W + 40.0f || b.x < -40.0f || b.y < -40.0f || b.y > SCREEN_H + 40.0f) {
                    b.active = false;
                }
                if (b.from_enemy && invuln_timer <= 0.0f &&
                    rects_overlap(b.x, b.y, 16, 12, px + 10, py + 10, 60, 30)) {
                    b.active = false;
                    explosions.push_back({px, py, 0.45f, true});
                    if (sfx_expl[0]) Mix_PlayChannel(-1, sfx_expl[0], 0);
                    lives--;
                    invuln_timer = 2.0f;
                    if (lives <= 0) {
                        state = GameState::GAME_OVER;
                        if (bgm_title) Mix_PlayMusic(bgm_title, -1);
                    }
                }
            }

            // Update enemies + collisions
            for (auto& en : enemies) {
                if (!en.active) continue;
                en.phase += dt * 3.0f;
                en.x += en.vx * dt;
                en.y += std::sin(en.phase) * 70.0f * dt;
                en.fire_timer -= dt;
                if (en.fire_timer <= 0.0f && en.x < SCREEN_W - 80.0f && en.x > 180.0f) {
                    if (en.kind >= 1) {
                        bullets.push_back({en.x - 10.0f, en.y + 20.0f, -430.0f, 0.0f, true, true});
                        if (sfx_enemy_bullet) Mix_PlayChannel(-1, sfx_enemy_bullet, 0);
                    }
                    en.fire_timer = 1.8f + (std::rand() % 120) / 100.0f;
                }
                if (en.x < -120.0f) en.active = false;

                for (auto& b : bullets) {
                    if (!b.active || b.from_enemy) continue;
                    if (rects_overlap(b.x, b.y, 26, 12, en.x, en.y, 68, 48)) {
                        b.active = false;
                        en.hp--;
                        if (en.hp <= 0) {
                            en.active = false;
                            score += (en.kind + 1) * 100;
                            explosions.push_back({en.x + 12.0f, en.y, 0.32f, true});
                            int s_idx = std::rand() % 3;
                            if (sfx_expl[s_idx]) Mix_PlayChannel(-1, sfx_expl[s_idx], 0);
                            if ((std::rand() % 100) < 16) {
                                powerups.push_back({en.x, en.y + 10.0f, -140.0f, std::rand() % 2, true});
                            }
                            break;
                        }
                    }
                }

                if (en.active && invuln_timer <= 0.0f &&
                    rects_overlap(px + 8, py + 8, 64, 34, en.x + 6, en.y + 6, 56, 36)) {
                    en.active = false;
                    explosions.push_back({px, py, 0.45f, true});
                    if (sfx_expl[0]) Mix_PlayChannel(-1, sfx_expl[0], 0);
                    lives--;
                    invuln_timer = 2.0f;
                    if (lives <= 0) {
                        state = GameState::GAME_OVER;
                        if (bgm_title) Mix_PlayMusic(bgm_title, -1);
                    }
                }
            }

            // Update power-ups
            for (auto& pu : powerups) {
                if (!pu.active) continue;
                pu.x += pu.vx * dt;
                if (pu.x < -60.0f) pu.active = false;
                if (rects_overlap(pu.x, pu.y, 38, 38, px, py, 84, 50)) {
                    pu.active = false;
                    weapon_mode = (pu.kind == 0) ? 1 : 2;
                    weapon_timer = 12.0f;
                    score += 250;
                    if (sfx_powerup) Mix_PlayChannel(-1, sfx_powerup, 0);
                    if (pu.kind == 0 && sfx_rapid) Mix_PlayChannel(-1, sfx_rapid, 0);
                    if (pu.kind == 1 && sfx_3way) Mix_PlayChannel(-1, sfx_3way, 0);
                }
            }

            // Update explosions
            for (auto& ex : explosions) {
                if (!ex.active) continue;
                ex.timer -= dt;
                if (ex.timer <= 0.0f) ex.active = false;
            }
        }

        // -------------------------
        // Render
        // -------------------------
        SDL_SetRenderDrawColor(ren, 18, 22, 38, 255);
        SDL_RenderClear(ren);

        if (tex_bg_stars) {
            SDL_Rect r1{-static_cast<int>(bg_scroll), 0, SCREEN_W, SCREEN_H};
            SDL_Rect r2{SCREEN_W - static_cast<int>(bg_scroll), 0, SCREEN_W, SCREEN_H};
            SDL_RenderCopy(ren, tex_bg_stars, nullptr, &r1);
            SDL_RenderCopy(ren, tex_bg_stars, nullptr, &r2);
        }
        if (tex_bg_dune) {
            int dune_x = static_cast<int>(bg_scroll * 1.5f) % SCREEN_W;
            SDL_Rect d1{-dune_x, SCREEN_H - 180, SCREEN_W, 180};
            SDL_Rect d2{SCREEN_W - dune_x, SCREEN_H - 180, SCREEN_W, 180};
            SDL_RenderCopy(ren, tex_bg_dune, nullptr, &d1);
            SDL_RenderCopy(ren, tex_bg_dune, nullptr, &d2);
        }

        if (state == GameState::TITLE) {
            if (tex_logo) {
                SDL_Rect lr{SCREEN_W / 2 - 260, 120, 520, 240};
                SDL_RenderCopy(ren, tex_logo, nullptr, &lr);
            } else {
                draw_text_centered(ren, "PLATYPUS 2 WII U", SCREEN_W, 200, 7, 255, 210, 60);
            }
            if ((SDL_GetTicks() / 500) % 2 == 0) {
                draw_text_centered(ren, "PRESS A OR + TO START", SCREEN_W, 460, 4, 255, 255, 255);
            }
            draw_text_centered(ren, "V0.2 HOMEBREW PORT", SCREEN_W, 650, 2, 160, 190, 220);
        } else {
            // Animated player ship
            bool visible = (invuln_timer <= 0.0f) || ((static_cast<int>(invuln_timer * 10) % 2) == 0);
            if (visible && state == GameState::PLAYING) {
                int pframe = static_cast<int>(anim_timer) % 3;
                SDL_Texture* pt = tex_player[pframe] ? tex_player[pframe] : tex_player[0];
                SDL_Rect pr{static_cast<int>(px), static_cast<int>(py), 84, 50};
                if (pt) {
                    SDL_RenderCopy(ren, pt, nullptr, &pr);
                } else {
                    SDL_SetRenderDrawColor(ren, 90, 220, 255, 255);
                    SDL_RenderFillRect(ren, &pr);
                }
            }

            // Bullets
            for (const auto& b : bullets) {
                if (!b.active) continue;
                SDL_Rect br{static_cast<int>(b.x), static_cast<int>(b.y),
                            b.from_enemy ? 18 : 28, b.from_enemy ? 14 : 12};
                SDL_Texture* bt = b.from_enemy ? tex_enemy_bullet : tex_bullet;
                if (bt) {
                    SDL_RenderCopy(ren, bt, nullptr, &br);
                } else {
                    SDL_SetRenderDrawColor(ren, b.from_enemy ? 255 : 255,
                                           b.from_enemy ? 80 : 240,
                                           b.from_enemy ? 80 : 90, 255);
                    SDL_RenderFillRect(ren, &br);
                }
            }

            // Power-ups
            for (const auto& pu : powerups) {
                if (!pu.active) continue;
                SDL_Rect pr{static_cast<int>(pu.x), static_cast<int>(pu.y), 40, 40};
                if (tex_crate) {
                    SDL_RenderCopy(ren, tex_crate, nullptr, &pr);
                } else {
                    SDL_SetRenderDrawColor(ren, pu.kind == 0 ? 80 : 255, 230, 80, 255);
                    SDL_RenderFillRect(ren, &pr);
                }
            }

            // Enemies
            for (const auto& en : enemies) {
                if (!en.active) continue;
                SDL_Rect er{static_cast<int>(en.x), static_cast<int>(en.y), 74, 52};
                SDL_Texture* et = tex_enemy[en.kind];
                if (et) {
                    SDL_RenderCopy(ren, et, nullptr, &er);
                } else {
                    SDL_SetRenderDrawColor(ren, 240, 80, 90, 255);
                    SDL_RenderFillRect(ren, &er);
                }
            }

            // Explosions
            for (const auto& ex : explosions) {
                if (!ex.active) continue;
                int sz = static_cast<int>(40 + (0.45f - ex.timer) * 140);
                SDL_SetRenderDrawColor(ren, 255, 160, 40, 220);
                SDL_Rect xr{static_cast<int>(ex.x), static_cast<int>(ex.y), sz, sz};
                SDL_RenderFillRect(ren, &xr);
            }

            // HUD: hearts, level, score, weapon status
            for (int i = 0; i < lives; ++i) {
                SDL_Rect hr{28 + i * 44, 24, 34, 34};
                if (tex_heart) {
                    SDL_RenderCopy(ren, tex_heart, nullptr, &hr);
                } else {
                    SDL_SetRenderDrawColor(ren, 255, 70, 90, 255);
                    SDL_RenderFillRect(ren, &hr);
                }
            }
            draw_text(ren, "LV:" + std::to_string(current_level + 1), 220, 28, 3, 255, 255, 255);
            draw_text(ren, "SCORE:" + std::to_string(score), 940, 28, 3, 255, 230, 90);
            if (weapon_mode == 1) {
                draw_text(ren, "RAPID", 560, 28, 3, 90, 240, 255);
            } else if (weapon_mode == 2) {
                draw_text(ren, "3-WAY", 560, 28, 3, 255, 180, 60);
            }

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

    if (tex_bg_stars) SDL_DestroyTexture(tex_bg_stars);
    if (tex_bg_dune)  SDL_DestroyTexture(tex_bg_dune);
    if (tex_logo)     SDL_DestroyTexture(tex_logo);
    if (tex_heart)    SDL_DestroyTexture(tex_heart);
    if (tex_crate)    SDL_DestroyTexture(tex_crate);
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
