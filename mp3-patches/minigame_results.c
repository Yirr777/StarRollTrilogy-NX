// MP3's results after a 4-player, 1-vs-3 or 2-vs-2 minigame (its overlay 0x71, mgresultboard), with the coins a minigame
// took. MP3's own minigames of these kinds only give coins, so its screen counts up the rows that won and passes the
// others by. MP1's take some too: in Tug o' War the losers pay the winners, in Running of the Bulb everybody can lose
// 5. Here a row that lost shows a red -05 where a winner's blue +10 is, counts its coins down as theirs count up, and is
// ranked by what is left.

#include "patches.h"
#include "game/gamework_data.h"
#include "overlays/ovl_80_shared_board/105D50.h"

typedef struct PlayerResult {
    s8 idx;
    s8 unk_01;
    s8 unk_02;
    s8 unk_03;
    s16 score;
    s16 coin;
    s16 gameCoin;
    s16 bonusCoin;
} PlayerResult; // the decomp's (4E6DC0.c), a row of the screen each

typedef struct ScreenDigits {
    s32 model;
} ScreenDigits;

extern PlayerResult D_8010B018_mgresultboard[4];
extern PlayerResult D_8010B048_mgresultboard[4];
extern ScreenDigits D_8010AEA0_mgresultboard;
extern u32 D_8010AAF0_mgresultboard;
extern f32 D_8010AAF4_mgresultboard;
extern s32 D_8010AAF8_mgresultboard;
extern s32 D_8010AD90_mgresultboard;
extern s8 D_8010AD94_mgresultboard;
extern u8 D_8010AEC4_mgresultboard[];  // s16: the picture a row's first coin digit flips to next, 60 bytes a row
extern s16 D_8010AE76_mgresultboard;   // the sheet of the change's digits
extern s32 D_8010ADD0_mgresultboard[]; // a digit model's texture animation
extern u8* D_800D1714_main;            // the texture animations, 0xC each, the sheet first
extern u8* D_800D408C_main;            // the sheets, as func_800329B4_main loads them

s32 func_80106A80_mgresultboard(s8);
s32 func_80106C80_mgresultboard(s8);
s32 func_80106D50_mgresultboard(s32, s32);
s32 func_80106D88_mgresultboard(s32, s16);
s32 func_80106DB8_mgresultboard(s8, s16);
void func_80107234_mgresultboard(void);
void func_80107650_mgresultboard(s8);
void func_80107800_mgresultboard(s32);
void func_801079B0_mgresultboard(s32);
void func_80107A58_mgresultboard(void);
void MBBackClose(void);
void MBBackKill(void);
s16 func_800329B4_main(void*);
void func_80033910_main(void*);
void func_80033970_main(void*);

// The models' data, by a model's number, and its mesh.
#define MODEL_SIZE 0xC0
#define MODEL_MESH 0x64
#define ANIM_SIZE 0xC

// The change's digits, blue on MP3's screen: its boards show the coins a player gains in blue and those they lose in red.
// So a loss has a sheet of its own, the change's loaded once more, in red. A sheet has twelve pictures of 32x64, 4 bits a
// pixel: 0 to 9, a + and, as the total's sheet has it before a total, an x, which no change shows. The x becomes the -
// MP3 hasn't.
#define CHANGE_FILE 0x180006
#define SHEET_SIZE 0x18
#define SHEET_PICTURES 0xC
#define SHEET_PALETTE 0x14
#define COLORS 16
#define PICTURE_SIZE 0x14
#define PICTURE_PIXELS 0x10
#define PLUS 0xA
#define MINUS 0xB
#define ROW_BYTES 16
#define ROW_SIZE 60
#define DIGIT_SIZE 12

static s32 loss_sheet; // -1: nobody lost

// The palette's blues, the only colors with more green than red, as reds as light as they are.
static void make_red(u16* palette) {
    s32 i;

    for (i = 0; i < COLORS; i++) {
        s32 r = palette[i] >> 11;
        s32 g = (palette[i] >> 6) & 0x1F;
        s32 b = (palette[i] >> 1) & 0x1F;

        if (g > r) {
            palette[i] = ((g + b) / 2) << 11 | r << 6 | (r * 2) << 1 | (palette[i] & 1);
        }
    }
}

// The + with its upright (x 10 to 22, y 19 to 44) painted over by the bar left of it (x 9), and the bar two rows thicker.
static void make_minus(u8* pictures) {
    u8* plus = *(u8**)(pictures + PLUS * PICTURE_SIZE + PICTURE_PIXELS);
    u8* minus = *(u8**)(pictures + MINUS * PICTURE_SIZE + PICTURE_PIXELS);
    s32 x, y;

    for (y = 0; y < 64; y++) {
        u8* from = plus + (y < 20 || y > 43 ? y : y < 31 ? y + 1 : y > 32 ? y - 1 : y) * ROW_BYTES;
        u8* to = minus + y * ROW_BYTES;
        u8 bar = from[4] & 0xF;

        for (x = 0; x < ROW_BYTES; x++) {
            to[x] = from[x];
        }
        if (y >= 19 && y <= 44) {
            for (x = 5; x < 11; x++) {
                to[x] = bar << 4 | bar;
            }
            to[11] = bar << 4 | (from[11] & 0xF);
        }
    }
}

static void load_loss_sheet(void) {
    void* file = DataRead(CHANGE_FILE);
    u8* sheet;

    loss_sheet = func_800329B4_main(file);
    HuMemMemoryFreePerm(file);
    if (loss_sheet >= 0) {
        sheet = D_800D408C_main + loss_sheet * SHEET_SIZE;
        make_red(*(u16**)(sheet + SHEET_PALETTE));
        make_minus(*(u8**)(sheet + SHEET_PICTURES));
    }
}

// What the minigame gave a player, or took: never more than they had.
static s32 coin_change(s32 player) {
    s32 change = GwPlayer[player].gameCoin + GwPlayer[player].bonusCoin;

    return change < -GwPlayer[player].coin ? -GwPlayer[player].coin : change;
}

// Flips a row to its change: 1 once it could, 0 while its digits still flip.
static s32 draw_change(s32 row, s32 change) {
    if (change >= 0) {
        return func_80106D88_mgresultboard(row, change);
    }
    if (func_80106D88_mgresultboard(row, -change) != 1) {
        return 0;
    }
    if (change > -100 && loss_sheet >= 0) { // from 100 up the digits take the sign's place, as a win's do
        *(s16*)(D_8010AEC4_mgresultboard + row * ROW_SIZE) = MINUS;
    }
    return 1;
}

// Whether a digit, by the texture animation it shows its picture with, is a coin digit of a row that lost.
static s32 is_loss(s16 anim) {
    s32 row, digit;

    for (row = 0; row < MB_MAX_PLAYERS; row++) {
        if (coin_change(D_8010B048_mgresultboard[row].idx) >= 0) {
            continue;
        }
        for (digit = 0; digit < 3; digit++) {
            // the side of the digit that faces the player, as the flip has just turned it
            s16 side = *(s16*)(D_8010AEC4_mgresultboard + row * ROW_SIZE + digit * DIGIT_SIZE + 2);

            if (side >= 0 && (s16)D_8010ADD0_mgresultboard[side] == anim) {
                return 1;
            }
        }
    }
    return 0;
}

// Gives a digit's model the sheet it shows, the total's or the change's, or the model's own texture for -1. Here a loss
// takes the red one.
RECOMP_PATCH void func_80109F30_mgresultboard(s16 model, s16 anim, s16 sheet) {
    void* mesh;

    if (anim < 0) {
        return;
    }
    if (sheet == D_8010AE76_mgresultboard && loss_sheet >= 0 && is_loss(anim)) {
        sheet = loss_sheet;
    }
    mesh = *(void**)((u8*)HmfModelData + model * MODEL_SIZE + MODEL_MESH);
    if (sheet == -1) {
        func_80033910_main(mesh);
    } else {
        func_80033970_main(mesh);
        *(s16*)(D_800D1714_main + anim * ANIM_SIZE) = sheet;
    }
}

// The screen's steps, as MP3's own, but for a loss: it counts as a win does, where MP3's looks for more than 0.
RECOMP_PATCH void func_80105CE8_mgresultboard(omObjData *arg0) {
    s32 coinTotal;
    s32 currentCoin;
    s16 var_a1;
    s8 var_a0;
    u16 buttonPressed;
    u16 cpuCount;
    s32 var_s3;
    s32 var_s5;
    u32 state;
    s8 i;
    s8 playerIdx;

    var_s5 = 0;
    state = D_8010AAF0_mgresultboard;
    var_s3 = 0;

    switch (state) {
        case 0:
            HuAudSeqPlay(0x14);
            D_8010AD90_mgresultboard = 0;
            loss_sheet = -1;
            for (i = 0; i < MB_MAX_PLAYERS; i++) {
                if (coin_change(i) < 0) {
                    load_loss_sheet();
                    break;
                }
            }
            state++;
            break;
        case 1:
            if (D_8010AAF8_mgresultboard == 1) {
                WipeCreateIn(0xFF, 0x10);
                state++;
            }
            break;
        case 2:
            D_8010AD90_mgresultboard++;
            if (D_8010AD90_mgresultboard >= 0x14) {
                D_8010AD94_mgresultboard = 0;
                D_8010AD90_mgresultboard = 0;
                state++;
            }
            break;
        case 3:
            D_8010AD90_mgresultboard++;
            if (D_8010AD90_mgresultboard >= ((s32)(40.0f / D_8010AAF4_mgresultboard) + (s32)(15.0f / D_8010AAF4_mgresultboard))) {
                D_8010AD90_mgresultboard = 0;
                D_8010AD94_mgresultboard = 0;
                state++;
            }
            break;
        case 4:
            D_8010AD94_mgresultboard = 0;
            for (i = 0; i < MB_MAX_PLAYERS; i++) {
                coinTotal = coin_change(D_8010B048_mgresultboard[i].idx);
                if (coinTotal == 0) {
                    D_8010AD94_mgresultboard++;
                }
            }

            if (D_8010AD94_mgresultboard >= 4) {
                D_8010AD90_mgresultboard = 0;
                state = 0x10;
            } else {
                D_8010AD94_mgresultboard = 0;
                D_8010AD90_mgresultboard = 0;
                state++;
            }
            break;
        case 5:
            var_s3 = 0;
            for (i = 0; i < MB_MAX_PLAYERS; i++) {
                playerIdx = D_8010B048_mgresultboard[i].idx;
                coinTotal = coin_change(playerIdx);
                if (coinTotal != 0) {
                    var_s5++;
                    var_s3 = func_80106D88_mgresultboard(i, ((((rand8()) << 8) | (rand8())) % 1000));
                    func_80107800_mgresultboard(i);
                } else {
                    func_80107650_mgresultboard(i);
                }
            }

            if (var_s3 == 1) {
                if (++D_8010AD90_mgresultboard >= 2) {
                    D_8010AD90_mgresultboard = 0;
                    state++;
                }
            }
            break;
        case 6:
            var_s3 = 0;
            for (i = 0; i < MB_MAX_PLAYERS; i++) {
                coinTotal = coin_change(D_8010B048_mgresultboard[i].idx);
                if (coinTotal != 0) {
                    var_s3 = draw_change(i, coinTotal);
                    func_80107800_mgresultboard(i);
                    var_s5++;
                } else {
                    func_80107650_mgresultboard(i);
                }
            }

            for (i = 0; i < MB_MAX_PLAYERS; i++) {
                coinTotal = GwPlayer[D_8010B048_mgresultboard[i].idx].bonusCoin;
                if (coinTotal >= 10) {
                    func_80106D50_mgresultboard(i, 4);
                    var_s5++;
                }
            }
            if (var_s3 == 1) {
                D_8010AD90_mgresultboard = 0;
                state++;
            }

            break;
        case 7:
            D_8010AD90_mgresultboard++;
            if (!(D_8010AD90_mgresultboard < ((s32)(40.0f / D_8010AAF4_mgresultboard) + (s32)(15.0f / D_8010AAF4_mgresultboard)))) {
                D_8010AD90_mgresultboard = 0;
                state++;
            }
            break;
        case 8:
            var_s3 = 0;
            for (i = 0; i < MB_MAX_PLAYERS; i++) {
                coinTotal = coin_change(D_8010B048_mgresultboard[i].idx);
                if (coinTotal != 0) {
                    var_s5++;
                    var_s3 = func_80106DB8_mgresultboard(i, ((((rand8()) << 8) | (rand8())) % 1000));
                    func_80107800_mgresultboard(i);

                } else {
                    func_80107650_mgresultboard(i);
                }
            }

            if (var_s3 == 1) {
                D_8010AD90_mgresultboard++;
                if (D_8010AD90_mgresultboard >= 2) {
                    D_8010AD90_mgresultboard = 0;
                    state++;
                }
                break;
            }
            break;
        case 9:
            var_s3 = 0;
            for (i = 0; i < MB_MAX_PLAYERS; i++) {
                currentCoin = GwPlayer[D_8010B048_mgresultboard[i].idx].coin;
                coinTotal = coin_change(D_8010B048_mgresultboard[i].idx);
                if (coinTotal != 0) {
                    var_s3 = func_80106DB8_mgresultboard(i, currentCoin + coinTotal);
                    func_80107800_mgresultboard(i);
                    var_s5++;
                } else {
                    func_80107650_mgresultboard(i);
                }
            }

            if (var_s3 == 1) {
                D_8010AD90_mgresultboard = 0;
                state++;
            }
            break;
        case 10:
            D_8010AD90_mgresultboard++;
            if (!(D_8010AD90_mgresultboard < ((s32)(40.0f / D_8010AAF4_mgresultboard) + (s32)(15.0f / D_8010AAF4_mgresultboard)))) {
                D_8010AD90_mgresultboard = 0;
                state++;
            }
            break;
        case 11:
            for (i = 0; i < MB_MAX_PLAYERS; i++) {
                D_8010B018_mgresultboard[i] = D_8010B048_mgresultboard[i];
                playerIdx = D_8010B048_mgresultboard[i].idx;
                currentCoin = GwPlayer[playerIdx].coin;
                coinTotal = coin_change(playerIdx);

                if (currentCoin + coinTotal < 0x3E8) {
                    GwPlayer[playerIdx].coin = currentCoin + coinTotal;
                } else {
                    GwPlayer[playerIdx].coin = 0x3E7;
                }
                GwPlayer[playerIdx].gameCoin = 0;
                GwPlayer[playerIdx].bonusCoin = 0;
            }
            state++;
            func_80107234_mgresultboard();
            break;
        case 12:
            D_8010AD94_mgresultboard = 0;
            for (i = 0; i < MB_MAX_PLAYERS; i++) {
                var_a0 = 0;
                if (D_8010B048_mgresultboard[i].unk_01 != D_8010B018_mgresultboard[i].unk_01) {
                    D_8010AD94_mgresultboard++;
                    var_a0 = 1;
                }

                if (D_8010B048_mgresultboard[i].idx != D_8010B018_mgresultboard[i].idx) {
                    D_8010AD94_mgresultboard++;
                    var_a0++;
                }

                if (D_8010B018_mgresultboard[i].bonusCoin >= 10) {
                    D_8010AD94_mgresultboard++;
                    var_a0++;
                }

                if (var_a0 > 0) {
                    playerIdx = D_8010B048_mgresultboard[i].idx;
                    if (GwPlayer[playerIdx].stat & 1) {
                        continue;
                    } else {
                        omVibrate(playerIdx, 5, 0, 5);
                    }
                }
            }

            if (D_8010AD94_mgresultboard == 0) {
                D_8010AD90_mgresultboard = 0;
                state = 0xF;
            } else {
                D_8010AD94_mgresultboard = 0;
                state++;
            }
            break;
        case 13:
            var_s3 = 0;
            for (i = 0; i < MB_MAX_PLAYERS; i++) {
                var_a1 = D_8010B048_mgresultboard[i].unk_01 != D_8010B018_mgresultboard[i].unk_01;
                if (D_8010B048_mgresultboard[i].idx != D_8010B018_mgresultboard[i].idx) {
                    var_a1 = 1;
                }
                if (D_8010B018_mgresultboard[i].bonusCoin >= 10) {
                    var_a1 = 1;
                }
                if (var_a1 == 1) {
                    var_s3 = func_80106A80_mgresultboard(i);
                    func_80107800_mgresultboard(i);
                    var_s5 += 1;
                } else {
                    func_80107650_mgresultboard(i);
                }
            }

            if (var_s3 == 1) {
                D_8010AD94_mgresultboard += 1;
            }
            if (D_8010AD94_mgresultboard >= 2) {
                D_8010AD94_mgresultboard = 0;
                state++;
            }
            break;
        case 14:
            for (i = 0; i < MB_MAX_PLAYERS; i++) {
                var_a1 = D_8010B048_mgresultboard[i].unk_01 != D_8010B018_mgresultboard[i].unk_01;
                if (D_8010B048_mgresultboard[i].idx != D_8010B018_mgresultboard[i].idx) {
                    var_a1 = 1;
                }
                if (D_8010B018_mgresultboard[i].bonusCoin >= 10) {
                    var_a1 = 1;
                }
                if (var_a1 == 1) {
                    var_s3 = func_80106C80_mgresultboard(i);
                    func_80107800_mgresultboard(i);
                    var_s5++;
                }
            }

            if (var_s3 == 1) {
                D_8010AD90_mgresultboard = 0;
                state++;
            }
            break;
        case 15:
            D_8010AD90_mgresultboard++;
            if (D_8010AD90_mgresultboard >= 30) {
                for (i = 0; i < MB_MAX_PLAYERS; i++) {
                    func_80107800_mgresultboard(i);
                }
                D_8010AD90_mgresultboard = 0;
                state++;
            }
            break;
        case 16:
            D_8010AD90_mgresultboard++;
            if (D_8010AD90_mgresultboard >= 40) {
                D_8010AD90_mgresultboard = 0;
                state++;
            }
            break;
        case 17:
            for (i = 0; i < MB_MAX_PLAYERS; i++) {
                MBPlayerCoinAdd(i, 0);
            }
            WipeCreateOut(0, 0x14);
            HuAudSeqFadeOut(0x1E);
            state++;
            break;
        case 18:
            if (WipeStatGet() == 0) {
                func_80037258_main();
                MBBackKill();
                MBBackClose();
                omOvlReturnEx(1);
            }
            break;
    }

    if (var_s5 > 0) {
        func_801079B0_mgresultboard(var_s5);
    } else {
        func_80107A58_mgresultboard();
    }

    D_8010AAF0_mgresultboard = state;
    buttonPressed = 0;
    cpuCount = 0;
    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        if (!(GwPlayer[i].stat & 1)) {
            buttonPressed |= D_800CDA7C_main[GwPlayer[i].pad];
        } else {
            cpuCount++;
        }
    }

    D_8010AAF4_mgresultboard = ((buttonPressed & 0x8000) || (cpuCount >= 4)) ? 4.0f : 1.0f;
}
