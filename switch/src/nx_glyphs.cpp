// Button prompts. The game's messages draw the N64 controller's buttons as glyphs of its own font (A, B, the four C
// buttons, Z, the Control Stick, Start, R, beside the coin and the star): 16 glyphs of 10x12 pixels, 8 bits a pixel,
// over a palette of RGBA5551 colours, which the game keeps in RAM and copies into each message as it draws it. A
// texture pack cannot swap them, since every message's texture holds them among its own words. So the glyphs are drawn
// over: our own pixel art (below; no picture of Nintendo's), matched to the nearest colours of the game's own palette on
// the console. Mario Party 3 has two such fonts (mainfs dir 0, files 43 and 44, LZSS-packed: the same glyphs over
// palettes of 73 and 68 colours), of which the game loads one. The game reads the font
// from the ROM again as it needs it, so it is drawn over there: before the game starts (nx_game_on_init) each font is
// unpacked and added, unpacked, past the end of the ROM the game reads, and its entry in the file system's table pointed
// at it; the glyphs are then written into those copies, and into the one in RAM if the game holds one, whenever the
// wanted ones change (the game's own glyphs written back for Original).
//
// Which glyphs: nx_prompts_wanted (nx_textures.cpp), as Party Board NX (MP4) chooses them: a Switch controller's for a
// Switch controller, a GameCube controller's for one on Nintendo's adapter, the game's own for Nintendo Switch
// Online's N64 controller or with General > Button Prompts on Original; for the controller of the player whose turn it
// is on a board, port 1's elsewhere. A message already on screen keeps the glyphs it was drawn with.
//
// The Switch glyphs follow Nintendo Switch Online's N64 mapping (nx_input.cpp): A and B are A and B, the C buttons the
// right stick's four ways, Z is ZL, the Control Stick the left stick, Start +, R is R.
//
// The letters with accents, for the European languages (nx_language.cpp): Mario Party 3's North American fonts and
// width table (0x800A2194) already hold them, the same as the European ROM's, so nothing is written for them here; the
// European letters' code below stays for the ports whose fonts lack them, with no European font loaded.

#include <switch.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "recomp.h"
#include "librecomp/game.hpp"

uint8_t *nx_game_rdram();          // nx_language.cpp
std::string nx_prompts_wanted();   // nx_textures.cpp: "switch", "gamecube" or "" (the game's own)
void nx_language_on_init(uint8_t *rdram, recomp_context *ctx); // nx_language.cpp
void nx_images_add(std::vector<uint8_t>& rom);                   // nx_images.cpp
void nx_images_poll(uint8_t *ram, const std::string& want);      // nx_images.cpp

namespace {
    constexpr int GlyphW = 10, GlyphH = 12, GlyphBytes = GlyphW * GlyphH;
    constexpr int FirstSlot = 1, Slots = 12; // A B C-Up C-Right C-Left C-Down Z Stick Coin Star Start R
    constexpr int CoinSlot = 9, StarSlot = 10;
    constexpr uint32_t RdramSize = 0x800000;
    constexpr uint32_t PaletteAt = 0x0C, MaxColors = 128;
    constexpr size_t LettersSize = 208 * 60;

    struct Rgb { uint8_t r, g, b; };

    // The art's colours, by letter; '.' is see-through.
    Rgb colour_of(char c) {
        switch (c) {
            case 'k': return {20, 20, 24};     // outline
            case 'd': return {58, 58, 68};     // a Switch button's face
            case 'm': return {110, 110, 120};  // a stick's rim
            case 'l': return {180, 180, 186};
            case 'w': return {255, 255, 255};
            case 'G': return {0, 200, 40};     // GameCube A
            case 'g': return {0, 100, 20};
            case 'R': return {220, 40, 40};    // GameCube B
            case 'r': return {130, 20, 20};
            case 'Y': return {255, 210, 40};   // GameCube C stick
            case 'y': return {160, 110, 0};
            case 'P': return {150, 140, 210};  // GameCube Z
            case 'p': return {70, 60, 120};
            default: return {255, 0, 255};
        }
    }

    using Art = const char *[GlyphH];

    // A Switch controller's buttons. Slot order: A B C-Up C-Right C-Left C-Down Z Stick (Coin Star) Start R.
    const Art switch_art[Slots] = {
        { "..........", "...kkkk...", "..kddddk..", ".kddwwddk.", ".kdwddwdk.", ".kdwddwdk.",
          ".kdwwwwdk.", ".kdwddwdk.", ".kdwddwdk.", "..kddddk..", "...kkkk...", ".........." },  // A
        { "..........", "...kkkk...", "..kddddk..", ".kdwwwddk.", ".kdwddwdk.", ".kdwwwddk.",
          ".kdwddwdk.", ".kdwddwdk.", ".kdwwwddk.", "..kddddk..", "...kkkk...", ".........." },  // B
        { "..........", "...kkkk...", "..kmmmmk..", ".kmddddmk.", ".kmdwwdmk.", ".kmwwwwmk.",
          ".kmdwwdmk.", ".kmdwwdmk.", ".kmddddmk.", "..kmmmmk..", "...kkkk...", ".........." },  // C-Up
        { "..........", "...kkkk...", "..kmmmmk..", ".kmddddmk.", ".kmddwdmk.", ".kmwwwwmk.",
          ".kmwwwwmk.", ".kmddwdmk.", ".kmddddmk.", "..kmmmmk..", "...kkkk...", ".........." },  // C-Right
        { "..........", "...kkkk...", "..kmmmmk..", ".kmddddmk.", ".kmdwddmk.", ".kmwwwwmk.",
          ".kmwwwwmk.", ".kmdwddmk.", ".kmddddmk.", "..kmmmmk..", "...kkkk...", ".........." },  // C-Left
        { "..........", "...kkkk...", "..kmmmmk..", ".kmddddmk.", ".kmdwwdmk.", ".kmdwwdmk.",
          ".kmwwwwmk.", ".kmdwwdmk.", ".kmddddmk.", "..kmmmmk..", "...kkkk...", ".........." },  // C-Down
        { "..........", "..........", ".kkkkkkkk.", "kddddddddk", "kwwwdwdddk", "kddwdwdddk",
          "kdwddwdddk", "kwdddwdddk", "kwwwdwwwdk", "kddddddddk", ".kkkkkkkk.", ".........." },  // ZL
        { "..........", "...kkkk...", "..kmmmmk..", ".kmddddmk.", ".kmdwddmk.", ".kmdwddmk.",
          ".kmdwddmk.", ".kmdwwwmk.", ".kmddddmk.", "..kmmmmk..", "...kkkk...", ".........." },  // left stick
        {}, {},                                                                                     // coin, star
        { "..........", "...kkkk...", "..kddddk..", ".kddwwddk.", ".kddwwddk.", ".kwwwwwwk.",
          ".kwwwwwwk.", ".kddwwddk.", ".kddwwddk.", "..kddddk..", "...kkkk...", ".........." },  // +
        { "..........", "..........", ".kkkkkkkk.", "kddddddddk", "kdddwwdddk", "kdddwdwddk",
          "kdddwwdddk", "kdddwdwddk", "kdddwdwddk", "kddddddddk", ".kkkkkkkk.", ".........." },  // R
    };

    // A GameCube controller's: the green A, the red B, the yellow C stick, the purple Z, the grey stick, Start and R.
    const Art gamecube_art[Slots] = {
        { "..........", "...gggg...", "..gGGGGg..", ".gGGwwGGg.", ".gGwGGwGg.", ".gGwGGwGg.",
          ".gGwwwwGg.", ".gGwGGwGg.", ".gGwGGwGg.", "..gGGGGg..", "...gggg...", ".........." },  // A
        { "..........", "...rrrr...", "..rRRRRr..", ".rRwwwRRr.", ".rRwRRwRr.", ".rRwwwRRr.",
          ".rRwRRwRr.", ".rRwRRwRr.", ".rRwwwRRr.", "..rRRRRr..", "...rrrr...", ".........." },  // B
        { "..........", "...yyyy...", "..yYYYYy..", ".yYYYYYYy.", ".yYYkkYYy.", ".yYkkkkYy.",
          ".yYYkkYYy.", ".yYYkkYYy.", ".yYYYYYYy.", "..yYYYYy..", "...yyyy...", ".........." },  // C-Up
        { "..........", "...yyyy...", "..yYYYYy..", ".yYYYYYYy.", ".yYYYkYYy.", ".yYkkkkYy.",
          ".yYkkkkYy.", ".yYYYkYYy.", ".yYYYYYYy.", "..yYYYYy..", "...yyyy...", ".........." },  // C-Right
        { "..........", "...yyyy...", "..yYYYYy..", ".yYYYYYYy.", ".yYYkYYYy.", ".yYkkkkYy.",
          ".yYkkkkYy.", ".yYYkYYYy.", ".yYYYYYYy.", "..yYYYYy..", "...yyyy...", ".........." },  // C-Left
        { "..........", "...yyyy...", "..yYYYYy..", ".yYYYYYYy.", ".yYYkkYYy.", ".yYYkkYYy.",
          ".yYkkkkYy.", ".yYYkkYYy.", ".yYYYYYYy.", "..yYYYYy..", "...yyyy...", ".........." },  // C-Down
        { "..........", "..........", ".pppppppp.", "pPPPPPPPPp", "pPPwwwwPPp", "pPPPPPwPPp",
          "pPPPPwPPPp", "pPPPwPPPPp", "pPPwwwwPPp", "pPPPPPPPPp", ".pppppppp.", ".........." },  // Z
        { "..........", "...kkkk...", "..kllllk..", ".kllmmllk.", ".klmddmlk.", ".klmddmlk.",
          ".klmddmlk.", ".klmddmlk.", ".kllmmllk.", "..kllllk..", "...kkkk...", ".........." },  // stick
        {}, {},                                                                                     // coin, star
        { "..........", "...kkkk...", "..kmmmmk..", ".kmmwwwmk.", ".kmwmmmmk.", ".kmmwwmmk.",
          ".kmmmmwmk.", ".kmmmmwmk.", ".kmwwwmmk.", "..kmmmmk..", "...kkkk...", ".........." },  // Start
        { "..........", "..........", ".kkkkkkkk.", "kmmmmmmmmk", "kmmmwwmmmk", "kmmmwmwmmk",
          "kmmmwwmmmk", "kmmmwmwmmk", "kmmmwmwmmk", "kmmmmmmmmk", ".kkkkkkkk.", ".........." },  // R
    };

    // A font file: its header (three words: the palette's offset, the glyphs' and the letters'), its own glyphs and
    // palette, where its added copy is in the ROM and where the game holds it in RAM.
    struct Font {
        uint32_t file = 0;
        uint32_t header[3] = {};
        uint32_t glyphs_at = 0;     // where glyph slot 0 would start in the file (slots 1-12 are the buttons)
        bool has_letters = true;    // a font; the sprite of the buttons (SpriteFile) has none
        uint32_t colors = 0;
        uint8_t original[Slots * GlyphBytes] = {};
        uint8_t palette_bytes[MaxColors * 2] = {};
        std::vector<uint8_t> us_letters;
        size_t rom_font = 0;  // where the added copy starts in the ROM
        uint32_t ram_at = 0;  // the font's RAM address (0x80xxxxxx), 0 while not found
    };
    constexpr uint32_t FontFiles[] = { 43, 44 };
    // The messages draw their buttons from this file, not from the fonts: a sprite of 12 frames of 10x12 pixels, 8 bits
    // a pixel (the 12 button glyphs, in the fonts' slot order), at 0x14C, over a palette of the fonts' first 69 colours
    // at 0x6EC. Its header: the frames' table at 0x20, the animation at 0xB0, the pixels at 0x14C, the palette at 0x6EC.
    constexpr uint32_t SpriteFile = 52, SpritePixels = 0x14C, SpritePalette = 0x6EC;
    std::vector<Font> fonts;

    constexpr uint32_t WidthTable = 0x800A2194, WidthTableRom = 0xA2D94, Widths = 0x100;
    std::vector<uint8_t> eu_letters;
    uint8_t us_widths[Widths], eu_widths[Widths];
    bool want_european = false;  // a European language chosen
    int applied_european = -1;   // the letters written now: 0 North American, 1 European, -1 none yet
    std::string applied = "?";   // the glyphs written now: "" the game's own, "?" none yet
    u64 last_look = 0;

    constexpr uint32_t MainFs = 0x557E20; // the North American ROM's file system
    constexpr uint32_t FontDir = 0;
    constexpr uint32_t OverlayNow = 0x800CE200; // the overlay running now

    uint32_t be32(std::span<const uint8_t> b, size_t at) {
        return (uint32_t)b[at] << 24 | (uint32_t)b[at + 1] << 16 | (uint32_t)b[at + 2] << 8 | b[at + 3];
    }

    // The file system's LZSS (DecodeData's type 1): flag bytes, 1 KiB window from 0x3BE.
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

    uint8_t byte_at(const uint8_t *ram, uint32_t addr) { return ram[(addr - 0x80000000u) ^ 3]; }
    void set_byte(uint8_t *ram, uint32_t addr, uint8_t v) { ram[(addr - 0x80000000u) ^ 3] = v; }
    uint32_t word_at(const uint8_t *ram, uint32_t addr) { return *(const uint32_t *)(ram + (addr - 0x80000000u)); }

    bool header_at(const uint8_t *ram, uint32_t addr, const Font& f) {
        return word_at(ram, addr) == f.header[0] && word_at(ram, addr + 4) == f.header[1]
               && word_at(ram, addr + 8) == f.header[2];
    }

    // A font's glyph slots 1-12 for a set: the game's own for "".
    void build_set(const Font& f, const std::string& set, uint8_t out[Slots * GlyphBytes]) {
        std::memcpy(out, f.original, Slots * GlyphBytes);
        if (set.empty())
            return;
        Rgb pal[MaxColors];
        bool opaque[MaxColors];
        for (uint32_t i = 0; i < f.colors; i++) {
            const uint16_t v = (uint16_t)(f.palette_bytes[2 * i] << 8 | f.palette_bytes[2 * i + 1]);
            pal[i] = { (uint8_t)(((v >> 11) & 31) * 255 / 31), (uint8_t)(((v >> 6) & 31) * 255 / 31),
                       (uint8_t)(((v >> 1) & 31) * 255 / 31) };
            opaque[i] = (v & 1) != 0;
        }
        const Art *art = set == "gamecube" ? gamecube_art : switch_art;
        for (int s = 0; s < Slots; s++) {
            if ((s + FirstSlot == CoinSlot) || (s + FirstSlot == StarSlot) || art[s][0] == nullptr)
                continue;
            for (int y = 0; y < GlyphH; y++) {
                for (int x = 0; x < GlyphW; x++) {
                    const char c = art[s][y][x];
                    uint8_t index = 0;
                    if (c != '.') {
                        const Rgb want = colour_of(c);
                        int best = 0, best_d = 1 << 30;
                        for (uint32_t i = 1; i < f.colors; i++) {
                            if (!opaque[i])
                                continue;
                            const int dr = pal[i].r - want.r, dg = pal[i].g - want.g, db = pal[i].b - want.b;
                            const int d = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
                            if (d < best_d) {
                                best_d = d;
                                best = (int)i;
                            }
                        }
                        index = (uint8_t)best;
                    }
                    out[s * GlyphBytes + y * GlyphW + x] = index;
                }
            }
        }
    }

    // Finds a font in RAM (the one the game loaded), or 0.
    uint32_t find_font(const uint8_t *ram, const Font& f) {
        for (uint32_t off = 0x1000; off + f.header[2] < RdramSize; off += 4) {
            if (*(const uint32_t *)(ram + off) == f.header[0] && header_at(ram, 0x80000000u + off, f))
                return 0x80000000u + off;
        }
        return 0;
    }

    // A file of the file system as stored (size, packing, data) unpacked, or empty.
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

    // A font's header: the palette at 0xC, the glyphs after it, the letters (208 of 60 bytes) after 16 glyphs.
    bool font_header_ok(const std::vector<uint8_t>& font) {
        if (font.size() < 12)
            return false;
        const uint32_t pal = be32(font, 0), glyphs = be32(font, 4), letters = be32(font, 8);
        return pal == PaletteAt && glyphs > pal && (glyphs - pal) / 2 <= MaxColors && letters == glyphs + 16 * GlyphBytes
               && font.size() == letters + LettersSize;
    }
}

// The game entry's on_init_callback (main.cpp): the languages' banks first (nx_language.cpp), then the fonts' copies.
void nx_game_on_init(uint8_t *rdram, recomp_context *ctx) {
    nx_language_on_init(rdram, ctx);
    // A restart (recomp::restart_game) loads the stored ROM again: everything is added again.
    fonts.clear();
    applied_european = -1;
    applied = "?";
    const std::span<const uint8_t> rom = recomp::get_rom();
    if (rom.size() < MainFs + 8 || be32(rom, MainFs) == 0 || be32(rom, MainFs) > 200)
        return;
    const uint32_t dir = MainFs + be32(rom, MainFs + 4 + 4 * FontDir);
    std::vector<Font> found;
    std::vector<std::vector<uint8_t>> datas;
    std::vector<size_t> entries;
    for (uint32_t file_no : FontFiles) {
        if (dir + 4 + 4 * (file_no + 1) > rom.size() || be32(rom, dir) <= file_no)
            break;
        const size_t entry = dir + 4 + 4 * file_no;
        const uint32_t file = dir + be32(rom, entry);
        if (file + 8 > rom.size())
            break;
        std::vector<uint8_t> font = unpack_file(rom.subspan(file));
        if (!font_header_ok(font))
            break;
        Font f;
        f.file = file_no;
        for (int i = 0; i < 3; i++)
            f.header[i] = be32(font, 4 * i);
        f.glyphs_at = f.header[1];
        f.colors = (f.header[1] - f.header[0]) / 2;
        std::memcpy(f.original, font.data() + f.header[1] + FirstSlot * GlyphBytes, Slots * GlyphBytes);
        std::memcpy(f.palette_bytes, font.data() + PaletteAt, f.colors * 2);
        f.us_letters.assign(font.begin() + f.header[2], font.end());
        found.push_back(std::move(f));
        datas.push_back(std::move(font));
        entries.push_back(entry);
    }
    if (found.size() != std::size(FontFiles)) {
        printf("[nx] button glyphs: the fonts are not where Mario Party 3 (USA) has them\n");
        return;
    }
    if (dir + 4 + 4 * (SpriteFile + 1) <= rom.size() && be32(rom, dir) > SpriteFile) {
        const size_t entry = dir + 4 + 4 * SpriteFile;
        const uint32_t file = dir + be32(rom, entry);
        std::vector<uint8_t> sprite = file + 8 <= rom.size() ? unpack_file(rom.subspan(file)) : std::vector<uint8_t>{};
        if (sprite.size() > SpritePalette && be32(sprite, 0) == 0x20 && be32(sprite, 8) == SpritePixels
            && be32(sprite, 12) == SpritePalette && SpritePixels + Slots * GlyphBytes == SpritePalette
            && (sprite.size() - SpritePalette) / 2 <= MaxColors) {
            Font f;
            f.file = SpriteFile;
            for (int i = 0; i < 3; i++)
                f.header[i] = be32(sprite, 4 * i);
            f.glyphs_at = SpritePixels - FirstSlot * GlyphBytes;
            f.has_letters = false;
            f.colors = (uint32_t)(sprite.size() - SpritePalette) / 2;
            std::memcpy(f.original, sprite.data() + SpritePixels, Slots * GlyphBytes);
            std::memcpy(f.palette_bytes, sprite.data() + SpritePalette, f.colors * 2);
            found.push_back(std::move(f));
            datas.push_back(std::move(sprite));
            entries.push_back(entry);
        } else {
            printf("[nx] button glyphs: the messages' button sprite is not where Mario Party 3 (USA) has it\n");
        }
    }
    // The copies: each one's file header (size, not packed) and the font, from the next 64 KiB past the ROM's end.
    size_t at = (rom.size() + 0xFFFF) & ~(size_t)0xFFFF, end = at;
    for (const auto& d : datas)
        end += 8 + ((d.size() + 15) & ~(size_t)15);
    std::vector<uint8_t> out(end, 0);
    std::memcpy(out.data(), rom.data(), rom.size());
    for (size_t i = 0; i < found.size(); i++) {
        const uint32_t size = (uint32_t)datas[i].size(), rel = (uint32_t)(at - dir);
        const size_t entry = entries[i];
        out[entry] = rel >> 24; out[entry + 1] = rel >> 16; out[entry + 2] = rel >> 8; out[entry + 3] = rel;
        out[at] = size >> 24; out[at + 1] = size >> 16; out[at + 2] = size >> 8; out[at + 3] = size;
        std::memcpy(out.data() + at + 8, datas[i].data(), size);
        found[i].rom_font = at + 8;
        printf("[nx] button glyphs: font %u added to the ROM at 0x%zX\n", found[i].file, at);
        at += 8 + ((size + 15) & ~(size_t)15);
    }
    if (WidthTableRom + Widths <= rom.size())
        std::memcpy(us_widths, rom.data() + WidthTableRom, Widths);
    nx_images_add(out);
    recomp::set_rom_contents(std::move(out));
    fonts = std::move(found);
}

// From the game's input poll, on the game's thread: keeps the button glyphs the wanted ones, in the ROM's copies of the
// fonts and in the game's RAM copy when it holds one.
bool combined_guest_running(); // Star Roll Trilogy: src/combined.cpp

void nx_glyphs_poll() {
    // A guest's RDRAM in place (Star Roll Trilogy): MP3's addresses mean nothing there.
    if (combined_guest_running())
        return;
    uint8_t *ram = nx_game_rdram();
    if (ram == nullptr)
        return;
    {
        // The overlay playing, logged on each change so the [perf] lines say which scene they measure.
        static int32_t last_overlay = -1;
        const int32_t overlay = *reinterpret_cast<const int32_t *>(ram + (OverlayNow - 0x80000000));
        if (overlay != last_overlay) {
            last_overlay = overlay;
            printf("[scene] overlay 0x%02X\n", unsigned(overlay));
        }
    }
    if (fonts.empty())
        return;
    const std::string want = nx_prompts_wanted();
    nx_images_poll(ram, want);
    bool ram_new = false;
    // The game holds one font at a time, and the buttons' sprite beside it: each is looked for, once a second, while
    // the RAM holds none of its kind.
    bool no_font = true, no_sprite = true;
    for (Font& f : fonts) {
        if (f.ram_at != 0 && !header_at(ram, f.ram_at, f))
            f.ram_at = 0; // freed: the next one comes from the ROM, already with the wanted glyphs
        if (f.ram_at != 0)
            (f.has_letters ? no_font : no_sprite) = false;
    }
    if (no_font || no_sprite) {
        const u64 now = armGetSystemTick();
        if (armTicksToNs(now - last_look) >= 1000000000ull) {
            last_look = now;
            for (Font& f : fonts) {
                if (!(f.has_letters ? no_font : no_sprite))
                    continue;
                f.ram_at = find_font(ram, f);
                if (f.ram_at != 0) {
                    ram_new = true;
                    printf("[nx] button glyphs: font %u in RAM at 0x%08X\n", f.file, f.ram_at);
                }
            }
        }
    }
    const std::span<const uint8_t> rom = recomp::get_rom();
    uint8_t *rom_bytes = const_cast<uint8_t *>(rom.data());
    if (eu_letters.size() == LettersSize && (ram_new || (int)want_european != applied_european)) {
        for (Font& f : fonts) {
            if (!f.has_letters)
                continue;
            const std::vector<uint8_t>& src = want_european ? eu_letters : f.us_letters;
            if (f.rom_font + f.header[2] + src.size() <= rom.size())
                std::memcpy(rom_bytes + f.rom_font + f.header[2], src.data(), src.size());
            if (f.ram_at != 0)
                for (size_t i = 0; i < src.size(); i++)
                    set_byte(ram, f.ram_at + f.header[2] + i, src[i]);
        }
        const uint8_t *widths = want_european ? eu_widths : us_widths;
        for (uint32_t i = 0; i < Widths; i++)
            set_byte(ram, WidthTable + i, widths[i]);
        if ((int)want_european != applied_european)
            printf("[nx] letters: %s\n", want_european ? "European, with accents" : "North American");
        applied_european = want_european;
    }
    if (want == applied && !ram_new)
        return;
    for (Font& f : fonts) {
        uint8_t glyphs[Slots * GlyphBytes];
        build_set(f, want, glyphs);
        const size_t rom_glyphs = f.rom_font + f.glyphs_at + FirstSlot * GlyphBytes;
        if (rom_glyphs + sizeof(glyphs) <= rom.size())
            std::memcpy(rom_bytes + rom_glyphs, glyphs, sizeof(glyphs));
        if (f.ram_at != 0) {
            const uint32_t at = f.ram_at + f.glyphs_at + FirstSlot * GlyphBytes;
            for (size_t i = 0; i < sizeof(glyphs); i++)
                set_byte(ram, at + i, glyphs[i]);
        }
    }
    if (want != applied)
        printf("[nx] button glyphs: %s\n", want.empty() ? "the game's own" : want.c_str());
    applied = want;
}

// From nx_language.cpp's on_init: the European ROM's font (its file as the file system stores it: size, packing,
// data) and its width table. Kept only when its letters are as many as the North American fonts'.
void nx_glyphs_european_font(std::span<const uint8_t> file, std::span<const uint8_t> widths) {
    eu_letters.clear();
    if (widths.size() < Widths)
        return;
    const std::vector<uint8_t> font = unpack_file(file);
    if (!font_header_ok(font)) {
        printf("[nx] letters: the European font is not where Mario Party 3 (Europe) has it\n");
        return;
    }
    eu_letters.assign(font.begin() + be32(font, 8), font.end());
    std::memcpy(eu_widths, widths.data(), Widths);
}

// From nx_language.cpp: a European language chosen (the European letters) or English.
void nx_glyphs_european_letters(bool european) {
    want_european = european;
}
