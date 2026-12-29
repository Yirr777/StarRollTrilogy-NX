// The combined program's: the box that Tumble's caption grows into for a page of MP3's party setup (its msetup overlay,
// 0x78), and what is drawn in it: pictures of src/logos.cpp's as sprites, and texts with no window behind them. The list
// of minigames (minigame_toggles.c) and Party Options (party_options.c) are such pages.

#include "patches.h"
#include "game/data.h"
#include "game/sprite.h"
#include "variables.h"
#include "combined_setup_box.h"

__asm__(".globl combined_minigames_picture\n combined_minigames_picture = 0x8F000FDC\n");
__asm__(".globl recomp_hud_sprite_nudge\n recomp_hud_sprite_nudge = 0x8F000FE0\n");

#define CAPTION_X 25
#define CAPTION_Y 182
#define CAPTION_W 214
#define CAPTION_H 45
#define BOX_CORNER 16
#define BOX_ALPHA 0xE0
#define FIRST_WINDOW 2 // the two before it are the game's list's ends
#define PICTURES_BEHIND 0x150 // for pictures_behind

// A picture as a sprite, -1 without it.
s16 picture_make(s32 kind, s32 look, s32 detail) {
    s32 size = combined_minigames_picture(kind, NULL, look, detail);
    s16 anim;
    void* data;

    if (size == 0 || ((data = HuMemMemoryAllocTemp(size)) == NULL && (data = HuMemMemoryAllocPerm(size)) == NULL)) {
        return -1;
    }
    combined_minigames_picture(kind, data, look, detail);
    anim = func_80055810_main(data);
    HuMemMemoryFreeTemp(data);
    return anim;
}

void sprite_set(s16 group, s16 member, s16 anim, s32 priority, s32 x, s32 y, f32 wide, f32 high) {
    if (anim == -1) {
        return;
    }
    func_80055024_main(group, member, anim, 0);
    HuSprPriSet(group, member, priority);
    func_80054904_main(group, member, x, y);
    HuSprScaleSet(group, member, wide, high);
}

void sprite_show(s16 group, s16 member, s32 shown) {
    if (shown) {
        HuSprAttrReset(group, member, SPRITE_HIDDEN);
    } else {
        HuSprAttrSet(group, member, SPRITE_HIDDEN);
    }
}

// A text drawn smaller than its size. Message Box Text at Hide During Animation (MP3's patches/window_text.c) hides a
// window's text while the window is under its full height, as one that opens or closes is, and a text that stays small
// would never show. So a small text's window is noted here, its scale is set past the function the option watches, and
// its text is shown as the game shows it without the option.
extern s32 D_800A1EA0_main; // sprman.c's: set when a sprite is shown or hidden
static u16 small_windows; // a bit each

static s32 text_is_small(s16 group) {
    s32 i;

    for (i = 0; small_windows >> i != 0; i++) {
        if ((small_windows >> i & 1) && D_800CC69C_main[i].unk_6C == group) {
            return TRUE;
        }
    }
    return FALSE;
}

void mp3_HuSprAttrReset(s16 group, s16 member, s32 attr); // MP3's patch, which this one stands before

RECOMP_PATCH void HuSprAttrReset(s16 group, s16 member, s32 attr) {
    if (small_windows != 0 && member == WINDOW_TEXT && text_is_small(group)) {
        HuSprite* sprite = HuSprGrpData[group]->members[member];

        if (sprite->unk_5C & attr & 0xC000) {
            D_800A1EA0_main = 1;
        }
        sprite->unk_5C &= ~attr;
        sprite->unk_24 = sprite->unk_5C;
        return;
    }
    mp3_HuSprAttrReset(group, member, attr);
}

void text_scale(s16 window, f32 scale) {
    TextWindow* win = &D_800CC69C_main[window];
    s32 i;

    if (scale < 1.0f) {
        small_windows |= 1 << window;
    }
    *(f32*)((u8*)win + 0xEC) = scale;
    *(f32*)((u8*)win + 0xF0) = scale;
    for (i = 0; i < WINDOW_SPRITES; i++) {
        HuSprScaleSet(win->unk_6C, i, scale, scale);
    }
}

void text_close(s16 window) {
    if (window != -1) {
        small_windows &= ~(1 << window);
        func_8005F364_main(window);
    }
}

// Text alone, no window behind it, its middle at (x, y).
// In the caption's own colours: a plain window has no outline and other colours, so its palette and the outline's place
// in it (byte 0x33) are the caption's here.
// -1 where the game has no window left: it has 14, some of them the setup's own, and its own maker writes past them.
s16 text_make(s32 x, s32 y, s32 w, s32 h, f32 scale, s32 priority) {
    s16 window = -1;
    s32 i;

    for (i = FIRST_WINDOW; i < WINDOWS_MAX && window == -1; i++) {
        if (D_800CC69C_main[i].unk5E == -1) { // free
            window = func_80061188_main(-1, x - w / 2, y - h / 2, w, h, 0);
        }
    }
    if (window != -1) {
        func_8005BEE0_main(window, 0);
        text_scale(window, scale);
        func_8005BE30_main(window, priority);
        bcopy(&D_800CC69C_main[D_8011A890_msetup], &D_800CC69C_main[window], 0x20);
        ((u8*)&D_800CC69C_main[window])[0x33] = 7;
        func_8005C060_main(window, 7, 0x40, 0x40, 0x40); // and takes the others along
    }
    return window;
}

// A text shown. One of MP3's messages without its colours: a few of its minigames' names bring their own.
void text_set(s16 window, s32 message) {
    if (window != -1) {
        u8* from;
        u8* to;

        func_8005B43C_main(window, message, -1, -1);
        if ((u32)message < 0x80000000) {
            from = to = *(u8**)((u8*)&D_800CC69C_main[window] + 0xCC); // the window's own copy
            for (; *from != 0; from++) {
                if (*from > 8 && *from != 0x0F && *from != 0x16 && *from != 0x19) {
                    *to++ = *from;
                }
            }
            *to = 0;
        }
        func_8005BDFC_main(window, 0);
        func_8005FFA8_main(window);
    }
}

// The box's pieces as pictures, from the caption's own (MP3's file 0x87), and as the group's first sprites.
void box_pictures(s16* anims) {
    void* caption = DataRead(0x87);
    s32 i;

    for (i = 0; i < BOX_PIECES; i++) {
        anims[i] = caption != NULL ? picture_make(PICTURE_BOX + i, (s32)(u32)caption, 1) : -1;
    }
    if (caption != NULL) {
        HuMemMemoryFreePerm(caption);
    }
}

void box_sprites(s16 group, const s16* anims) {
    s32 i;

    for (i = 0; i < BOX_PIECES; i++) {
        sprite_set(group, i, anims[i], BOX_PRIORITY, 0, 0, 1.0f, 1.0f);
        if (anims[i] != -1) {
            func_80055458_main(group, i, BOX_ALPHA);
        }
    }
}

static void piece_place(s16 group, const s16* anims, s32 piece, s32 x, s32 y, s32 w, s32 h) {
    s32 col = piece % 3;
    s32 row = piece / 3;

    if (anims[piece] == -1) {
        return;
    }
    // Each scaled from 16 pixels, or from the 4 of a side's length, about its middle.
    func_80054904_main(group, piece,
                       col == 0 ? x + BOX_CORNER / 2 : col == 1 ? x + w / 2 : x + w - BOX_CORNER / 2,
                       row == 0 ? y + BOX_CORNER / 2 : row == 1 ? y + h / 2 : y + h - BOX_CORNER / 2);
    HuSprScaleSet(group, piece, col == 1 ? (w - BOX_CORNER * 2) / 4.0f : 1.0f,
                  row == 1 ? (h - BOX_CORNER * 2) / 4.0f : 1.0f);
}

// How far the box has grown at each frame, of BOX_GROWN: slow at both ends.
#define BOX_GROWN 160
static const u8 box_grown[BOX_FRAMES + 1] = { 0, 3, 12, 28, 50, 80, 110, 132, 148, 157, 160 };

// The box, step 0 the caption's own place and size, BOX_FRAMES the page's. Even sizes, for the pieces' middles.
static void box_place(s16 group, const s16* anims, s32 step) {
    s32 grown = box_grown[step];
    s32 x = CAPTION_X + (BOX_X - CAPTION_X) * grown / BOX_GROWN;
    s32 y = CAPTION_Y + (BOX_Y - CAPTION_Y) * grown / BOX_GROWN;
    s32 w = (CAPTION_W + (BOX_W - CAPTION_W) * grown / BOX_GROWN + 1) & ~1;
    s32 h = (CAPTION_H + (BOX_H - CAPTION_H) * grown / BOX_GROWN + 1) & ~1;
    s32 i;

    for (i = 0; i < BOX_PIECES; i++) {
        piece_place(group, anims, i, x, y, w, h);
    }
}

// The box from one size to the other, a step a frame. The renderer smooths between two frames by pairing what is drawn in
// one with the like of it in the other, piece by piece: one with no pair is a step ahead of the rest, and the box comes
// apart. So each step is a jump to every piece.
void box_move(s16 group, const s16* anims, s32 from, s32 to) {
    s32 step = from;
    s32 i;

    while (TRUE) {
        box_place(group, anims, step);
        for (i = 0; i < BOX_PIECES; i++) {
            recomp_hud_sprite_nudge(((void**)(((u8**)0x800CDD70)[group] + 0x10))[i], 0, TRUE);
        }
        HuPrcVSleep();
        if (step == to) {
            break;
        }
        step += from < to ? 1 : -1;
    }
    recomp_hud_sprite_nudge(NULL, 0, FALSE);
}

void caption_show(s32 shown) {
    TextWindow* caption = &D_800CC69C_main[D_8011A890_msetup];

    if (caption->unk_6C != -1 && caption->unk274 != -1) {
        sprite_show(caption->unk_6C, caption->unk274, shown);
    }
}

// MP3's single pictures (InitEspriteSlot's, one sprite each) put behind the list's box, or back.
void pictures_behind(s32 behind) {
    u8* slot = *(u8**)0x800CD1DC;
    s32 count = *(u16*)0x800C951C;
    s32 i;

    for (i = 0; slot != NULL && i < count; i++, slot += 0x24) {
        if (*(u16*)slot & 1) { // in use
            s16 group = *(s16*)(slot + 4);
            u8* sprite = *(u8**)(((u8**)0x800CDD70)[group] + 0x10);
            s32 priority = *(u16*)(sprite + 0x14);

            if (behind && priority < LIST_TEXT_PRIORITY) {
                HuSprPriSet(group, 0, priority + PICTURES_BEHIND);
            } else if (!behind && priority >= PICTURES_BEHIND && priority < PICTURES_BEHIND + LIST_TEXT_PRIORITY) {
                HuSprPriSet(group, 0, priority - PICTURES_BEHIND);
            }
        }
    }
}
