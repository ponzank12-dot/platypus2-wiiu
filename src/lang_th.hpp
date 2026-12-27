#pragma once
#include <SDL.h>
#include <SDL_ttf.h>
#include <string>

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
    inline constexpr UiText MENU_MUSIC      = { "เสียงเพลง", "MUSIC" };
    inline constexpr UiText ON              = { "เปิด", "ON" };
    inline constexpr UiText OFF             = { "ปิด", "OFF" };
    inline constexpr UiText MENU_EXIT       = { "ออกเกม", "EXIT" };

    // Ship select
    inline constexpr UiText SHIP_TITLE      = { "เลือกแบบอาวุธยาน", "SELECT SHIP CONFIG" };
    inline constexpr UiText SHIP_TYPE[4]    = {
        { "แบบที่ 1: กระสุนคู่",       "TYPE-1: TWIN SHOT" },
        { "แบบที่ 2: กระสุน 3 ทาง",    "TYPE-2: 3-WAY SPREAD" },
        { "แบบที่ 3: ยิงรัว",          "TYPE-3: RAPID FIRE" },
        { "แบบที่ 4: กระสุนพลังสูง",   "TYPE-4: HEAVY PULSE" }
    };
    inline constexpr UiText SHIP_HINT       = { "ขึ้น/ลง: เลือก   A: เข้าเล่น   B: กลับ", "UP/DOWN: SELECT  A: PLAY  B: BACK" };

    // HUD / Gameplay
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
}

struct ThaiFont {
    TTF_Font* big = nullptr;
    TTF_Font* med = nullptr;
    TTF_Font* sm  = nullptr;

    bool loaded() const { return med != nullptr; }

    void load(const std::string& path) {
        close();
        big = TTF_OpenFont(path.c_str(), 48);
        med = TTF_OpenFont(path.c_str(), 28);
        sm  = TTF_OpenFont(path.c_str(), 20);
    }

    void close() {
        if (big) { TTF_CloseFont(big); big = nullptr; }
        if (med) { TTF_CloseFont(med); med = nullptr; }
        if (sm)  { TTF_CloseFont(sm);  sm  = nullptr; }
    }

    void draw(SDL_Renderer* r, TTF_Font* f, const std::string& utf8,
              int x, int y, SDL_Color col, bool center_x = false, int screen_w = 1280) const {
        if (!f || utf8.empty()) return;
        SDL_Color shadow{12, 16, 28, 230};
        SDL_Surface* sh = TTF_RenderUTF8_Blended(f, utf8.c_str(), shadow);
        SDL_Surface* fg = TTF_RenderUTF8_Blended(f, utf8.c_str(), col);
        if (!fg) {
            if (sh) SDL_FreeSurface(sh);
            return;
        }
        int dx = center_x ? (screen_w - fg->w) / 2 : x;
        if (sh) {
            SDL_Texture* sht = SDL_CreateTextureFromSurface(r, sh);
            if (sht) {
                SDL_Rect dst{dx + 2, y + 2, sh->w, sh->h};
                SDL_RenderCopy(r, sht, nullptr, &dst);
                SDL_DestroyTexture(sht);
            }
            SDL_FreeSurface(sh);
        }
        SDL_Texture* fgt = SDL_CreateTextureFromSurface(r, fg);
        if (fgt) {
            SDL_Rect dst{dx, y, fg->w, fg->h};
            SDL_RenderCopy(r, fgt, nullptr, &dst);
            SDL_DestroyTexture(fgt);
        }
        SDL_FreeSurface(fg);
    }
};
