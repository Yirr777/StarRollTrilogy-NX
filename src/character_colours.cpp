// The other seven characters in the colours the coin bank sells (docs/decisions.md, 107), as src/yoshi.cpp does Yoshi:
// every file the three games unpack is handed to combined_character_file by their patches (mp1-patches/yoshi.c and its
// fellows), and what is a character's in it is recoloured where it lies, before the game has seen it. Only colours
// change, never a size, a name or an attribute.
//
// Yoshi is a skin and shoes. These wear clothes, which a colour takes apart: a cap may turn white and the overalls red.
// So each has a list of bands, a span of hues that is a piece of theirs in some places (Band), and a colour is what each
// piece becomes (Look). Where a cap and a shirt are of one colour, the meshes tell them apart in a model, the head's
// from the others', and in a picture where the face is does (character_files.h's `nose` and `chin`).
//
// Models are known by their textures' names, pictures by their contents (character_files.h, for the US releases).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string_view>
#include <vector>

#include "recomp.h"

#include "bank.h"
#include "character_colours.h"
#include "character_files.h"
#include "recolour.h"
#include "yoshi.h"

namespace {
    using namespace recolour;

    enum Character { MARIO, LUIGI, PEACH, YOSHI, WARIO, DK, WALUIGI, DAISY, NOBODY };

    // The pieces a look colours, by who wears them.
    constexpr int PIECES = 5;
    enum Mans { CAP, SHIRT, OVERALLS, SHOES, EMBLEM };
    enum Ladys { DRESS, TRIM, BROOCH, CROWN, HAIR };
    enum Kongs { FUR, TIE, LETTERS };

    constexpr uint32_t OWN = 0xFFFFFFFF; // the piece as it is
    using Look = std::array<uint32_t, PIECES>;
    constexpr Look NONE = { OWN, OWN, OWN, OWN, OWN };
    constexpr Look LOOKS[8][COMBINED_CHARACTER_COLOURS] = {
        { // Mario: cap, shirt, overalls. The cap's M stays red.
            { 0xF8F8F8, 0xF8F8F8, 0xE81010, OWN, OWN },     // Fire
            { 0x9CDCFF, 0x9CDCFF, 0xE81010, OWN, OWN },     // Ice
            { OWN, 0x1C2C8C, 0xE81010, OWN, OWN },          // Classic
            { 0xF0B818, 0xF0B818, 0xD89810, OWN, OWN },     // Gold
            { 0x2C1840, 0x2A2470, 0x2C1840, OWN, OWN },     // Shadow
        },
        { // Luigi
            { 0xF8F8F8, 0xF8F8F8, 0x10A020, OWN, OWN },     // Fire
            { 0x9CDCFF, 0x9CDCFF, 0x10A020, OWN, OWN },     // Ice
            { OWN, 0x1C2C8C, 0x10A020, OWN, OWN },          // Classic
            { 0x0C4C1C, 0x0C4C1C, 0x202024, 0x18181C, OWN }, // Mr. L
            { 0x78F020, 0x78F020, 0x60E018, OWN, OWN },     // Gooigi
        },
        { // Peach: dress, trim, brooch, crown, hair
            { 0xFAFAFA, 0xE81818, 0xE81010, OWN, OWN },     // Fire
            { 0xA8E0FF, 0xF8FCFF, 0x10D0F0, OWN, OWN },     // Ice
            { 0x38C8C0, 0xE8F0F4, OWN, OWN, 0xF4ECB0 },     // Rosalina
            { 0xF0BC20, 0xFAFAFA, OWN, 0xFFC800, OWN },     // Gold
            { 0x3C1450, 0xC01028, OWN, OWN, OWN },          // Shadow Queen
        },
        {}, // Yoshi's are src/yoshi.cpp's
        { // Wario: cap, shirt, overalls, shoes, the cap's W
            { 0xF8F8F8, 0xF8F8F8, 0xF8D000, OWN, 0x7C10C0 }, // Fire
            { 0xA8E0FF, 0xA8E0FF, OWN, OWN, OWN },          // Ice
            { 0x1C2C7C, OWN, 0x4870A8, OWN, 0xFFD800 },     // Biker
            { 0xF0B818, 0xF0B818, 0xD89810, OWN, OWN },     // Gold
            { 0x242428, 0x242428, 0x981020, OWN, 0xC01828 }, // Vampire
        },
        { // Donkey Kong: fur, tie, its letters
            { 0xF4ECDC, 0xF01010, OWN, OWN, OWN },          // Fire
            { 0xA8DCF8, 0x1C2C9C, OWN, OWN, OWN },          // Ice
            { 0xE8B020, 0xF01010, OWN, OWN, OWN },          // Gold
            { 0x28282C, 0xF01010, OWN, OWN, OWN },          // Black
            { 0x5C2090, 0xF8D800, 0xE01010, OWN, OWN },     // Grape
        },
        { // Waluigi: cap, shirt, overalls, shoes, the cap's Γ
            { 0xF8F8F8, 0xF8F8F8, 0x7020B0, OWN, 0x7020B0 }, // Fire
            { 0xA8E0FF, 0xA8E0FF, 0x281C60, OWN, OWN },     // Ice
            { 0x4C1C90, 0x4C1C90, 0x182458, 0xFFE000, OWN }, // Tennis
            { 0xF0B818, 0xF0B818, 0x281838, OWN, 0x7020B0 }, // Gold
            { 0x202024, 0xA020FF, 0x18181C, OWN, OWN },     // Midnight
        },
        { // Daisy: dress, trim, brooch, crown, hair
            { 0xFAFAFA, 0xFF8010, 0xFF8010, OWN, OWN },     // Fire
            { 0xA8E0FF, OWN, 0x20E0D0, OWN, OWN },          // Ice
            { 0xFFE820, OWN, OWN, OWN, 0xB04818 },          // Classic
            { 0x188840, 0xF0C020, OWN, OWN, OWN },          // Emerald
            { 0x6420A8, 0xF0C020, 0xF8F8F8, OWN, OWN },     // Royal
        },
    };

    // Where a band counts: a texture's texels by the mesh they are on (a lady's arms and hands apart, for her gloves), a
    // face's texture, a model's plain colours, a picture's cap, body and face, a thing of theirs (a car, a ball).
    enum Place : uint16_t {
        HEAD = 1, BODY = 2, HANDS = 4, FACE = 8, HEAD_PLAIN = 16, BODY_PLAIN = 32, HEAD_PICTURE = 64, BODY_PICTURE = 128,
        THING = 256, FACE_PICTURE = 512,
        HEADS = HEAD | HEAD_PLAIN | HEAD_PICTURE, BODIES = BODY | HANDS | BODY_PLAIN | BODY_PICTURE,
    };
    // A piece of a character by its colours: the hues `from` to `to` (below 0 for a span over red) of at least this
    // saturation and of a brightness in `dark` to `light`, in `places`. `flat` is the colour it has where nothing shades it.
    // One of saturation -1 is a piece of white or black instead, whatever its hue: `flat` says which.
    struct Band { int piece; float from, to, saturation, dark, light; uint32_t flat; uint16_t places; };
    constexpr float WHITE_OR_BLACK = -1;
    constexpr int BANDS = 6;
    using Bands = std::array<Band, BANDS>;
    [[maybe_unused]] constexpr Band NO_BAND = { -1, 0, 0, 0, 0, 0, 0, 0 };
    constexpr Bands WEARS[8] = {
        { { // Mario
            { CAP, -20, 14, 0.5f, 0, 1, 0xFF0000, HEADS | THING },
            { SHIRT, -34, 14, 0.5f, 0, 1, 0xFF0000, BODIES },
            { OVERALLS, 222, 262, 0.5f, 0, 1, 0x0000FD, BODIES },
            NO_BAND, NO_BAND, NO_BAND } },
        { { // Luigi
            { CAP, 92, 156, 0.4f, 0, 1, 0x008E00, HEADS | THING },
            { SHIRT, 92, 160, 0.4f, 0, 1, 0x008E00, BODIES },
            { OVERALLS, 215, 262, 0.5f, 0, 1, 0x0000FD, BODIES },
            { SHOES, 15, 42, 0.7f, 0, 0.5f, 0x3F1F00, BODY | BODY_PLAIN | BODY_PICTURE },
            NO_BAND, NO_BAND } },
        { { // Peach
            { DRESS, 290, 322, 0.2f, 0, 1, 0xFF79DD, BODIES | THING },
            { TRIM, 324, 350, 0.4f, 0, 1, 0xFF0083, BODIES },
            { BROOCH, 215, 252, 0.5f, 0, 1, 0x0705DD, BODY | BODY_PLAIN | BODY_PICTURE },
            { CROWN, 50, 66, 0.4f, 0, 1, 0xFDFF56, HEAD },
            { HAIR, 42, 66, 0.5f, 0, 1, 0xE5E500, HEAD_PLAIN | FACE | HEAD_PICTURE | FACE_PICTURE | BODY_PICTURE },
            NO_BAND } },
        {},
        { { // Wario
            { CAP, 36, 54, 0.75f, 0, 1, 0xFDBF00, HEADS | THING },
            { SHIRT, 36, 54, 0.75f, 0, 1, 0xFDBF00, BODIES },
            { OVERALLS, 262, 300, 0.5f, 0, 1, 0x7C00BC, BODIES },
            { EMBLEM, 198, 226, 0.8f, 0, 1, 0x0080FD, HEAD | HEAD_PICTURE },
            NO_BAND, NO_BAND } },
        { { // Donkey Kong
            { FUR, 8, 25, 0.72f, 0, 1, 0x902F00, HEADS | BODIES | FACE | FACE_PICTURE | THING },
            { TIE, -10, 6, 0.8f, 0, 1, 0xE60000, BODIES },
            { LETTERS, 46, 66, 0.8f, 0.7f, 1, 0xFDFF00, BODY | BODY_PICTURE },
            NO_BAND, NO_BAND, NO_BAND } },
        { { // Waluigi
            { CAP, 246, 285, 0.5f, 0.16f, 1, 0x340080, HEADS | THING },
            { SHIRT, 246, 285, 0.5f, 0.16f, 1, 0x340080, BODIES },
            { OVERALLS, 0, 0, WHITE_OR_BLACK, 0, 0.2f, 0x000000, BODY },
            { SHOES, 4, 22, 0.85f, 0.5f, 1, 0xE63300, BODY | BODY_PLAIN },
            { EMBLEM, 50, 66, 0.8f, 0.5f, 1, 0xFDFF00, HEAD | HEAD_PICTURE },
            NO_BAND } },
        { { // Daisy
            { DRESS, 40, 58, 0.25f, 0, 1, 0xEFCA11, BODIES | THING },
            { TRIM, 0, 0, WHITE_OR_BLACK, 0.6f, 1, 0xFDFDFD, BODY },
            { BROOCH, 162, 188, 0.5f, 0, 1, 0x1ABFAF, BODY | BODY_PLAIN | BODY_PICTURE },
            { HAIR, 12, 34, 0.68f, 0, 1, 0xE37B25, HEAD_PLAIN | HEAD_PICTURE | FACE_PICTURE | BODY_PICTURE },
            NO_BAND, NO_BAND } },
    };

    float luma(const Rgb& c) { return (0.3f * c.c[0] + 0.59f * c.c[1] + 0.11f * c.c[2]) / 255; }
    Rgb rgb(uint32_t c) { return { { (float)(c >> 16 & 255), (float)(c >> 8 & 255), (float)(c & 255) } }; }

    // How much of band `b` a colour is, 0 to 1.
    float share(const Rgb& was, const Band& b) {
        const auto [r, g, bl] = was.c;
        const float hi = std::max({ r, g, bl }), lo = std::min({ r, g, bl }), chroma = hi - lo, v = hi / 255;
        if (b.saturation < 0) {
            return b.flat == 0 ? ramp(v, b.light + 0.08f, b.light) : ramp(v, b.dark - 0.1f, b.dark) * ramp(hi > 0 ? chroma / hi : 1, 0.25f, 0.12f);
        }
        if (chroma < 6) {
            return 0;
        }
        float hue = hi == g ? 120 + 60 * (bl - r) / chroma : hi == r ? 60 * (g - bl) / chroma : 240 + 60 * (r - g) / chroma;
        if (hue > b.to + 8) {
            hue -= 360;
        }
        else if (hue < b.from - 8) {
            hue += 360;
        }
        return ramp(hue, b.from - 5, b.from) * ramp(hue, b.to + 4, b.to) * ramp(chroma / hi, b.saturation - 0.12f, b.saturation)
            * ramp(v, b.dark - 0.06f, b.dark) * (b.light >= 1 ? 1 : ramp(v, b.light + 0.06f, b.light));
    }
    // A colour of band `b` in `to`: it is taken as so much of the piece's own colour and white over it, so a shade stays a
    // shade, a shine a shine, and an edge that fades into white fades. The shades of a light colour are lifted: as dark as
    // a dark one's they would be dirt.
    Rgb turned(const Rgb& was, const Band& b, const Rgb& to) {
        const float hi = std::max({ was.c[0], was.c[1], was.c[2] }), lo = std::min({ was.c[0], was.c[1], was.c[2] });
        const float lift = luma(to) > 0.7f ? 0.7f : 1;
        float strength, white = 0;
        if (b.saturation < 0) {
            strength = b.flat == 0 ? 0.8f + hi / 255 * 1.5f : hi / 253;
        }
        else {
            const Rgb flat = rgb(b.flat);
            const float top = std::max({ flat.c[0], flat.c[1], flat.c[2] }), low = std::min({ flat.c[0], flat.c[1], flat.c[2] });
            strength = (hi - lo) / (top - low);
            white = std::max(0.0f, lo - strength * low);
        }
        strength = std::min(std::pow(strength, lift), 1.2f);
        Rgb out;
        for (int i = 0; i < 3; i++) {
            out.c[i] = std::min(255.0f, to.c[i] * strength + white);
        }
        return out;
    }
    // A colour of `who` at `place` in `look`.
    Rgb worn(const Rgb& was, int who, const Look& look, uint16_t place) {
        float most = 0;
        const Band* mine = nullptr;
        for (const Band& b : WEARS[who]) {
            if (b.piece < 0 || (b.places & place) == 0) {
                continue;
            }
            const float part = share(was, b);
            if (part > most) {
                most = part;
                mine = &b;
            }
        }
        if (mine == nullptr || look[mine->piece] == OWN) {
            return was;
        }
        const Rgb now = turned(was, *mine, rgb(look[mine->piece]));
        Rgb out;
        for (int i = 0; i < 3; i++) {
            out.c[i] = was.c[i] + (now.c[i] - was.c[i]) * most;
        }
        return out;
    }

    // The pixels that are Mario's M or Luigi's L, which are of their cap's colour, on white: the groups of it with white
    // around them, clear of the picture's top and bottom. They keep that colour on a cap of another.
    std::vector<bool> letters(int w, int h, int who, auto&& colour) {
        std::vector<bool> letter(w * h);
        if (who != MARIO && who != LUIGI) {
            return letter;
        }
        std::vector<bool> cap(w * h), seen(w * h);
        for (int i = 0; i < w * h; i++) {
            cap[i] = share(colour(i), WEARS[who][0]) > 0.4f;
        }
        for (int start = 0; start < w * h; start++) {
            if (seen[start] || !cap[start]) {
                continue;
            }
            std::vector<int> group{ start };
            seen[start] = true;
            int white = 0, other = 0;
            bool inside = true;
            for (size_t n = 0; n < group.size(); n++) {
                const int x = group[n] % w, y = group[n] / w;
                inside = inside && y > 0 && y < h - 1;
                for (const auto& [dx, dy] : { std::pair{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) {
                    if (x + dx < 0 || x + dx >= w || y + dy < 0 || y + dy >= h) {
                        continue;
                    }
                    const int at = (y + dy) * w + x + dx;
                    if (!cap[at]) {
                        const Rgb c = colour(at);
                        (std::min({ c.c[0], c.c[1], c.c[2] }) >= 0x80 ? white : other)++;
                    }
                    else if (!seen[at]) {
                        seen[at] = true;
                        group.push_back(at);
                    }
                }
            }
            if (inside && group.size() >= 3 && white >= 4 && white > 4 * other) {
                for (int at : group) {
                    letter[at] = true;
                }
            }
        }
        return letter;
    }

    // Whose a model's texture is, by its name, and whether it is a thing of theirs or their face.
    struct Owner { int who = NOBODY; bool thing = false, face = false; };
    Owner owner_of(std::string_view name) {
        if (name.ends_with("_DEF")) {
            name.remove_suffix(4);
        }
        const auto starts = [&](std::string_view s) { return name.starts_with(s); };
        // c<number><level>_<texture>, as MP2's and MP3's players' models have them, and their pictures on a card (b).
        if (name.size() > 5 && name[0] == 'c' && (name[4] == 'l' || name[4] == 'm' || name[4] == 'n' || name[4] == 'b')) {
            static constexpr struct { std::string_view number; int who; } numbers[] = { { "000", MARIO }, { "001", LUIGI },
                { "002", PEACH }, { "004", WARIO }, { "005", DK }, { "300", WALUIGI }, { "301", DAISY } };
            for (const auto& n : numbers) {
                if (name.substr(1, 3) == n.number) {
                    return { n.who, false, name.substr(5) == "_0" && name[4] != 'b' };
                }
            }
            return {};
        }
        // MP1's players', and what the minigames have of them by name.
        static constexpr struct { std::string_view name; int who; bool whole = false, thing = false, face = false; } known[] = {
            { "ma_l_3", MARIO, false, false, true }, { "ma_l_", MARIO }, { "ma", MARIO, true }, { "mario_kao2", MARIO },
            { "mario_kao", MARIO }, { "ma_pin", MARIO }, { "001_fu", LUIGI }, { "luigi_kao", LUIGI }, { "luigi_capLOD", LUIGI },
            { "luigi_lod", LUIGI, false, false, true }, { "lu", LUIGI, true }, { "lu_face1", LUIGI }, { "lu_pin", LUIGI },
            { "pe_lod1", PEACH, false, false, true }, { "pe_lod", PEACH }, { "peach_", PEACH }, { "wario_", WARIO },
            { "c005tex_new", DK }, { "donky", DK }, { "donlod_", DK },
            { "car_T01M", MARIO, false, true }, { "car_T01L", LUIGI, false, true }, { "car_T01P", PEACH, false, true },
            { "car_T01_", WARIO, false, true }, { "car_T01D", DK, false, true }, { "car_m", MARIO, true, true },
            { "car_l", LUIGI, true, true }, { "car_p", PEACH, true, true }, { "car_w", WARIO, true, true },
            { "car_d", DK, true, true }, { "143m2_shell", MARIO, false, true }, { "143l2_shell", LUIGI, false, true },
            { "143p2_shell", PEACH, false, true }, { "143w2_shell", WARIO, false, true }, { "143d2_shell", DK, false, true },
            { "m235_boat001", MARIO, false, true }, { "m235_boat002", LUIGI, false, true }, { "m235_boat003", PEACH, false, true },
            { "m235_boat005", WARIO, false, true }, { "m235_boat006", DK, false, true }, { "m235_boat007", WALUIGI, false, true },
            { "m235_boat008", DAISY, false, true }, { "waru", WALUIGI, true }, { "waruigi", WALUIGI }, { "waruiji", WALUIGI },
            { "donkie", DK }, { "donkey", DK, true }, { "164_car_luiji", LUIGI, false, true }, { "111_ruige", LUIGI },
        };
        for (const auto& k : known) {
            if (k.whole ? name == k.name : starts(k.name)) {
                return { k.who, k.thing, k.face };
            }
        }
        // Pictures of them in a minigame or on a board, <what>_<name> or <name><number>.
        for (std::string_view what : { "111_", "m223_", "ic_", "kao_", "n_", "w1_", "w2_", "w3_", "w4_", "w5_", "w2ku_", "w3ku_",
                 "w5ku_", "kuppa_", "164_car_", "car_tex_", "baln_tex_", "" }) {
            if (!starts(what)) {
                continue;
            }
            const std::string_view rest = name.substr(what.size());
            static constexpr struct { std::string_view name; int who; } names[] = { { "mario", MARIO }, { "luigi", LUIGI },
                { "luige", LUIGI }, { "peach", PEACH }, { "waluigi", WALUIGI }, { "wario", WARIO }, { "donkey", DK },
                { "donky", DK }, { "daigi", DAISY }, { "deigi", DAISY }, { "daisy", DAISY } };
            for (const auto& n : names) {
                // Their name alone, or a number after it: not a floor's or an eye's named for them.
                if (rest.starts_with(n.name) && (rest.size() == n.name.size() || rest[n.name.size()] == '_'
                        || rest[n.name.size()] == '.' || (rest[n.name.size()] >= '0' && rest[n.name.size()] <= '9'))
                    && (!what.empty() || rest.size() == n.name.size() || rest[n.name.size()] != '_')) {
                    return { n.who, what.find("car") != what.npos || what == "baln_tex_", false };
                }
            }
            if (!what.empty()) {
                return {};
            }
        }
        return {};
    }

    // A model's meshes as the bands' places have them.
    uint8_t mesh_place(std::string_view name, bool lady, bool men_too) {
        const auto has = [&](std::string_view s) { return name.find(s) != name.npos; };
        if (has("atama") || has("atanma") || name == "head" || name.ends_with("_head") || name.ends_with("-head")
            || name.ends_with("-head_1") || name == "bmerge1" || name.ends_with("-bmerge1")
            || (!men_too && (has("bmerge10") || has("cone7_2") || has("cone7_3")))) {
            return HEAD;
        }
        return lady && (has("bmerge13") || has("bmerge14") || has("bmerge15") || has("bmerge16") || has("bmerge17") || has("bmerge18"))
            ? HANDS : BODY;
    }

    struct Chunk { uint32_t tag; std::span<uint8_t> data; };
    constexpr uint32_t STRG = 0x53545247, BMP1 = 0x424D5031, PAL1 = 0x50414C31, COL1 = 0x434F4C31, MAT1 = 0x4D415431,
        ATR1 = 0x41545231, FAC1 = 0x46414331, OBJ1 = 0x4F424A31;

    float f32(std::span<const uint8_t> d, size_t at) {
        const uint32_t v = u32(d, at);
        float f;
        memcpy(&f, &v, 4);
        return std::isfinite(f) ? f : 0;
    }

    // Which places' meshes a model's textures are on, texel by texel, and its plain colours.
    struct Texture {
        uint16_t id; size_t w, h; std::span<uint8_t> pixels; int bits; uint16_t palette; Owner owner;
        std::vector<uint8_t> on;
    };
    void find_places(const std::vector<Chunk>& chunks, const std::vector<std::string_view>& names, bool lady,
        std::vector<Texture>& textures, std::vector<uint8_t>& plain) {
        std::span<const uint8_t> objects, faces, attributes, materials;
        for (const Chunk& c : chunks) {
            (c.tag == OBJ1 ? objects : c.tag == FAC1 ? faces : c.tag == ATR1 ? attributes : c.tag == MAT1 ? materials
                : objects) = c.tag == OBJ1 || c.tag == FAC1 || c.tag == ATR1 || c.tag == MAT1 ? std::span<const uint8_t>(c.data)
                : objects;
        }
        // Where each face starts.
        std::vector<size_t> at;
        for (size_t p = 7; at.size() < u16(faces, 0) && p + 2 <= faces.size();) {
            at.push_back(p);
            p += 2 + 12 * (faces[p + 1] == 0x35 ? 4 : 3) + 4;
        }
        struct Mesh { std::string_view name; size_t first, count; };
        std::vector<Mesh> meshes;
        bool atama = false;
        for (size_t i = 0, p = 5; i < u16(objects, 0) && p + 9 <= objects.size(); i++, p += 2 + objects[p]) {
            if (objects[p + 1] == 0x3A && u16(objects, p + 2) < names.size()) {
                meshes.push_back({ names[u16(objects, p + 2)], u16(objects, p + 5), u16(objects, p + 7) });
                atama = atama || meshes.back().name.find("atama") != std::string_view::npos;
            }
        }
        for (const Mesh& m : meshes) {
            const uint8_t place = mesh_place(m.name, lady, atama);
            for (size_t f = m.first; f < m.first + m.count && f < at.size(); f++) {
                const int corners = faces[at[f] + 1] == 0x35 ? 4 : 3;
                const size_t end = at[f] + 2 + 12 * corners;
                const uint16_t material = u16(faces, end), attribute = u16(faces, end + 2);
                const auto texture = attribute == 0xFFFF ? textures.end() : std::find_if(textures.begin(), textures.end(),
                    [&](const Texture& t) { return 2 + 13 * (size_t)attribute + 12 <= attributes.size()
                        && t.id == u16(attributes, 2 + 13 * (size_t)attribute + 10); });
                if (texture == textures.end()) {
                    if (attribute == 0xFFFF && 2 + 12 * (size_t)material + 4 <= materials.size()) {
                        for (int k = 0; k < 2; k++) { // its ambient colour and its diffuse one
                            const uint16_t colour = u16(materials, 2 + 12 * (size_t)material + 2 * k);
                            if (colour < plain.size()) {
                                plain[colour] |= place;
                            }
                        }
                    }
                    continue;
                }
                const float w = (float)texture->w, h = (float)texture->h;
                float x[4], y[4];
                for (int k = 0; k < corners; k++) {
                    x[k] = f32(faces, at[f] + 2 + 12 * k + 4) * w;
                    y[k] = f32(faces, at[f] + 2 + 12 * k + 8) * h;
                }
                for (int t = 0; t < corners - 2; t++) {
                    const float x0 = x[0], y0 = y[0], x1 = x[t + 1], y1 = y[t + 1], x2 = x[t + 2], y2 = y[t + 2];
                    const float area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
                    const float left = std::min({ x0, x1, x2 }), right = std::max({ x0, x1, x2 }), top = std::min({ y0, y1, y2 }),
                        bottom = std::max({ y0, y1, y2 });
                    if (std::abs(area) < 1e-6f || right - left > 400 || bottom - top > 400 || std::abs(left) > 1e6f || std::abs(top) > 1e6f) {
                        continue;
                    }
                    for (int py = (int)std::floor(top) - 1; py <= (int)bottom + 1; py++) {
                        for (int px = (int)std::floor(left) - 1; px <= (int)right + 1; px++) {
                            const float cx = px + 0.5f, cy = py + 0.5f;
                            const float a = ((cx - x0) * (y2 - y0) - (x2 - x0) * (cy - y0)) / area;
                            const float b = ((x1 - x0) * (cy - y0) - (cx - x0) * (y1 - y0)) / area;
                            if (a > -0.03f && b > -0.03f && 1 - a - b > -0.03f) {
                                const int tw = (int)texture->w, th = (int)texture->h;
                                texture->on[(size_t)((py % th + th) % th) * tw + (px % tw + tw) % tw] |= place;
                            }
                        }
                    }
                }
            }
        }
    }

    bool model(std::span<uint8_t> form, const int (&colours)[8]) {
        std::vector<Chunk> chunks;
        for (size_t at = 12; at + 8 <= form.size();) {
            const size_t size = u32(form, at + 4), data = at + 8;
            if (size > form.size() - data) {
                break;
            }
            chunks.push_back({ u32(form, at), form.subspan(data, size) });
            at = data + size + (size & 1);
        }
        std::vector<std::string_view> names;
        for (const Chunk& c : chunks) {
            const size_t count = c.tag == STRG ? u16(c.data, 0) : 0;
            for (size_t i = 0, p = 2 + count; i < count && 2 + i < c.data.size() && p + c.data[2 + i] <= c.data.size(); i++) {
                names.emplace_back((const char*)c.data.data() + p, c.data[2 + i]);
                p += c.data[2 + i];
            }
        }
        std::vector<Texture> textures;
        bool guests[2]{}, bodies[8]{}, others = false;
        for (const Chunk& t : chunks) {
            const uint16_t id = u16(t.data, 0);
            if (t.tag != BMP1 || t.data.size() <= 17 || id >= names.size()) {
                continue;
            }
            const std::string_view name = names[id];
            // One in a board outfit, whose textures combined_outfit names "o" and its number.
            if (name.size() > 6 && name[0] == 'o' && name[1] >= '0' && name[1] <= '9' && owner_of(name.substr(3)).who != NOBODY) {
                return false;
            }
            const size_t w = u16(t.data, 5), h = u16(t.data, 7), bytes = std::min<size_t>(u32(t.data, 13), t.data.size() - 17);
            const Owner owner = owner_of(name);
            guests[0] = guests[0] || name.starts_with("c300");
            guests[1] = guests[1] || name.starts_with("c301");
            if (owner.who != NOBODY && !owner.face && name[0] == 'c' && !owner.thing) {
                bodies[owner.who] = true;
            }
            others = others || (name.size() > 5 && name[0] == 'c' && name[1] == '1' && name.ends_with("_DEF") && name[4] == 'n');
            const int bits = w * h == 0 ? 0 : (int)(bytes * 8 / (w * h));
            if (owner.who == NOBODY || t.data[3] != 0x28 || (bits != 4 && bits != 8)) {
                continue;
            }
            textures.push_back({ id, w, h, t.data.subspan(17, bytes), bits, u16(t.data, 9), owner, std::vector<uint8_t>(w * h) });
        }
        // Daisy or Waluigi in another's place in a minigame, with a face named as that one's, and Party Extras' characters
        // likewise (src/combined.cpp's slot_dirs): such a face is not that one's.
        for (Texture& t : textures) {
            const std::string_view name = names[t.id];
            if (t.owner.face && (guests[0] || guests[1])) {
                t.owner.who = guests[0] ? WALUIGI : DAISY;
            }
            else if (t.owner.face && name[0] == 'c' && others && !bodies[t.owner.who]) {
                return false;
            }
        }
        std::erase_if(textures, [&](const Texture& t) { return t.owner.who == YOSHI || colours[t.owner.who] < 0; });
        if (textures.empty()) {
            return false;
        }
        const int who = textures[0].owner.who;
        const bool one = std::all_of(textures.begin(), textures.end(), [&](const Texture& t) { return t.owner.who == who; });
        const bool thing = std::any_of(textures.begin(), textures.end(), [](const Texture& t) { return t.owner.thing; });
        std::vector<uint8_t> plain;
        for (const Chunk& c : chunks) {
            if (c.tag == COL1) {
                plain.resize(u16(c.data, 0));
            }
        }
        find_places(chunks, names, who == PEACH || who == DAISY, textures, plain);

        bool changed = false;
        for (const Chunk& p : chunks) {
            if (p.tag != PAL1 || p.data.size() <= 4) {
                continue;
            }
            const std::span<uint8_t> palette = p.data.subspan(4);
            std::vector<Pixels> pixels;
            std::vector<const Texture*> theirs;
            std::vector<std::vector<bool>> kept;
            for (const Texture& t : textures) {
                if (t.palette == u16(p.data, 0)) {
                    pixels.push_back({ t.pixels, t.bits });
                    theirs.push_back(&t);
                    kept.push_back(t.owner.face ? std::vector<bool>(t.w * t.h) : letters((int)t.w, (int)t.h, t.owner.who, [&](int i) {
                        const size_t entry = pixels.back().get(i);
                        return 4 * entry + 4 <= palette.size() ? Rgba32::read(&palette[4 * entry]) : Rgb{};
                    }));
                }
            }
            if (pixels.empty()) {
                continue;
            }
            changed = recolour_pixels<Rgba32>(pixels, palette, u16(p.data, 2), [&](const Rgb& c, size_t part, size_t i) {
                const Texture& t = *theirs[part];
                if (i >= t.on.size() || kept[part][i]) {
                    return c;
                }
                // A texel only the head shows is the head's; one nothing shows is no matter.
                const uint16_t place = t.owner.thing ? THING : t.owner.face ? FACE : t.on[i] == HEAD ? HEAD
                    : t.on[i] == HANDS ? HANDS : t.on[i] == 0 ? HEAD | BODY : BODY;
                return worn(c, t.owner.who, LOOKS[t.owner.who][colours[t.owner.who]], place);
            }) || changed;
        }
        // Its plain colours, where it is one character's alone.
        for (const Chunk& c : chunks) {
            for (size_t i = 0; one && c.tag == COL1 && i < plain.size() && 6 + 4 * i <= c.data.size(); i++) {
                if (plain[i] == 0) {
                    continue;
                }
                const Rgb was = Rgba32::read(&c.data[2 + 4 * i]);
                const Rgb now = worn(was, who, LOOKS[who][colours[who]], thing ? THING : plain[i] == HEAD ? HEAD_PLAIN : BODY_PLAIN);
                if (!(now == was)) {
                    Rgba32::write(&c.data[2 + 4 * i], now);
                    changed = true;
                }
            }
        }
        return changed;
    }

    // A part of a picture that is a character's: `left` to `bottom` in the frame at `at` (a place in the file), and where
    // their face is in it, as character_files.h has it.
    struct Part { int who; size_t at; int w, h, left, top, right, bottom, nose, chin, face_left, face_right; character_files::Kind kind; };

    std::vector<Part> parts_of(std::span<const uint8_t> f, const int (&colours)[8]) {
        std::vector<Part> parts;
        const int frames = u16(f, 0x10), bits = f[0x19];
        const size_t palette = u32(f, 0xC);
        const auto of_size = std::ranges::equal_range(character_files::PICTURES, (uint32_t)f.size(), {}, &character_files::Picture::size);
        if (!of_size.empty()) {
            const uint32_t h = hash(f);
            for (const character_files::Picture& p : of_size) {
                if (p.hash != h || colours[p.who] < 0) {
                    continue;
                }
                // One of several frames has the same character in each.
                for (int i = 0; i < std::max(frames, 1); i++) {
                    const size_t entry = 0x20 + 12 * (size_t)i;
                    const bool one = frames < 2;
                    const int w = u16(f, one ? 0x14 : entry + 4), rows = u16(f, one ? 0x16 : entry + 6);
                    parts.push_back({ p.who, u32(f, one ? 8 : entry), w, rows, p.left, p.top, p.right ? p.right : w,
                        p.right ? p.bottom : rows, p.nose, p.chin, p.face_left, p.face_right, p.kind });
                }
            }
        }
        if (!parts.empty() || frames < 2 || f.size() < 0x20 + 12 * (size_t)frames || (bits != 4 && bits != 8)) {
            return parts;
        }
        for (const character_files::Strip& s : character_files::STRIPS) {
            const size_t entry = 0x20 + 12 * (size_t)s.frame, bytes = (size_t)s.width * s.height * bits / 8;
            if (frames != s.frames || colours[s.who] < 0 || u16(f, entry + 4) != s.width || u16(f, entry + 6) != s.height) {
                continue;
            }
            const size_t at = u32(f, entry);
            if (at + bytes > palette || palette >= f.size() || hash(f.subspan(at, bytes)) != s.hash) {
                continue;
            }
            parts.push_back({ s.who, at, s.width, s.height, 0, 0, s.width, s.height, s.nose, s.chin, s.face_left, s.face_right, s.kind });
        }
        return parts;
    }

    bool picture(std::span<uint8_t> f, const std::vector<Part>& parts, const int (&colours)[8]) {
        const int bits = f[0x19], count = f[0x1A] == 0 ? 256 : f[0x1A];
        const size_t palette = u32(f, 0xC);
        if (bits != 4 && bits != 8 && bits != 16) {
            return false;
        }
        // All the parts' pixels, from the first's to the palette (or the file's end), and each one's place.
        size_t start = f.size(), end = 0;
        for (const Part& p : parts) {
            start = std::min(start, p.at);
            end = std::max(end, p.at + (size_t)p.w * p.h * bits / 8);
        }
        if (start >= end || end > f.size()) {
            return false;
        }
        if (bits != 16 && palette > start) { // the other frames share the palette, so all of them are seen to
            for (int i = 0, frames = u16(f, 0x10); frames > 1 && i < frames && 0x20 + 12 * (size_t)i + 4 <= f.size(); i++) {
                const size_t at = u32(f, 0x20 + 12 * i);
                start = at >= 0x20 ? std::min(start, at) : start;
            }
            end = std::max(end, std::min(palette, f.size()));
        }
        const size_t pixels = (end - start) * 8 / bits;
        struct Mine { int8_t who = -1; uint16_t place = 0; };
        std::vector<Mine> mine(pixels);
        const std::span<uint8_t> ink = f.subspan(start, end - start);
        const auto colour = [&](size_t i) {
            if (bits == 16) {
                return Rgba16::read(&ink[2 * i]);
            }
            const size_t entry = palette + 2 * (size_t)Pixels{ ink, bits }.get(i);
            return entry + 2 <= f.size() ? Rgba16::read(&f[entry]) : Rgb{};
        };
        for (const Part& p : parts) {
            const size_t from = (p.at - start) * 8 / bits;
            const auto here = [&](int i) { return colour(from + i); };
            const std::vector<bool> letter = p.kind == character_files::PORTRAIT || p.kind == character_files::ON_DISC
                ? letters(p.w, p.h, p.who, here) : std::vector<bool>(p.w * p.h);
            Rgb disc{ { -1, -1, -1 } };
            if (p.kind == character_files::ON_DISC) { // its colour is the commonest but the clear corners'
                std::vector<std::pair<Rgb, int>> seen;
                for (int i = 0; i < p.w * p.h; i++) {
                    const Rgb c = here(i);
                    if (std::max({ c.c[0], c.c[1], c.c[2] }) < 40) {
                        continue;
                    }
                    const auto same = std::find_if(seen.begin(), seen.end(), [&](const auto& s) { return s.first == c; });
                    same == seen.end() ? (void)seen.push_back({ c, 1 }) : (void)same->second++;
                }
                int most = 0;
                for (const auto& [c, count] : seen) {
                    if (count > most) {
                        most = count, disc = c;
                    }
                }
            }
            for (int y = p.top; y < std::min(p.bottom, p.h); y++) {
                for (int x = p.left; x < std::min(p.right, p.w); x++) {
                    const int i = y * p.w + x;
                    if (letter[i] || here(i) == disc) {
                        continue;
                    }
                    mine[from + i] = { (int8_t)p.who, (uint16_t)(p.kind == character_files::THING ? THING : p.kind == character_files::FACE_ONLY ? FACE
                        : y < p.nose ? HEAD_PICTURE : y >= p.chin || x < p.face_left || x >= p.face_right ? BODY_PICTURE : FACE_PICTURE) };
                }
            }
        }
        const auto turn = [&](const Rgb& c, size_t i) {
            const Mine m = i < mine.size() ? mine[i] : Mine{};
            return m.who < 0 ? c : worn(c, m.who, LOOKS[m.who][colours[m.who]], m.place);
        };
        if (bits == 16) {
            for (size_t i = 0; i < pixels; i++) {
                Rgba16::write(&ink[2 * i], turn(Rgba16::read(&ink[2 * i]), i));
            }
            return true;
        }
        Pixels all[] = { { ink, bits } };
        return palette < f.size() && recolour_pixels<Rgba16>(all, f.subspan(palette), count,
            [&](const Rgb& c, size_t, size_t i) { return turn(c, i); });
    }
}

bool combined_character_recolour(std::span<uint8_t> file, const int (&colours)[8]) {
    if (file.size() < 0x20) {
        return false;
    }
    int worn[8];
    bool any = false;
    for (int c = 0; c < 8; c++) {
        worn[c] = c != YOSHI && colours[c] >= 0 && colours[c] < COMBINED_CHARACTER_COLOURS ? colours[c] : -1;
        any = any || worn[c] >= 0;
    }
    if (memcmp(file.data(), "FORM", 4) == 0) {
        const bool his = combined_yoshi_recolour(file, colours[YOSHI]);
        return (any && model(file, worn)) || his;
    }
    if (u32(file, 0) != 0x20) {
        return false;
    }
    // What is whose first: a picture of several is known by what it was.
    const std::vector<Part> parts = any ? parts_of(file, worn) : std::vector<Part>{};
    const bool his = combined_yoshi_recolour(file, colours[YOSHI]);
    return (!parts.empty() && picture(file, parts, worn)) || his;
}

// combined_character_file(file, size): a file a game has just unpacked, in its RDRAM.
extern "C" void combined_character_file(uint8_t* rdram, recomp_context* ctx) {
    int colours[8];
    bool any = false;
    for (int c = 0; c < 8; c++) {
        colours[c] = combined_bank::colour(c);
        any = any || colours[c] >= 0;
    }
    const uint32_t at = (uint32_t)ctx->r4 & 0x1FFFFFFF, size = (uint32_t)ctx->r5;
    constexpr uint32_t RDRAM = 0x800000;
    if (!any || at >= RDRAM || size < 0x20 || size > RDRAM - at) {
        return;
    }
    const auto byte = [&](uint32_t i) -> uint8_t& { return rdram[(at + i) ^ 3]; };
    const uint32_t kind = (uint32_t)byte(0) << 24 | byte(1) << 16 | byte(2) << 8 | byte(3);
    if (kind != 0x464F524D && kind != 0x20) { // "FORM", a picture
        return;
    }
    std::vector<uint8_t> file(size);
    for (uint32_t i = 0; i < size; i++) {
        file[i] = byte(i);
    }
    const std::vector<uint8_t> was = file;
    if (!combined_character_recolour(file, colours)) {
        return;
    }
    for (uint32_t i = 0; i < size; i++) {
        if (file[i] != was[i]) {
            byte(i) = file[i];
        }
    }
}
