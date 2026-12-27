#pragma once
#include <SDL.h>
#include <SDL_image.h>
#include <string>
#include <cstdint>

// Real Platypus 2 PC clay bitmap font renderer using data/font/font.png
// Verified layout: 253x253 RGBA, 11x11 grid of 23x23 pixel glyph cells.
struct ClayFont {
    SDL_Texture* tex = nullptr;
    SDL_Texture* shadow_tex = nullptr;
    static constexpr int CELL = 23;
    static constexpr int COLS = 11;

    bool loaded() const { return tex != nullptr; }

    void load(SDL_Renderer* r, const std::string& path) {
        close();
        SDL_Surface* surf = IMG_Load(path.c_str());
        if (!surf) return;
        tex = SDL_CreateTextureFromSurface(r, surf);
        if (tex) SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);

        // Create dark silhouette copy for crisp black clay outlines/shadows
        SDL_Surface* sh = SDL_ConvertSurfaceFormat(surf, SDL_PIXELFORMAT_RGBA8888, 0);
        if (sh) {
            Uint32* px = static_cast<Uint32*>(sh->pixels);
            int total = sh->w * sh->h;
            for (int i = 0; i < total; ++i) {
                Uint8 rr = 0, gg = 0, bb = 0, aa = 0;
                SDL_GetRGBA(px[i], sh->format, &rr, &gg, &bb, &aa);
                px[i] = SDL_MapRGBA(sh->format, 10, 10, 14, aa);
            }
            shadow_tex = SDL_CreateTextureFromSurface(r, sh);
            if (shadow_tex) SDL_SetTextureBlendMode(shadow_tex, SDL_BLENDMODE_BLEND);
            SDL_FreeSurface(sh);
        }
        SDL_FreeSurface(surf);
    }

    void close() {
        if (tex) { SDL_DestroyTexture(tex); tex = nullptr; }
        if (shadow_tex) { SDL_DestroyTexture(shadow_tex); shadow_tex = nullptr; }
    }

    static int glyph_index(char ch) {
        // Exact order verified from data/font/font.png (rows 0..7)
        static const char* map =
            "ABCDEFGHIJK"   // row 0: 0..10
            "LMNOPQRSTUV"   // row 1: 11..21
            "WXYZ0123456"   // row 2: 22..32
            "789@!()+?.\""  // row 3: 33..43
            "\"%$c-:=,abc"  // row 4: 44..54 (47 is cent)
            "defghijklmn"   // row 5: 55..65
            "opqrstuvwxy"   // row 6: 66..76
            "z";            // row 7: 77
        if (ch == ' ') return -1;
        if (ch == 'c' && false) return 54;
        // Exact lookup: check uppercase, digits, symbols, lowercase
        for (int i = 0; i <= 77; ++i) {
            if (i == 47) continue; // cent symbol slot
            if (map[i] == ch) return i;
        }
        return -1;
    }

    int measure_width(const std::string& text, float scale) const {
        int step = static_cast<int>(17.5f * scale);
        int sp = static_cast<int>(11.0f * scale);
        int w = 0;
        for (char c : text) {
            if (c == ' ') w += sp;
            else w += step;
        }
        return w;
    }

    void draw(SDL_Renderer* r, const std::string& text, int x, int y, float scale,
              Uint8 cr, Uint8 cg, Uint8 cb, bool center_x = false, int screen_w = 1280) const {
        if (!tex || text.empty()) return;
        int gw = static_cast<int>(CELL * scale);
        int gh = static_cast<int>(CELL * scale);
        int step = static_cast<int>(17.5f * scale);
        int sp = static_cast<int>(11.0f * scale);
        int dx = center_x ? (screen_w - measure_width(text, scale)) / 2 : x;
        int sh_off = std::max(2, static_cast<int>(2.2f * scale));

        SDL_SetTextureColorMod(tex, cr, cg, cb);
        for (char c : text) {
            if (c == ' ') {
                dx += sp;
                continue;
            }
            int idx = glyph_index(c);
            if (idx < 0) {
                dx += sp;
                continue;
            }
            int col = idx % COLS;
            int row = idx / COLS;
            SDL_Rect src{col * CELL, row * CELL, CELL, CELL};
            if (shadow_tex) {
                SDL_Rect sdst{dx + sh_off, y + sh_off, gw, gh};
                SDL_RenderCopy(r, shadow_tex, &src, &sdst);
            }
            SDL_Rect dst{dx, y, gw, gh};
            SDL_RenderCopy(r, tex, &src, &dst);
            dx += step;
        }
    }
};
