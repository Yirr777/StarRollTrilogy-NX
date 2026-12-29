#pragma once
#include <array>
#include <cstdint>
#include <vector>

// The costumes a party can wear: MP2's five of its boards (0 western, pirate, horror, space,
// mystery), then the coin bank's outfits themed on a board (combined_outfit's, 5 on). Everything numbers them so.
constexpr int COMBINED_MP2_COSTUMES = 5, COMBINED_OUTFITS = 5, COMBINED_COSTUMES = COMBINED_MP2_COSTUMES + COMBINED_OUTFITS;
// The data numbers (dir << 16 | file) in MP2's file system, in MP3's image of the ROMs, of the models of MP3's eight
// characters in each: a low and a high one a costume; 0 for one not made.
using CombinedCostumeFiles = std::array<std::array<uint32_t, 2 * COMBINED_COSTUMES>, 8>;

// Colours (RGB) of a hue from `from` to `to` degrees (`from` below 0 for a span over red) made hue `hue`, their
// saturation and value times these. Greys (saturation under `grey`) stay.
struct HueTurn { int from, to, hue; float saturation, value; };
void combined_turn_hue(uint8_t* colour, const HueTurn& hue, float grey = 0.2f);

// `costume` (Luigi's for Waluigi, Peach's for Daisy: MP2's model for costume board `board`, 0 western, pirate, horror,
// space, mystery, decoded) worn by MP3's model `guest_model` (decoded) of guest 0 Waluigi, 1 Daisy: a decoded model.
// Empty if one of them is not as expected.
std::vector<uint8_t> combined_costume(const std::vector<uint8_t>& guest_model, const std::vector<uint8_t>& costume,
    int guest, int board);

// MP2's model `costume` (decoded) of one of its six on MP1's model `mp1_model` of the same character (decoded): MP1's
// skeleton, its joints' order, names and turns at rest, so its motions and what names a part play as on its own, with
// the costume's meshes, joints' places and textures. The two games' models have one tree. Empty if these haven't.
std::vector<uint8_t> combined_mp1_costume(const std::vector<uint8_t>& mp1_model, const std::vector<uint8_t>& costume);

// `model` (decoded) of MP3's character `character` (0 Mario, 1 Luigi, 2 Peach, 3 Yoshi, 4 Wario, 5 DK, 6 Waluigi, 7
// Daisy; MP2's of its six are the same) in outfit `outfit`, themed on a board: 0 Peach's Birthday Cake, 1 Wario's Battle
// Canyon, 2 Bowser Land, 3 Chilly Waters, 4 Creepy Cavern. The same shapes in other colours. Empty if it is not as
// expected.
std::vector<uint8_t> combined_outfit(const std::vector<uint8_t>& model, int character, int outfit);
// The colours (RGB) of what that character wears in it, 0xFFFFFFFF for a piece that keeps its own: a man's hat, shirt and
// overalls; Peach's dress, its trim and her sleeves; Yoshi's skin and shoes; DK's fur and tie; Daisy's dress.
constexpr uint32_t COMBINED_OUTFIT_OWN = 0xFFFFFFFF;
std::array<uint32_t, 3> combined_outfit_colours(int character, int outfit);
// A picture (decoded) one of the games puts on that character's face, in the outfit's colours; empty if the outfit
// changes nothing on it (only Yoshi's skin and DK's fur are on their faces).
std::vector<uint8_t> combined_outfit_face(const std::vector<uint8_t>& picture, int character, int outfit);
