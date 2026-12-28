// The characters' colours of the coin bank, put on them in every file MP2 unpacks (src/character_colours.cpp,
// docs/characters.md).
#include "patches.h"

typedef struct {
    u16 chunk_len;
    s16 pad;
    u32 src;
    u8* dest;
    u32 len;
} Decode;

void func_80017BC0_187C0(Decode*); // not packed
void func_80017C5C_1885C(Decode*); // LZ
void func_80017ECC_18ACC(Decode*); // slide
void func_80018378_18F78(Decode*); // slide, no window
void func_800187F4_193F4(Decode*); // runs

// What is a character's in the file at data, its size size, in the colour they have on (a native,
// src/character_colours.cpp).
s32 combined_character_file(void* data, s32 size);
__asm__(".globl combined_character_file\n combined_character_file = 0x8F000F10\n");

// MP2's DecodeData, every file read's.
RECOMP_PATCH void DecodeData(u32 src, void* dest, s32 len, s32 type) {
    Decode decode;

    decode.src = src;
    decode.dest = dest;
    decode.len = len;
    decode.chunk_len = 1024;
    switch (type) {
        case 0:
            func_80017BC0_187C0(&decode);
            break;
        case 1:
            func_80017C5C_1885C(&decode);
            break;
        case 2:
            func_80017ECC_18ACC(&decode);
            break;
        case 3:
        case 4:
            func_80018378_18F78(&decode);
            break;
        case 5:
            func_800187F4_193F4(&decode);
            break;
    }
    combined_character_file(dest, len);
}
