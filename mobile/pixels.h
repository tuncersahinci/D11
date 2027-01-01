#pragma once
#include <algorithm>
#include <cstring>
#include <string>
#include "screen.h"

// Drawing in the style of the original screen, whose own drawing is private.
struct Pixels {
    static constexpr uint32_t BACK = 0x181a1e, WHITE = 0xe8e6dc, YELLOW = 0xffc24a, GREEN = 0x7be08a, RED = 0xff4d6a, GREY = 0x868a90, DIM = 0x4a4e56;
    uint32_t* to; int W, H;

    void rect(int x, int y, int w, int h, uint32_t c) { for (int b = std::max(0, y); b < std::min(H, y + h); b++) for (int a = std::max(0, x); a < std::min(W, x + w); a++) to[b * W + a] = c; }
    void text(int x, int y, const std::string& s, uint32_t c, int right = 1 << 20) {
        for (char q : s) {
            const uint16_t* g = glyph(q); if (x + g[16] > right) return;
            for (int b = 0; b < 16; b++) for (int a = 0; a < 16; a++) if (g[b] >> a & 1) rect(x + a, y + b, 1, 1, c);
            x += g[16];
        }
    }
    void box(int x, int y, int w, int h, uint32_t edge, uint32_t fill) { rect(x, y, w, h, edge); rect(x + 2, y + 2, w - 4, h - 4, fill); }
    void button(int x, int y, int w, int h, const std::string& s, uint32_t ink, uint32_t fill = 0) { box(x, y, w, h, fill ? fill : ink, fill); text(x + (w - width(s) + 1) / 2, y + (h - 16) / 2, s, fill ? 0 : ink); }
    void gear(int x, int y, int w, int h, uint32_t ink) {      // the button for the settings
        static const char* const G[] = {"....###....", ".##.###.##.", ".#########.", "..#######..", "####...####", "####...####", "####...####", "..#######..", ".#########.", ".##.###.##.", "....###...."};
        box(x, y, w, h, ink, 0); for (int b = 0; b < 11; b++) for (int a = 0; a < 11; a++) if (G[b][a] == '#') rect(x + (w - 11) / 2 + a, y + (h - 11) / 2 + b, 1, 1, ink);
    }
    void opaque() { for (int i = 0; i < W * H; i++) to[i] |= 0xff000000; }
    static int width(const std::string& s) { int w = 0; for (char c : s) w += glyph(c)[16]; return w; }

private:
    static const uint16_t* glyph(char c) { static uint16_t g[95][17]; static bool once = (memcpy(g, FONT, sizeof g), true); (void)once; return g[c < 32 || c > 126 ? '?' - 32 : c - 32]; }
};
