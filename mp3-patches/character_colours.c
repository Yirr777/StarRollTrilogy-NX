// The characters' colours of the coin bank, put on them in every file MP3 unpacks (src/character_colours.cpp,
// docs/characters.md).
#include "patches.h"
#include "decode.h"

// What is a character's in the file at data, its size size, in the colour they have on (a native,
// src/character_colours.cpp).
s32 combined_character_file(void* data, s32 size);
__asm__(".globl combined_character_file\n combined_character_file = 0x8F000FF4\n");

// MP3's own patch of this function (its patches/character_mods.c: a file of Party Extras' characters is copied from the
// program, not decoded from the ROM), renamed for the combined build by tools/mp3_patches.sh.
void mp3_DecodeData(u32 src, void* dest, s32 len, EDecodeType type);

// Every file read's.
RECOMP_PATCH void DecodeData(u32 src, void* dest, s32 len, EDecodeType type) {
    mp3_DecodeData(src, dest, len, type);
    combined_character_file(dest, len);
}
