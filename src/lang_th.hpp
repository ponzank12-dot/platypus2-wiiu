#pragma once
#include <cstdint>
#include <SDL.h>
#include <SDL_ttf.h>
#include <string>
#include <unordered_map>

struct UiText {
    const char* th;
    const char* en;
};

namespace Lang {
    // Title menu
    inline constexpr UiText MENU_START      = { "เริ่มเกม", "START GAME" };
    inline constexpr UiText MENU_DIFF       = { "ความยาก", "DIFFICULTY" };
    inline constexpr UiText DIFF_EASY       = { "ง่าย", "EASY" };
    inline constexpr UiText DIFF_NORMAL     = { "ปกติ", "NORMAL" };
    inline constexpr UiText DIFF_HARD       = { "ยาก", "HARD" };
    inline constexpr UiText MENU_AUTO_FIRE  = { "ยิงออโต้", "AUTO FIRE" };
    inline constexpr UiText MENU_MUSIC      = { "เสียงเพลง", "MUSIC" };
    inline constexpr UiText ON              = { "เปิด", "ON" };
    inline constexpr UiText OFF             = { "ปิด", "OFF" };
    inline constexpr UiText MENU_EXIT       = { "ออกเกม", "EXIT" };

    // Level select
    inline constexpr UiText LEVEL_SELECT_TITLE = { "เลือกด่านเริ่มต้น", "SELECT STARTING LEVEL" };
    inline constexpr UiText LEVEL_SELECT_HINT  = { "ซ้าย/ขวา/ขึ้น/ลง: เลือกด่าน   A: ถัดไป   B: กลับ", "ARROWS: SELECT LEVEL  A: NEXT  B: BACK" };

    // Ship select
    inline constexpr UiText SHIP_TITLE      = { "เลือกแบบอาวุธยาน", "SELECT SHIP CONFIGURATION" };
    inline constexpr UiText SHIP_MODEL      = { "F-27 \"Platypus\"", "F-27 \"Platypus\"" };
    inline constexpr UiText SHIP_TYPE[4]    = {
        { "TYPE-1: กระสุนคู่",       "TYPE-1" },
        { "TYPE-2: กระสุน 3 ทาง",    "TYPE-2" },
        { "TYPE-3: ยิงรัว",          "TYPE-3" },
        { "TYPE-4: กระสุนพลังสูง",   "TYPE-4" }
    };
    inline constexpr UiText SHIP_HINT       = { "ขึ้น/ลง: เลือก   A: เข้าเล่น   B: กลับ", "UP/DOWN: SELECT  A: PLAY  B: BACK" };

    // HUD / Gameplay
    inline constexpr UiText AREA            = { "ด่าน", "AREA" };
    inline constexpr UiText LEVEL           = { "ด่าน", "LV" };
    inline constexpr UiText SCORE           = { "คะแนน", "SCORE" };
    inline constexpr UiText RAPID           = { "ปืนรัว", "RAPID" };
    inline constexpr UiText THREE_WAY       = { "ปืน 3 ทาง", "3-WAY" };
    inline constexpr UiText HEAVY           = { "ปืนหนัก", "HEAVY" };
    inline constexpr UiText BOSS            = { "บอส!", "BOSS!" };
    inline constexpr UiText GAME_OVER       = { "จบเกม", "GAME OVER" };
    inline constexpr UiText RETRY           = { "กด A หรือ + เพื่อเล่นใหม่", "PRESS A OR + TO RETRY" };
    inline constexpr UiText PAUSED          = { "หยุดชั่วคราว", "PAUSED" };
    inline constexpr UiText PAUSE_RESUME    = { "เล่นต่อ", "RESUME" };
    inline constexpr UiText PAUSE_RESTART   = { "เริ่มใหม่", "RESTART" };
    inline constexpr UiText PAUSE_MENU      = { "กลับหน้าเมนู", "MAIN MENU" };
    inline constexpr UiText HIGH_SCORE      = { "สถิติสูงสุด", "HIGH SCORE" };
    inline constexpr UiText VICTORY         = { "ชนะครบ 5 ด่าน!", "VICTORY!" };
    inline constexpr UiText VICTORY_HINT    = { "กด A หรือ + เพื่อกลับหน้าเมนู", "PRESS A OR + FOR MENU" };
    inline constexpr UiText MENU_PLAYERS    = { "ผู้เล่น", "PLAYERS" };
    inline constexpr UiText START_LEVEL     = { "เริ่มด่าน", "START LV" };
    inline constexpr UiText P1_ONLY         = { "1 คน", "1P" };
    inline constexpr UiText P2_COOP         = { "2 คน (GamePad+Pro)", "2P CO-OP" };
    inline constexpr UiText SHIELD_ON       = { "ได้เกราะฟองสบู่!", "SHIELD ACTIVE!" };
    inline constexpr UiText SHIELD_BREAK    = { "เกราะแตก!", "SHIELD BREAK!" };
    inline constexpr UiText BOSS_PROGRESS   = { "ระยะถึงบอส", "TO BOSS" };
    inline constexpr UiText PRESS_FIRE_JOIN = { "ต่อจอย Pro เพื่อร่วมเล่น", "Press FIRE to Join" };
}

struct CachedText {
    SDL_Texture* fg = nullptr;
    SDL_Texture* sh = nullptr;
    int w = 0, h = 0;
};

struct ThaiFont {
    TTF_Font* big = nullptr;
    TTF_Font* med = nullptr;
    TTF_Font* sm  = nullptr;
    mutable std::unordered_map<std::string, CachedText> cache;

    bool loaded() const { return med != nullptr; }

    void load(const std::string& path) {
        close();
        big = TTF_OpenFont(path.c_str(), 48);
        med = TTF_OpenFont(path.c_str(), 28);
        sm  = TTF_OpenFont(path.c_str(), 20);
    }

    void clear_cache() const {
        for (auto& kv : cache) {
            if (kv.second.fg) SDL_DestroyTexture(kv.second.fg);
            if (kv.second.sh) SDL_DestroyTexture(kv.second.sh);
        }
        cache.clear();
    }

    void close() {
        clear_cache();
        if (big) { TTF_CloseFont(big); big = nullptr; }
        if (med) { TTF_CloseFont(med); med = nullptr; }
        if (sm)  { TTF_CloseFont(sm);  sm  = nullptr; }
    }

    void draw(SDL_Renderer* r, TTF_Font* f, const std::string& utf8,
              int x, int y, SDL_Color col, bool center_x = false, int screen_w = 1280) const {
        if (!f || utf8.empty()) return;
        std::string key = std::to_string(reinterpret_cast<uintptr_t>(f)) + "|"
                        + std::to_string(col.r) + "," + std::to_string(col.g) + "," + std::to_string(col.b) + "|"
                        + utf8;
        auto it = cache.find(key);
        if (it == cache.end()) {
            if (cache.size() > 64) clear_cache();
            CachedText ct;
            SDL_Color shadow{12, 16, 28, 235};
            SDL_Surface* sh_s = TTF_RenderUTF8_Blended(f, utf8.c_str(), shadow);
            SDL_Surface* fg_s = TTF_RenderUTF8_Blended(f, utf8.c_str(), col);
            if (!fg_s) {
                if (sh_s) SDL_FreeSurface(sh_s);
                return;
            }
            ct.w = fg_s->w;
            ct.h = fg_s->h;
            ct.fg = SDL_CreateTextureFromSurface(r, fg_s);
            SDL_FreeSurface(fg_s);
            if (sh_s) {
                ct.sh = SDL_CreateTextureFromSurface(r, sh_s);
                SDL_FreeSurface(sh_s);
            }
            it = cache.emplace(key, ct).first;
        }
        int dx = center_x ? (screen_w - it->second.w) / 2 : x;
        if (it->second.sh) {
            SDL_Rect dst{dx + 2, y + 2, it->second.w, it->second.h};
            SDL_RenderCopy(r, it->second.sh, nullptr, &dst);
        }
        if (it->second.fg) {
            SDL_Rect dst{dx, y, it->second.w, it->second.h};
            SDL_RenderCopy(r, it->second.fg, nullptr, &dst);
        }
    }
};
