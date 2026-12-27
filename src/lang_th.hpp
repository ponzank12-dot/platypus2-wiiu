#pragma once
#include <SDL.h>
#include <SDL_ttf.h>
#include <string>

// Centralized UI strings (Thai UTF-8 + English fallback when font_th.ttf is missing)
struct UiText {
    const char* th;
    const char* en;
};

namespace Lang {
    inline constexpr UiText PRESS_START = { "กด A หรือ + เพื่อเริ่มเกม", "PRESS A OR + TO START" };
    inline constexpr UiText LEVEL       = { "ด่าน", "LV" };
    inline constexpr UiText SCORE       = { "คะแนน", "SCORE" };
    inline constexpr UiText RAPID       = { "ปืนรัว", "RAPID" };
    inline constexpr UiText THREE_WAY   = { "ปืน 3 ทาง", "3-WAY" };
    inline constexpr UiText BOSS        = { "บอส!", "BOSS!" };
    inline constexpr UiText GAME_OVER   = { "จบเกม", "GAME OVER" };
    inline constexpr UiText RETRY       = { "กด A หรือ + เพื่อเล่นใหม่", "PRESS A OR + TO RETRY" };
    inline constexpr UiText FONT_OK     = { "โหมดภาษาไทยพร้อมใช้งาน (v0.6)", "V0.6 THAI FONT OK" };
    inline constexpr UiText FONT_MISS   = { "V0.6 (ใส่ font_th.ttf เพื่อเปิดภาษาไทย)", "V0.6 ADD font_th.ttf FOR THAI" };
}

struct ThaiFont {
    TTF_Font* big = nullptr;
    TTF_Font* med = nullptr;
    TTF_Font* sm  = nullptr;

    bool loaded() const { return med != nullptr; }

    void load(const std::string& path) {
        close();
        big = TTF_OpenFont(path.c_str(), 52);
        med = TTF_OpenFont(path.c_str(), 30);
        sm  = TTF_OpenFont(path.c_str(), 22);
    }

    void close() {
        if (big) { TTF_CloseFont(big); big = nullptr; }
        if (med) { TTF_CloseFont(med); med = nullptr; }
        if (sm)  { TTF_CloseFont(sm);  sm  = nullptr; }
    }

    void draw(SDL_Renderer* r, TTF_Font* f, const std::string& utf8,
              int x, int y, SDL_Color col, bool center_x = false, int screen_w = 1280) const {
        if (!f || utf8.empty()) return;
        // Subtle drop shadow for readability over bright clay skies
        SDL_Color shadow{12, 16, 28, 220};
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
