// The characters' colours of the coin bank, put on them in every file MP1 unpacks (src/character_colours.cpp,
// docs/characters.md).
#include "patches.h"

typedef struct {
    u16 chunk_len;
    s16 pad;
    u32 src;
    u8* dest;
    u32 len;
} Decode;

void func_80017150(Decode*); // not packed
void func_800171EC(Decode*); // LZ

// What is a character's in the file at data, its size size, in the colour they have on (a native,
// src/character_colours.cpp).
s32 combined_character_file(void* data, s32 size);
__asm__(".globl combined_character_file\n combined_character_file = 0x8F000F1C\n");

// MP1's DecodeFile, every file read's.
RECOMP_PATCH void DecodeFile(void* src, void* dest, s32 len, s32 type) {
    Decode decode;

    decode.src = (u32)src;
    decode.dest = dest;
    decode.len = len;
    decode.chunk_len = 1024;
    switch (type) {
        case 0:
            func_80017150(&decode);
            break;
        case 1:
            func_800171EC(&decode);
            break;
    }
    combined_character_file(dest, len);
}
