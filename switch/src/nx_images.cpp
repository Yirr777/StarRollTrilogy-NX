// Button pictures. Besides the glyphs in the messages (nx_glyphs.cpp), the game draws the N64 controller's buttons in
// pictures of their own: the minigame instructions' START button and their NEXT and PRACTICE bars, buttons shown in
// minigames, a picture of the controller. Each is a sprite file of the game's file system. Before the game starts
// (from nx_game_on_init, nx_glyphs.cpp) each one listed below is copied past the end of the ROM, as 16-bit colour
// (RGBA5551, a format the game's sprites have too, so any colour can be drawn), and its file system entry pointed at the
// copy. The button in it is then drawn over, by code (no picture of Nintendo's), as the wanted controller's
// (nx_prompts_wanted): a Switch controller's, a GameCube controller's, or the game's own picture for Original. The copy
// in the ROM is redrawn when the wanted set changes, and so is the one in RAM while the game holds it.
//
// Where the button is in a picture is found by its colour (the C buttons are orange, A blue, B green, Start red, R and Z
// grey), so the list gives only the file and what the button is.

#include <switch.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#include "librecomp/game.hpp"
#include "nx_controllers.h"

namespace {
    // The North American ROM's file system (as nx_glyphs.cpp's MainFs).
    constexpr uint32_t MainFs = 0x557E20;
    constexpr uint32_t RdramSize = 0x800000;

    // What a picture shows. Find: how the button is found in it.
    enum class Role { A, B, Z, R, L, Start, CUp, CDown, CLeft, CRight, Stick, CStick, Controller };
    enum class Find {
        Whole,   // the whole picture is the button: drawn anew over a clear picture
        Orange,  // a C button inside a bar: its orange pixels
        Grey,    // R or Z inside a bar: its grey pixels
        Blue,    // A: its blue pixels
        Green,   // B: its green pixels
        Red,     // Start: its red pixels
        DarkGrey,  // the Control Stick: its dark grey pixels (its whole grey part is drawn over)
        Rect,    // the rectangle given
    };
    // A button in a picture: the file, the frame (-1 for every frame), what it is, how it is found. A file may be listed
    // more than once, for buttons in different frames or two buttons in one.
    struct Swap {
        uint32_t dir, file;
        int frame;
        Role role;
        Find find;
        int x = 0, y = 0, w = 0, h = 0;  // Find::Rect; for a colour, where to look (all the picture if w is 0)
    };

    // Mario Party 3's pictures. (SWAPS-BEGIN)
    const Swap Swaps[] = {
        { 23, 9, 2, Role::Start, Find::Red, 10, 0, 30, 22 },   // minigame instructions: START (its third frame)
        { 23, 10, 2, Role::R, Find::Grey },               // PRACTICE (its third frame)
        { 23, 15, 2, Role::R, Find::Grey },               // QUIT (its third frame)
        { 23, 11, -1, Role::CRight, Find::Orange },       // NEXT
        { 19, 251, -1, Role::A, Find::Whole },
        { 40, 26, -1, Role::A, Find::Whole },
        { 40, 19, -1, Role::A, Find::Blue },              // A in a speech bubble
        { 40, 20, -1, Role::B, Find::Green },             // B in a speech bubble
        { 40, 21, -1, Role::Stick, Find::DarkGrey },      // the Control Stick + A
        { 40, 21, -1, Role::A, Find::Blue },
        { 40, 22, -1, Role::Stick, Find::DarkGrey },
        { 40, 22, -1, Role::A, Find::Blue },
        { 40, 23, -1, Role::Stick, Find::DarkGrey },      // the Control Stick + B
        { 40, 23, -1, Role::B, Find::Green },
        { 40, 24, -1, Role::Stick, Find::DarkGrey },
        { 40, 24, -1, Role::B, Find::Green },
        { 39, 8, -1, Role::Stick, Find::DarkGrey },       // the Control Stick in an arrow
        { 39, 9, -1, Role::Stick, Find::DarkGrey },
        { 39, 10, -1, Role::Stick, Find::DarkGrey },
        { 39, 11, -1, Role::Stick, Find::DarkGrey },
        { 19, 140, -1, Role::Controller, Find::Whole },   // the controller (options)
        { 19, 170, -1, Role::Controller, Find::Whole },
    };
    // (SWAPS-END)

    struct Rgba { uint8_t r, g, b, a; };

    uint32_t be32(std::span<const uint8_t> b, size_t at) {
        return (uint32_t)b[at] << 24 | (uint32_t)b[at + 1] << 16 | (uint32_t)b[at + 2] << 8 | b[at + 3];
    }
    void put32(std::vector<uint8_t>& b, size_t at, uint32_t v) {
        b[at] = v >> 24; b[at + 1] = v >> 16; b[at + 2] = v >> 8; b[at + 3] = v;
    }
    Rgba from5551(uint16_t v) {
        return { (uint8_t)(((v >> 11) & 31) * 255 / 31), (uint8_t)(((v >> 6) & 31) * 255 / 31),
                 (uint8_t)(((v >> 1) & 31) * 255 / 31), (uint8_t)((v & 1) ? 255 : 0) };
    }
    uint16_t to5551(Rgba c) {
        return (uint16_t)(((c.r * 31 + 127) / 255) << 11 | ((c.g * 31 + 127) / 255) << 6 | ((c.b * 31 + 127) / 255) << 1
                          | (c.a >= 128 ? 1 : 0));
    }

    // The file system's LZSS (DecodeData's type 1), as nx_glyphs.cpp's.
    std::vector<uint8_t> unpack_lz(std::span<const uint8_t> src, size_t at, size_t size) {
        std::vector<uint8_t> out;
        out.reserve(size);
        uint8_t win[1024] = {};
        size_t wp = 0x3BE, i = at;
        while (out.size() < size && i < src.size()) {
            const uint8_t flags = src[i++];
            for (int bit = 0; bit < 8 && out.size() < size && i < src.size(); bit++) {
                if (flags & (1 << bit)) {
                    const uint8_t c = src[i++];
                    out.push_back(c);
                    win[wp] = c;
                    wp = (wp + 1) & 0x3FF;
                } else {
                    if (i + 1 >= src.size())
                        return {};
                    const uint8_t b1 = src[i], b2 = src[i + 1];
                    i += 2;
                    const size_t off = b1 | ((b2 & 0xC0) << 2), n = (b2 & 0x3F) + 3;
                    for (size_t k = 0; k < n && out.size() < size; k++) {
                        const uint8_t c = win[(off + k) & 0x3FF];
                        out.push_back(c);
                        win[wp] = c;
                        wp = (wp + 1) & 0x3FF;
                    }
                }
            }
        }
        return out;
    }
    std::vector<uint8_t> unpack_file(std::span<const uint8_t> file) {
        if (file.size() < 8)
            return {};
        const uint32_t size = be32(file, 0), comp = be32(file, 4);
        std::vector<uint8_t> out;
        if (comp == 0 && 8 + size <= file.size())
            out.assign(file.begin() + 8, file.begin() + 8 + size);
        else if (comp == 1)
            out = unpack_lz(file, 8, size);
        return out.size() == size ? out : std::vector<uint8_t>{};
    }

    // One frame of a picture: its size, where its pixels are in the copy, the game's own pixels.
    struct Frame {
        int w = 0, h = 0;
        size_t at = 0;              // in the copy (from the file's start)
        std::vector<Rgba> original;
    };
    struct Picture {
        uint32_t dir = 0, file = 0;
        std::vector<const Swap *> swaps;
        std::vector<Frame> frames;
        size_t rom_file = 0;        // where the copy's data starts in the ROM
        uint32_t header[4] = {};    // the copy's first words, to find it in RAM
        uint32_t ram_at = 0;        // its RAM address (0x80xxxxxx), 0 while not found
    };
    std::vector<Picture> pictures;
    std::string applied = "?";
    u64 last_look = 0;

    // The game's sprite file: the frames' table at word 0 (12 bytes a frame: pixels' offset, width << 16 | height),
    // the pixels from word 2, the palette at word 3, the format in word 6 (bits per pixel in bits 16-23, colours in
    // 8-15). Gives the frames as colours, or none for a format not drawn here.
    bool read_sprite(const std::vector<uint8_t>& d, std::vector<Frame>& frames) {
        if (d.size() < 0x2C || be32(d, 0) != 0x20)
            return false;
        const uint32_t table = be32(d, 0), end_table = be32(d, 4), palette = be32(d, 12), format = be32(d, 24);
        const uint32_t bpp = (format >> 16) & 0xFF, colours = (format >> 8) & 0xFF;
        if ((format >> 24) != 0 || end_table <= table || (end_table - table) % 12 != 0 || end_table > d.size())
            return false;
        if (bpp != 4 && bpp != 8 && bpp != 16)
            return false;
        std::vector<Rgba> pal;
        if (bpp != 16) {
            const uint32_t n = colours ? colours : (bpp == 8 ? 256 : 16);
            for (uint32_t i = 0; i < n && palette + 2 * i + 2 <= d.size(); i++)
                pal.push_back(from5551((uint16_t)(d[palette + 2 * i] << 8 | d[palette + 2 * i + 1])));
        }
        for (uint32_t e = table; e < end_table; e += 12) {
            Frame f;
            const uint32_t off = be32(d, e), wh = be32(d, e + 4);
            f.w = (int)(wh >> 16);
            f.h = (int)(wh & 0xFFFF);
            if (f.w <= 0 || f.h <= 0 || f.w > 320 || f.h > 240)
                return false;
            const size_t bytes = bpp == 4 ? ((size_t)f.w * f.h + 1) / 2 : (size_t)f.w * f.h * (bpp / 8);
            if (off + bytes > d.size())
                return false;
            f.original.resize((size_t)f.w * f.h);
            for (int i = 0; i < f.w * f.h; i++) {
                if (bpp == 16) {
                    f.original[i] = from5551((uint16_t)(d[off + 2 * i] << 8 | d[off + 2 * i + 1]));
                } else {
                    const uint32_t v = bpp == 8 ? d[off + i] : ((i & 1) ? d[off + i / 2] & 15 : d[off + i / 2] >> 4);
                    f.original[i] = v < pal.size() ? pal[v] : Rgba{ 0, 0, 0, 0 };
                }
            }
            frames.push_back(std::move(f));
        }
        return !frames.empty();
    }

    // ---- Drawing -----------------------------------------------------------------------------------------------

    struct Canvas {
        std::vector<Rgba>& px;
        int w, h;
        void set(int x, int y, Rgba c) {
            if (x >= 0 && y >= 0 && x < w && y < h)
                px[(size_t)y * w + x] = c;
        }
        Rgba get(int x, int y) const {
            return (x >= 0 && y >= 0 && x < w && y < h) ? px[(size_t)y * w + x] : Rgba{ 0, 0, 0, 0 };
        }
    };

    // Letters of 3x5 and 5x7 pixels, rows from the top, bit 0 the rightmost column.
    struct Letter { char c; uint8_t small[5]; uint8_t big[7]; };
    const Letter Letters[] = {
        { 'A', { 2, 5, 7, 5, 5 }, { 14, 17, 17, 31, 17, 17, 17 } },
        { 'B', { 6, 5, 6, 5, 6 }, { 30, 17, 17, 30, 17, 17, 30 } },
        { 'L', { 4, 4, 4, 4, 7 }, { 16, 16, 16, 16, 16, 16, 31 } },
        { 'R', { 6, 5, 6, 5, 5 }, { 30, 17, 17, 30, 20, 18, 17 } },
        { 'Z', { 7, 1, 2, 4, 7 }, { 31, 1, 2, 4, 8, 16, 31 } },
        { '+', { 0, 2, 7, 2, 0 }, { 0, 4, 4, 31, 4, 4, 0 } },
    };

    void draw_text(Canvas& cv, const char *text, int cx, int cy, int box_h, Rgba ink, int box_w = 0) {
        const bool big = box_h >= 13;
        const int lw = big ? 5 : 3, lh = big ? 7 : 5;
        int scale = big ? std::max(1, (int)std::lround(box_h * 0.5 / lh)) : 1;
        const int n = (int)strlen(text);
        while (box_w > 0 && scale > 1 && n * lw * scale + (n - 1) * scale > box_w * 4 / 5)
            scale--;  // a narrow box: smaller letters
        const int total = n * lw * scale + (n - 1) * scale;
        int x0 = cx - total / 2, y0 = cy - lh * scale / 2;
        for (int k = 0; k < n; k++) {
            const Letter *l = nullptr;
            for (const Letter& L : Letters)
                if (L.c == text[k])
                    l = &L;
            if (l != nullptr) {
                for (int r = 0; r < lh; r++) {
                    const uint8_t bits = big ? l->big[r] : l->small[r];
                    for (int c = 0; c < lw; c++) {
                        if (bits & (1 << (lw - 1 - c)))
                            for (int sy = 0; sy < scale; sy++)
                                for (int sx = 0; sx < scale; sx++)
                                    cv.set(x0 + c * scale + sx, y0 + r * scale + sy, ink);
                    }
                }
            }
            x0 += (lw + 1) * scale;
        }
    }

    // A filled shape in the box (x, y, w, h): an ellipse, or a rectangle with rounded corners. Its edge is drawn in
    // rim, a band along its top lighter.
    void draw_shape(Canvas& cv, bool round, int x, int y, int w, int h, Rgba face, Rgba rim, Rgba light) {
        auto inside = [&](int px, int py) {
            if (px < x || py < y || px >= x + w || py >= y + h)
                return false;
            const double fx = px + 0.5 - (x + w / 2.0), fy = py + 0.5 - (y + h / 2.0);
            if (round) {
                const double rx = w / 2.0, ry = h / 2.0;
                return fx * fx / (rx * rx) + fy * fy / (ry * ry) <= 1.0;
            }
            const double r = std::min(w, h) * 0.3;
            const double ax = std::fabs(fx) - (w / 2.0 - r), ay = std::fabs(fy) - (h / 2.0 - r);
            if (ax <= 0 || ay <= 0)
                return true;
            return ax * ax + ay * ay <= r * r;
        };
        for (int py = y; py < y + h; py++) {
            for (int px = x; px < x + w; px++) {
                if (!inside(px, py))
                    continue;
                const bool edge = !inside(px - 1, py) || !inside(px + 1, py) || !inside(px, py - 1) || !inside(px, py + 1);
                const bool top = !inside(px, py - 2) && !edge;
                cv.set(px, py, edge ? rim : top ? light : face);
            }
        }
    }

    void draw_arrow(Canvas& cv, Role dir, int cx, int cy, int size, Rgba ink) {
        // A triangle pointing dir, size pixels long.
        for (int i = 0; i < size; i++) {
            const int half = i * 2 / 3;
            for (int j = -half; j <= half; j++) {
                const int t = i - size / 2;
                switch (dir) {
                    case Role::CUp: cv.set(cx + j, cy + t, ink); break;
                    case Role::CDown: cv.set(cx + j, cy - t, ink); break;
                    case Role::CLeft: cv.set(cx + t, cy + j, ink); break;
                    default: cv.set(cx - t, cy + j, ink); break;
                }
            }
        }
    }

    constexpr Rgba White{ 255, 255, 255, 255 }, Ink{ 30, 30, 36, 255 };
    // A Switch controller's buttons: dark faces, white letters.
    constexpr Rgba SwFace{ 58, 58, 68, 255 }, SwRim{ 18, 18, 22, 255 }, SwLight{ 104, 104, 116, 255 };

    struct Style { Rgba face, rim, light, ink; bool round; const char *text; };

    Style style_of(Role role, bool gamecube) {
        if (!gamecube) {
            switch (role) {
                case Role::A: return { SwFace, SwRim, SwLight, White, true, "A" };
                case Role::B: return { SwFace, SwRim, SwLight, White, true, "B" };
                case Role::Z: return { SwFace, SwRim, SwLight, White, false, "ZL" };
                case Role::R: return { SwFace, SwRim, SwLight, White, false, "R" };
                case Role::L: return { SwFace, SwRim, SwLight, White, false, "L" };
                case Role::Start: return { SwFace, SwRim, SwLight, White, true, "+" };
                default: return { SwFace, SwRim, SwLight, White, true, "" };  // a stick (the right one for the C buttons)
            }
        }
        switch (role) {
            case Role::A: return { { 0, 176, 64, 255 }, { 0, 80, 24, 255 }, { 90, 220, 130, 255 }, White, true, "A" };
            case Role::B: return { { 214, 40, 40, 255 }, { 110, 16, 16, 255 }, { 245, 120, 110, 255 }, White, true, "B" };
            case Role::Z: return { { 120, 100, 200, 255 }, { 54, 40, 110, 255 }, { 176, 162, 236, 255 }, White, false, "Z" };
            case Role::R:
            case Role::L:
                return { { 190, 190, 198, 255 }, { 80, 80, 90, 255 }, { 232, 232, 238, 255 }, Ink, false,
                         role == Role::R ? "R" : "L" };
            case Role::Start: return { { 190, 190, 198, 255 }, { 80, 80, 90, 255 }, { 232, 232, 238, 255 }, Ink, true, "" };
            case Role::Stick: return { { 170, 170, 178, 255 }, { 70, 70, 80, 255 }, { 220, 220, 226, 255 }, Ink, true, "" };
            default: return { { 240, 200, 30, 255 }, { 140, 100, 0, 255 }, { 255, 236, 140, 255 }, Ink, true, "" };  // C stick
        }
    }

    bool is_c(Role r) { return r == Role::CUp || r == Role::CDown || r == Role::CLeft || r == Role::CRight; }

    void draw_button(Canvas& cv, Role role, bool gamecube, int x, int y, int w, int h) {
        const Style s = style_of(role, gamecube);
        draw_shape(cv, s.round, x, y, w, h, s.face, s.rim, s.light);
        if (is_c(role) || role == Role::Stick || role == Role::CStick) {
            if (!gamecube || !is_c(role)) // the stick's top, a ring inside
                draw_shape(cv, true, x + w / 5, y + h / 5, w - 2 * (w / 5), h - 2 * (h / 5), s.face, s.light, s.face);
            if (is_c(role))
                draw_arrow(cv, role, x + w / 2, y + h / 2, std::max(3, std::min(w, h) / 2), s.ink);
        } else if (s.text[0] == '+') {
            // The plus, as two bars a half of the button high.
            const int len = std::max(3, std::min(w, h) / 2) | 1, t = std::max(1, std::min(w, h) / 7);
            const int cx = x + w / 2, cy = y + h / 2;
            for (int i = -len / 2; i <= len / 2; i++)
                for (int j = -(t / 2); j < t - t / 2; j++) {
                    cv.set(cx + i, cy + j, s.ink);
                    cv.set(cx + j, cy + i, s.ink);
                }
        } else if (s.text[0] != '\0') {
            draw_text(cv, s.text, x + w / 2, y + h / 2, h, s.ink, w);
        }
    }

    // A controller, in the box: a Switch's Joy-Con in their grip, or a GameCube controller (the pictures of
    // nx_controllers.h, by Zacksly, CC BY 3.0), made smaller to fit, its edge in the colour the game's own picture
    // has round its controller (outline).
    void draw_controller(Canvas& cv, bool gamecube, int x, int y, int w, int h, Rgba outline) {
        const uint8_t *src = gamecube ? GameCubeControllerRgba : SwitchControllerRgba;
        const int sw = gamecube ? GameCubeControllerW : SwitchControllerW, sh = gamecube ? GameCubeControllerH : SwitchControllerH;
        // The picture fitted in the box, a pixel kept round it for the edge.
        const float s = std::min((w - 2) / (float)sw, (h - 2) / (float)sh);
        const int dw = std::max(1, (int)(sw * s)), dh = std::max(1, (int)(sh * s));
        const int ox = x + (w - dw) / 2, oy = y + (h - dh) / 2;
        std::vector<uint8_t> drawn((size_t)w * h, 0);
        for (int py = 0; py < dh; py++)
            for (int px = 0; px < dw; px++) {
                // Each pixel the mean of the picture's pixels under it (their colours weighed by how solid they are).
                const float fx0 = px / s, fx1 = (px + 1) / s, fy0 = py / s, fy1 = (py + 1) / s;
                float r = 0, g = 0, b = 0, a = 0, area = 0;
                for (int sy = (int)fy0; sy < std::min(sh, (int)std::ceil(fy1)); sy++)
                    for (int sx = (int)fx0; sx < std::min(sw, (int)std::ceil(fx1)); sx++) {
                        const float cover = (std::min(fx1, sx + 1.0f) - std::max(fx0, (float)sx)) *
                                            (std::min(fy1, sy + 1.0f) - std::max(fy0, (float)sy));
                        const uint8_t *p = src + 4 * ((size_t)sy * sw + sx);
                        const float al = p[3] / 255.0f * cover;
                        r += p[0] * al; g += p[1] * al; b += p[2] * al; a += al; area += cover;
                    }
                if (area <= 0 || a < area * 0.5f)
                    continue;
                cv.set(ox + px, oy + py, { (uint8_t)std::lround(r / a), (uint8_t)std::lround(g / a), (uint8_t)std::lround(b / a), 255 });
                const int bx = ox + px - x, by = oy + py - y;
                if (bx >= 0 && by >= 0 && bx < w && by < h)
                    drawn[(size_t)by * w + bx] = 1;
            }
        // The edge: each pixel beside the controller, outside it.
        auto at = [&](int px, int py) { return px >= 0 && py >= 0 && px < w && py < h && drawn[(size_t)py * w + px]; };
        for (int py = 0; py < h; py++)
            for (int px = 0; px < w; px++)
                if (!at(px, py) && (at(px - 1, py) || at(px + 1, py) || at(px, py - 1) || at(px, py + 1)))
                    cv.set(x + px, y + py, outline);
    }

    // The colour most of the controller's edge has in the game's picture (in the box), or a dark one.
    Rgba edge_colour(const Canvas& cv, int x0, int y0, int x1, int y1) {
        std::vector<std::pair<uint32_t, int>> counts;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                const Rgba c = cv.get(x, y);
                if (c.a == 0)
                    continue;
                if (cv.get(x - 1, y).a != 0 && cv.get(x + 1, y).a != 0 && cv.get(x, y - 1).a != 0 && cv.get(x, y + 1).a != 0)
                    continue;
                uint32_t key;
                std::memcpy(&key, &c, 4);
                auto it = std::find_if(counts.begin(), counts.end(), [&](auto& e) { return e.first == key; });
                if (it == counts.end())
                    counts.push_back({ key, 1 });
                else
                    it->second++;
            }
        Rgba out{ 16, 16, 24, 255 };
        if (!counts.empty()) {
            const auto top = std::max_element(counts.begin(), counts.end(), [](auto& a, auto& b) { return a.second < b.second; });
            std::memcpy(&out, &top->first, 4);
        }
        return out;
    }

    bool matches(Find f, Rgba c) {
        if (c.a == 0)
            return false;
        const int r = c.r, g = c.g, b = c.b, mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b));
        switch (f) {
            case Find::Orange: return r > 180 && g > 60 && g < 200 && b < 90 && r - b > 120;
            case Find::Grey: return mx - mn < 24 && mx > 60 && mx < 215;
            case Find::Blue: return b > 60 && b > r + 30 && b > g + 20;
            case Find::Green: return g > 50 && g > r + 25 && g > b + 25;
            case Find::Red: return r > 80 && r > g + 35 && r > b + 35;
            case Find::DarkGrey: return mx - mn < 30 && mx < 130;
            default: return false;
        }
    }

    // Draws one button of a frame (s) into the canvas: its old pixels are taken out, then it is drawn anew.
    void apply(Canvas& cv, const Swap& s, bool gamecube) {
        const Role role = s.role;
        int x0 = 0, y0 = 0, x1 = cv.w - 1, y1 = cv.h - 1;
        Rgba outline{ 16, 16, 24, 255 };
        if (role == Role::Controller)
            outline = s.find == Find::Rect ? edge_colour(cv, s.x, s.y, s.x + s.w - 1, s.y + s.h - 1)
                                           : edge_colour(cv, 0, 0, cv.w - 1, cv.h - 1);
        if (s.find == Find::Rect) {
            x0 = s.x; y0 = s.y; x1 = s.x + s.w - 1; y1 = s.y + s.h - 1;
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++)
                    cv.set(x, y, { 0, 0, 0, 0 });
        } else if (s.find == Find::Whole) {
            std::fill(cv.px.begin(), cv.px.end(), Rgba{ 0, 0, 0, 0 });
        } else {
            x0 = cv.w; y0 = cv.h; x1 = -1; y1 = -1;
            const int lx = s.w ? s.x : 0, ly = s.w ? s.y : 0, hx = s.w ? s.x + s.w : cv.w, hy = s.w ? s.y + s.h : cv.h;
            for (int y = ly; y < hy; y++)
                for (int x = lx; x < hx; x++)
                    if (matches(s.find, cv.get(x, y))) {
                        x0 = std::min(x0, x); y0 = std::min(y0, y);
                        x1 = std::max(x1, x); y1 = std::max(y1, y);
                    }
            if (x1 < x0)
                return;
            // The button's own pixels take the colour beside it, on its left, before it is drawn anew.
            const Rgba beside = cv.get(x0 - 1, (y0 + y1) / 2);
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++) {
                    const Rgba c = cv.get(x, y);
                    const int mx = std::max(c.r, std::max(c.g, c.b)), mn = std::min(c.r, std::min(c.g, c.b));
                    bool out = matches(s.find, c);
                    if (s.find == Find::Orange || s.find == Find::Grey)
                        out = true;  // a button in a bar: its whole box
                    else if (s.find == Find::DarkGrey)
                        out = c.a != 0 && mx - mn < 40;  // the stick's grey, light and dark
                    if (out)
                        cv.set(x, y, beside);
                }
        }
        if (role == Role::Controller)
            draw_controller(cv, gamecube, x0, y0, x1 - x0 + 1, y1 - y0 + 1, outline);
        else
            draw_button(cv, role, gamecube, x0, y0, x1 - x0 + 1, y1 - y0 + 1);
    }

    // One frame as the wanted set draws it, as RGBA5551.
    std::vector<uint16_t> render(const Picture& p, const Frame& f, size_t frame_no, const std::string& set) {
        std::vector<Rgba> px = f.original;
        if (!set.empty()) {
            Canvas cv{ px, f.w, f.h };
            for (const Swap *s : p.swaps)
                if (s->frame < 0 || (size_t)s->frame == frame_no)
                    apply(cv, *s, set == "gamecube");
        }
        std::vector<uint16_t> out(px.size());
        for (size_t i = 0; i < px.size(); i++)
            out[i] = to5551(px[i]);
        return out;
    }

    uint32_t word_at(const uint8_t *ram, uint32_t addr) { return *(const uint32_t *)(ram + (addr - 0x80000000u)); }
    void set_byte(uint8_t *ram, uint32_t addr, uint8_t v) { ram[(addr - 0x80000000u) ^ 3] = v; }

    bool header_at(const uint8_t *ram, uint32_t addr, const Picture& p) {
        for (int i = 0; i < 4; i++)
            if (word_at(ram, addr + 4 * i) != p.header[i])
                return false;
        return true;
    }

    void write_textures(const std::string& set, uint8_t *rom_bytes, size_t rom_size);

    void write_all(const std::string& set, uint8_t *ram, bool only_ram_new, const std::vector<bool>& ram_new) {
        const std::span<const uint8_t> rom = recomp::get_rom();
        uint8_t *rom_bytes = const_cast<uint8_t *>(rom.data());
        for (size_t n = 0; n < pictures.size(); n++) {
            Picture& p = pictures[n];
            if (only_ram_new && !ram_new[n])
                continue;
            for (size_t k = 0; k < p.frames.size(); k++) {
                const Frame& f = p.frames[k];
                const std::vector<uint16_t> pix = render(p, f, k, set);
                if (pix.empty())
                    continue;
                if (!only_ram_new && p.rom_file + f.at + pix.size() * 2 <= rom.size()) {
                    for (size_t i = 0; i < pix.size(); i++) {
                        rom_bytes[p.rom_file + f.at + 2 * i] = pix[i] >> 8;
                        rom_bytes[p.rom_file + f.at + 2 * i + 1] = pix[i] & 0xFF;
                    }
                }
                if (ram != nullptr && p.ram_at != 0) {
                    for (size_t i = 0; i < pix.size(); i++) {
                        set_byte(ram, p.ram_at + (uint32_t)(f.at + 2 * i), pix[i] >> 8);
                        set_byte(ram, p.ram_at + (uint32_t)(f.at + 2 * i + 1), pix[i] & 0xFF);
                    }
                }
            }
        }
        if (!only_ram_new)
            write_textures(set, rom_bytes, rom.size());
    }

    // ---- Buttons in the textures of 3D models ------------------------------------------------------------------
    //
    // Some buttons are in a model's texture: the flags of Shy Guy Says, signs and panels in minigames, the controller
    // model. A model file (FORM) holds its textures in BMP1 chunks and their palettes (32-bit colours) in PAL1 chunks.
    // The file is copied past the ROM's end, unpacked, and its entry pointed at the copy, like the pictures above. The
    // texture keeps its format, size and number of colours (nothing else in the file moves): the button is drawn in
    // full colour, then the picture is brought back to the palette's colours. The ROM's copy is redrawn when the wanted
    // set changes, and a model loaded after that (the next minigame) shows it.

    enum class Paint {
        Over,   // drawn over the box around the pixels of the Find colour (the button the game drew)
        Erase,  // the pixels of the Find colour (a letter) take the colour beside them, the button is drawn in the box
        Fill,   // the whole texture a plain grey, the button drawn in the box (all the texture if bw is 0)
    };
    struct TexSwap {
        uint32_t dir, file;
        int tex;                 // the texture's number in the file, counting from 0
        Role role;
        Find find;
        Paint paint;
        bool mirror;             // the model shows the texture mirrored (its letters are drawn backwards)
        int x = 0, y = 0, w = 0, h = 0;      // where to look for the Find colour (all the texture if w is 0)
        int bx = 0, by = 0, bw = 0, bh = 0;  // the button's box, for Erase and Fill
    };

    // (TEX-BEGIN)
    const TexSwap TexSwaps[] = {
        { 41, 11, 0, Role::A, Find::Blue, Paint::Over, false },     // buttons in bubbles
        { 41, 12, 0, Role::B, Find::Green, Paint::Over, false },
        { 41, 13, 0, Role::Z, Find::Grey, Paint::Over, false },
        { 88, 14, 0, Role::A, Find::Blue, Paint::Over, false },
        { 88, 13, 0, Role::B, Find::Green, Paint::Over, false },
        { 52, 3, 0, Role::A, Find::Blue, Paint::Over, false, 8, 8, 48, 48 },   // buttons on wooden boards
        { 52, 4, 0, Role::A, Find::Blue, Paint::Over, false, 8, 8, 48, 48 },
        { 52, 5, 0, Role::A, Find::Blue, Paint::Over, false, 8, 8, 48, 48 },
        { 52, 6, 0, Role::B, Find::Green, Paint::Over, false, 8, 8, 48, 48 },
        { 52, 7, 0, Role::B, Find::Green, Paint::Over, false, 8, 8, 48, 48 },
        { 52, 8, 0, Role::B, Find::Green, Paint::Over, false, 8, 8, 48, 48 },
        { 52, 9, 1, Role::Z, Find::DarkGrey, Paint::Over, false, 8, 8, 48, 48 },
        { 52, 10, 2, Role::Z, Find::DarkGrey, Paint::Over, false, 8, 8, 48, 48 },
        { 52, 11, 2, Role::Z, Find::DarkGrey, Paint::Over, false, 8, 8, 48, 48 },
        { 65, 9, 1, Role::A, Find::Rect, Paint::Fill, true, 0, 0, 0, 0, 3, 5, 26, 26 },   // signs
        { 65, 8, 1, Role::B, Find::Rect, Paint::Fill, true, 0, 0, 0, 0, 3, 5, 26, 26 },
        { 65, 7, 1, Role::Z, Find::Rect, Paint::Fill, true, 0, 0, 0, 0, 2, 7, 28, 22 },
        { 76, 7, 0, Role::A, Find::Rect, Paint::Fill, false },     // small panels
        { 76, 8, 0, Role::B, Find::Rect, Paint::Fill, true },
        { 76, 9, 0, Role::Z, Find::Rect, Paint::Fill, false },
        { 89, 12, 0, Role::A, Find::Rect, Paint::Fill, false },
        { 89, 13, 0, Role::B, Find::Rect, Paint::Fill, true },
        { 89, 14, 0, Role::Z, Find::Rect, Paint::Fill, false },
    };
    // (TEX-END)

    struct TexTarget {
        int tex = 0;
        std::vector<const TexSwap *> swaps;  // the buttons in it
        int w = 0, h = 0, bpp = 4, colours = 0;
        size_t pix_at = 0, pal_at = 0;           // in the copy: the texels, the palette's first colour
        std::vector<uint8_t> pix, pal;           // the game's own texels and palette (as in the file)
        std::vector<Rgba> original;
    };
    struct TexFile {
        uint32_t dir = 0, file = 0;
        size_t rom_file = 0;
        std::vector<TexTarget> targets;
    };
    std::vector<TexFile> tex_files;

    // The file system's "slide" packing (type 2).
    std::vector<uint8_t> unpack_slide(std::span<const uint8_t> src, size_t at, size_t size) {
        std::vector<uint8_t> out;
        out.reserve(size);
        size_t i = at + 4;
        uint32_t flags = 0;
        int left = 0;
        while (out.size() < size && i < src.size()) {
            if (left == 0) {
                if (i + 4 > src.size())
                    return {};
                flags = be32(src, i);
                i += 4;
                left = 32;
            }
            if (flags & 0x80000000u) {
                out.push_back(src[i++]);
            } else {
                if (i + 2 > src.size())
                    return {};
                const uint32_t v = (uint32_t)src[i] << 8 | src[i + 1];
                i += 2;
                const size_t dist = (v & 0xFFF) + 1;
                size_t n = v >> 12;
                if (n == 0) {
                    if (i >= src.size())
                        return {};
                    n = (size_t)src[i++] + 18;
                } else {
                    n += 2;
                }
                for (size_t k = 0; k < n && out.size() < size; k++)
                    out.push_back(dist <= out.size() ? out[out.size() - dist] : 0);
            }
            flags <<= 1;
            left--;
        }
        return out.size() == size ? out : std::vector<uint8_t>{};
    }

    // Finds texture number tex of a model file, a palette texture (format 0x28) of 4 or 8 bits a texel.
    bool find_texture(const std::vector<uint8_t>& d, int tex, TexTarget& t) {
        if (d.size() < 12 || std::memcmp(d.data(), "FORM", 4) != 0)
            return false;
        struct Chunk { char id[5]; size_t at, len; };
        std::vector<Chunk> chunks;
        for (size_t i = 12; i + 8 <= d.size();) {
            Chunk c{};
            std::memcpy(c.id, d.data() + i, 4);
            c.at = i + 8;
            c.len = be32(d, i + 4);
            if (c.at + c.len > d.size())
                break;
            chunks.push_back(c);
            i = c.at + c.len + (c.len & 1);
        }
        size_t entry = 0;
        int k = 0;
        for (const Chunk& c : chunks) {
            if (std::strcmp(c.id, "BMP1") != 0)
                continue;
            for (size_t i = c.at; i + 13 <= c.at + c.len && entry == 0;) {
                const uint8_t fmt = d[i + 3];
                const size_t head = fmt == 0x28 ? 17 : 13;
                if (i + head > c.at + c.len)
                    break;
                const size_t bytes = be32(d, i + (fmt == 0x28 ? 13 : 9));
                if (k == tex)
                    entry = i;
                i += head + bytes;
                k++;
            }
        }
        if (entry == 0 || d[entry + 3] != 0x28)
            return false;
        t.w = d[entry + 5] << 8 | d[entry + 6];
        t.h = d[entry + 7] << 8 | d[entry + 8];
        const uint32_t pal_id = d[entry + 9] << 8 | d[entry + 10];
        const size_t bytes = be32(d, entry + 13);
        if (t.w <= 0 || t.h <= 0 || bytes == 0)
            return false;
        t.bpp = (int)(bytes * 8 / ((size_t)t.w * t.h));
        if (t.bpp != 4 && t.bpp != 8)
            return false;
        t.pix_at = entry + 17;
        for (const Chunk& c : chunks) {
            if (std::strcmp(c.id, "PAL1") != 0)
                continue;
            for (size_t q = c.at; q + 4 <= c.at + c.len;) {
                const uint32_t id = d[q] << 8 | d[q + 1], n = d[q + 2] << 8 | d[q + 3];
                if (n == 0 || q + 4 + 4 * n > c.at + c.len)
                    break;
                if (id == pal_id && t.pal_at == 0) {
                    t.pal_at = q + 4;
                    t.colours = (int)n;
                }
                q += 4 + 4 * n;
            }
        }
        if (t.pal_at == 0 || t.colours < 2 || t.colours > (t.bpp == 4 ? 16 : 256))
            return false;
        t.pix.assign(d.begin() + t.pix_at, d.begin() + t.pix_at + bytes);
        t.pal.assign(d.begin() + t.pal_at, d.begin() + t.pal_at + 4 * t.colours);
        t.original.resize((size_t)t.w * t.h);
        for (int i = 0; i < t.w * t.h; i++) {
            const int v = t.bpp == 8 ? t.pix[i] : ((i & 1) ? t.pix[i / 2] & 15 : t.pix[i / 2] >> 4);
            t.original[i] = v < t.colours ? Rgba{ t.pal[4 * v], t.pal[4 * v + 1], t.pal[4 * v + 2], t.pal[4 * v + 3] }
                                          : Rgba{ 0, 0, 0, 0 };
        }
        return true;
    }

    bool matches_tex(Find f, Rgba c) {
        if (f == Find::Orange)  // the C buttons' yellow
            return c.a != 0 && c.r > 180 && c.g > 120 && c.b < 100;
        return matches(f, c);
    }

    int dist2(Rgba a, Rgba b) {
        const int dr = a.r - b.r, dg = a.g - b.g, db = a.b - b.b, da = a.a - b.a;
        return dr * dr + dg * dg + db * db + 4 * da * da;
    }

    // The picture brought back to n colours: the palette and each texel's colour number.
    void reduce(const std::vector<Rgba>& px, int n, std::vector<Rgba>& pal, std::vector<int>& idx) {
        struct Group { double r, g, b, a, count; };
        std::vector<Group> groups;
        std::vector<Rgba> seen;
        for (const Rgba& c : px) {
            size_t k = 0;
            while (k < seen.size() && std::memcmp(&seen[k], &c, 4) != 0)
                k++;
            if (k == seen.size()) {
                seen.push_back(c);
                groups.push_back({ (double)c.r, (double)c.g, (double)c.b, (double)c.a, 0 });
            }
            groups[k].count++;
        }
        for (Group& g : groups) {
            g.r *= g.count; g.g *= g.count; g.b *= g.count; g.a *= g.count;
        }
        // The two groups whose joining changes the picture least are joined, until n are left.
        while ((int)groups.size() > n) {
            size_t bi = 0, bj = 1;
            double best = 1e300;
            for (size_t i = 0; i < groups.size(); i++)
                for (size_t j = i + 1; j < groups.size(); j++) {
                    const Group& a = groups[i];
                    const Group& b = groups[j];
                    const double dr = a.r / a.count - b.r / b.count, dg = a.g / a.count - b.g / b.count;
                    const double db = a.b / a.count - b.b / b.count, da = a.a / a.count - b.a / b.count;
                    const double cost = (dr * dr + dg * dg + db * db + 4 * da * da) * a.count * b.count / (a.count + b.count);
                    if (cost < best) {
                        best = cost; bi = i; bj = j;
                    }
                }
            groups[bi].r += groups[bj].r; groups[bi].g += groups[bj].g;
            groups[bi].b += groups[bj].b; groups[bi].a += groups[bj].a;
            groups[bi].count += groups[bj].count;
            groups.erase(groups.begin() + bj);
        }
        pal.clear();
        for (const Group& g : groups)
            pal.push_back({ (uint8_t)std::lround(g.r / g.count), (uint8_t)std::lround(g.g / g.count),
                            (uint8_t)std::lround(g.b / g.count), (uint8_t)std::lround(g.a / g.count) });
        while ((int)pal.size() < n)
            pal.push_back(pal.empty() ? Rgba{ 0, 0, 0, 0 } : pal.back());
        idx.resize(px.size());
        for (size_t i = 0; i < px.size(); i++) {
            int best = 0;
            for (int k = 1; k < n; k++)
                if (dist2(px[i], pal[k]) < dist2(px[i], pal[best]))
                    best = k;
            idx[i] = best;
        }
    }

    constexpr Rgba Plain{ 196, 196, 204, 255 };

    // One button of a texture drawn into px.
    void apply_tex(std::vector<Rgba>& px, const TexTarget& t, const TexSwap& s, bool gamecube) {
        auto flip = [&] {
            for (int y = 0; y < t.h; y++)
                std::reverse(px.begin() + (size_t)y * t.w, px.begin() + (size_t)(y + 1) * t.w);
        };
        // A mirrored texture is drawn as seen, then mirrored back; the boxes are given as the texture has them.
        const auto mx = [&](int x, int w) { return s.mirror ? t.w - x - w : x; };
        if (s.mirror)
            flip();
        Canvas cv{ px, t.w, t.h };
        int x0 = s.bx, y0 = s.by, bw = s.bw ? s.bw : t.w, bh = s.bh ? s.bh : t.h;
        x0 = s.bw ? mx(s.bx, s.bw) : 0;
        // The colours are looked for in the game's own picture (not in buttons drawn before this one).
        std::vector<Rgba> seen = t.original;
        if (s.mirror)
            for (int y = 0; y < t.h; y++)
                std::reverse(seen.begin() + (size_t)y * t.w, seen.begin() + (size_t)(y + 1) * t.w);
        const Canvas orig{ seen, t.w, t.h };
        if (s.paint != Paint::Fill && s.find != Find::Rect) {
            const int lx = s.w ? mx(s.x, s.w) : 0, ly = s.w ? s.y : 0;
            const int hx = s.w ? lx + s.w : t.w, hy = s.w ? s.y + s.h : t.h;
            int fx0 = t.w, fy0 = t.h, fx1 = -1, fy1 = -1;
            for (int y = ly; y < hy; y++)
                for (int x = lx; x < hx; x++)
                    if (matches_tex(s.find, orig.get(x, y))) {
                        fx0 = std::min(fx0, x); fy0 = std::min(fy0, y);
                        fx1 = std::max(fx1, x); fy1 = std::max(fy1, y);
                    }
            if (fx1 < fx0) {
                if (s.mirror)
                    flip();
                return;
            }
            if (s.paint == Paint::Over) {
                x0 = fx0; y0 = fy0; bw = fx1 - fx0 + 1; bh = fy1 - fy0 + 1;
            } else {
                // Erase: the letter's pixels take the colour most of the area has.
                std::vector<std::pair<uint32_t, int>> counts;
                for (int y = ly; y < hy; y++)
                    for (int x = lx; x < hx; x++) {
                        const Rgba c = cv.get(x, y);
                        if (matches_tex(s.find, c))
                            continue;
                        uint32_t key;
                        std::memcpy(&key, &c, 4);
                        auto it = std::find_if(counts.begin(), counts.end(), [&](auto& e) { return e.first == key; });
                        if (it == counts.end())
                            counts.push_back({ key, 1 });
                        else
                            it->second++;
                    }
                Rgba back = Plain;
                if (!counts.empty()) {
                    const auto top = std::max_element(counts.begin(), counts.end(),
                                                      [](auto& a, auto& b) { return a.second < b.second; });
                    std::memcpy(&back, &top->first, 4);
                }
                for (int y = ly; y < hy; y++)
                    for (int x = lx; x < hx; x++)
                        if (matches_tex(s.find, cv.get(x, y)))
                            cv.set(x, y, back);
            }
        } else if (s.paint == Paint::Fill) {
            std::fill(px.begin(), px.end(), Plain);
        }
        if (s.role == Role::Stick || s.role == Role::CStick || is_c(s.role)) {
            // A stick is round: the box made square, around its middle.
            const int side = std::min(bw, bh);
            x0 += (bw - side) / 2; y0 += (bh - side) / 2; bw = side; bh = side;
        }
        if (t.colours <= 2) {
            // Two colours: the background, and the button with its letter cut out of it.
            const Rgba back = px[0];
            Rgba face = style_of(s.role, gamecube).face;
            if (dist2(face, back) < 90 * 90)
                face = White;
            std::fill(px.begin(), px.end(), back);
            draw_shape(cv, true, x0, y0, bw, bh, face, face, face);
            const Style st = style_of(s.role, gamecube);
            if (st.text[0] != '\0')
                draw_text(cv, st.text, x0 + bw / 2, y0 + bh / 2, bh, back);
        } else {
            draw_button(cv, s.role, gamecube, x0, y0, bw, bh);
        }
        if (s.mirror)
            flip();
    }

    // The texture as the wanted set draws it, in full colour.
    std::vector<Rgba> render_tex(const TexTarget& t, bool gamecube) {
        std::vector<Rgba> px = t.original;
        for (const TexSwap *s : t.swaps)
            apply_tex(px, t, *s, gamecube);
        return px;
    }

    // Writes each texture as the wanted set draws it (the game's own for Original) into the ROM's copies.
    void write_textures(const std::string& set, uint8_t *rom_bytes, size_t rom_size) {
        for (const TexFile& f : tex_files)
            for (const TexTarget& t : f.targets) {
                const size_t pix = f.rom_file + t.pix_at, pal = f.rom_file + t.pal_at;
                if (pix + t.pix.size() > rom_size || pal + t.pal.size() > rom_size)
                    continue;
                if (set.empty()) {
                    std::memcpy(rom_bytes + pix, t.pix.data(), t.pix.size());
                    std::memcpy(rom_bytes + pal, t.pal.data(), t.pal.size());
                    continue;
                }
                std::vector<Rgba> colours;
                std::vector<int> idx;
                reduce(render_tex(t, set == "gamecube"), t.colours, colours, idx);
                for (int k = 0; k < t.colours; k++) {
                    rom_bytes[pal + 4 * k] = colours[k].r;
                    rom_bytes[pal + 4 * k + 1] = colours[k].g;
                    rom_bytes[pal + 4 * k + 2] = colours[k].b;
                    rom_bytes[pal + 4 * k + 3] = colours[k].a;
                }
                if (t.bpp == 8) {
                    for (size_t i = 0; i < idx.size(); i++)
                        rom_bytes[pix + i] = (uint8_t)idx[i];
                } else {
                    for (size_t i = 0; i + 1 < idx.size(); i += 2)
                        rom_bytes[pix + i / 2] = (uint8_t)(idx[i] << 4 | idx[i + 1]);
                }
            }
    }

    // Adds each model file listed past the ROM's end, unpacked, with its entry pointed at the copy.
    int add_textures(std::vector<uint8_t>& rom) {
        tex_files.clear();
        int added = 0;
        for (const TexSwap& s : TexSwaps) {
            if (s.dir == 0 && s.file == 0)
                continue;
            TexFile *tf = nullptr;
            for (TexFile& q : tex_files)
                if (q.dir == s.dir && q.file == s.file)
                    tf = &q;
            if (tf == nullptr) {
                if (s.dir >= be32(rom, MainFs))
                    continue;
                const uint32_t dir = MainFs + be32(rom, MainFs + 4 + 4 * s.dir);
                if (dir + 4 + 4 * (s.file + 1) > rom.size() || be32(rom, dir) <= s.file)
                    continue;
                const size_t entry = dir + 4 + 4 * s.file;
                const uint32_t file = dir + be32(rom, entry);
                if (file + 8 > rom.size())
                    continue;
                const uint32_t size = be32(rom, file), comp = be32(rom, file + 4);
                std::vector<uint8_t> d;
                if (comp == 2)
                    d = unpack_slide(rom, file + 8, size);
                else
                    d = unpack_file(std::span<const uint8_t>(rom).subspan(file));
                if (d.empty()) {
                    printf("[nx] button textures: dir %u file %u not read\n", s.dir, s.file);
                    continue;
                }
                const size_t at = (rom.size() + 15) & ~(size_t)15;
                rom.resize(at + 8 + d.size(), 0);
                put32(rom, at, (uint32_t)d.size());
                put32(rom, at + 4, 0);
                std::memcpy(rom.data() + at + 8, d.data(), d.size());
                put32(rom, entry, (uint32_t)(at - dir));
                TexFile nf;
                nf.dir = s.dir;
                nf.file = s.file;
                nf.rom_file = at + 8;
                tex_files.push_back(std::move(nf));
                tf = &tex_files.back();
                added++;
            }
            TexTarget *have = nullptr;
            for (TexTarget& q : tf->targets)
                if (q.tex == s.tex)
                    have = &q;
            if (have != nullptr) {
                have->swaps.push_back(&s);
                continue;
            }
            const std::vector<uint8_t> d(rom.begin() + tf->rom_file, rom.begin() + tf->rom_file + be32(rom, tf->rom_file - 8));
            TexTarget t;
            t.tex = s.tex;
            t.swaps.push_back(&s);
            if (!find_texture(d, s.tex, t)) {
                printf("[nx] button textures: dir %u file %u texture %d is not drawn here\n", s.dir, s.file, s.tex);
                continue;
            }
            tf->targets.push_back(std::move(t));
        }
        return added;
    }
}

// From nx_game_on_init (nx_glyphs.cpp), with the ROM being rebuilt (the fonts' copies already in it): each picture
// listed is added at its end, as 16-bit colour, and its file system entry pointed at it.
void nx_images_add(std::vector<uint8_t>& rom) {
    pictures.clear();
    applied = "?";
    if (rom.size() < MainFs + 8 || be32(rom, MainFs) == 0 || be32(rom, MainFs) > 200)
        return;
    int added = 0;
    for (const Swap& s : Swaps) {
        bool seen = false;
        for (const Picture& q : pictures)
            if (q.dir == s.dir && q.file == s.file) {
                const_cast<Picture&>(q).swaps.push_back(&s);
                seen = true;
            }
        if (seen)
            continue;
        if (s.dir >= be32(rom, MainFs))
            continue;
        const uint32_t dir = MainFs + be32(rom, MainFs + 4 + 4 * s.dir);
        if (dir + 4 + 4 * (s.file + 1) > rom.size() || be32(rom, dir) <= s.file)
            continue;
        const size_t entry = dir + 4 + 4 * s.file;
        const uint32_t file = dir + be32(rom, entry);
        if (file + 8 > rom.size())
            continue;
        const std::vector<uint8_t> d = unpack_file(std::span<const uint8_t>(rom).subspan(file));
        Picture p;
        p.dir = s.dir;
        p.file = s.file;
        p.swaps.push_back(&s);
        if (d.empty() || !read_sprite(d, p.frames)) {
            printf("[nx] button pictures: dir %u file %u is not a picture drawn here\n", s.dir, s.file);
            continue;
        }
        // The copy: the header and frames' table as they are, then each frame's pixels as 16-bit colour.
        const uint32_t pixels = (be32(d, 8) + 7) & ~7u;
        std::vector<uint8_t> copy(d.begin(), d.begin() + std::min<size_t>(be32(d, 8), d.size()));
        copy.resize(pixels, 0);
        for (size_t k = 0; k < p.frames.size(); k++) {
            Frame& f = p.frames[k];
            f.at = copy.size();
            put32(copy, be32(d, 0) + 12 * k, (uint32_t)f.at);
            copy.resize(copy.size() + (((size_t)f.w * f.h * 2 + 7) & ~(size_t)7), 0);
        }
        put32(copy, 8, pixels);
        put32(copy, 12, (uint32_t)copy.size());  // no palette
        put32(copy, 24, 0x00100000);             // 16 bits a pixel
        for (int i = 0; i < 4; i++)
            p.header[i] = be32(copy, 4 * i);
        // Added at the next 16 bytes past the ROM's end: the file's header (size, not packed), then the copy.
        const size_t at = (rom.size() + 15) & ~(size_t)15;
        rom.resize(at + 8 + copy.size(), 0);
        put32(rom, at, (uint32_t)copy.size());
        put32(rom, at + 4, 0);
        std::memcpy(rom.data() + at + 8, copy.data(), copy.size());
        put32(rom, entry, (uint32_t)(at - dir));
        p.rom_file = at + 8;
        pictures.push_back(std::move(p));
        added++;
    }
    // The game's own pixels, until the poll draws the wanted ones.
    for (Picture& p : pictures)
        for (size_t k = 0; k < p.frames.size(); k++) {
            const std::vector<uint16_t> pix = render(p, p.frames[k], k, "");
            for (size_t i = 0; i < pix.size(); i++) {
                rom[p.rom_file + p.frames[k].at + 2 * i] = pix[i] >> 8;
                rom[p.rom_file + p.frames[k].at + 2 * i + 1] = pix[i] & 0xFF;
            }
        }
    printf("[nx] button pictures: %d added to the ROM\n", added);
    printf("[nx] button textures: %d model files added to the ROM\n", add_textures(rom));
}

// From nx_glyphs_poll, on the game's thread: the pictures drawn as the wanted controller's, in the ROM's copies and in
// the game's RAM copies.
void nx_images_poll(uint8_t *ram, const std::string& want) {
    if (pictures.empty() && tex_files.empty())
        return;
    std::vector<bool> ram_new(pictures.size(), false);
    bool any_new = false, missing = false;
    for (Picture& p : pictures) {
        if (p.ram_at != 0 && !header_at(ram, p.ram_at, p))
            p.ram_at = 0;
        if (p.ram_at == 0)
            missing = true;
    }
    if (missing) {
        const u64 now = armGetSystemTick();
        if (armTicksToNs(now - last_look) >= 1000000000ull) {
            last_look = now;
            for (uint32_t off = 0x1000; off + 16 < RdramSize; off += 4) {
                if (word_at(ram, 0x80000000u + off) != 0x20)
                    continue;
                for (size_t n = 0; n < pictures.size(); n++) {
                    Picture& p = pictures[n];
                    if (p.ram_at == 0 && header_at(ram, 0x80000000u + off, p)) {
                        p.ram_at = 0x80000000u + off;
                        ram_new[n] = true;
                        any_new = true;
                    }
                }
            }
        }
    }
    if (want != applied) {
        write_all(want, ram, false, ram_new);
        printf("[nx] button pictures: %s\n", want.empty() ? "the game's own" : want.c_str());
        applied = want;
    } else if (any_new) {
        write_all(want, ram, true, ram_new);
    }
}
