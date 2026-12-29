#ifndef SHOP_PREVIEW_H
#define SHOP_PREVIEW_H

// The model beside the coin bank's shop pages (shop_preview.c). What a row of a page's list shows: a character (MP3's
// number) in one of the bank's colours for them, or as they are now, and a costume (src/costumes.h's number) on
// everybody in turn. 0 for nothing, and no box.
#define SHOP_PREVIEW_ROWS 6
#define SHOP_PREVIEW_KIND 0x300
#define SHOP_PREVIEW_COLOUR(chr, colour) (0x100 | (chr) << 4 | (colour))
#define SHOP_PREVIEW_CHARACTER(chr) SHOP_PREVIEW_COLOUR(chr, 0xF)
#define SHOP_PREVIEW_COSTUME(costume) (0x200 | (costume))

// Its box, which comes up once the glove of the list `shop_preview_rows` names is on a row with something to show, and
// goes as the page closes, waited for.
void shop_preview_open(void);
void shop_preview_close(void);
void shop_preview_rows(s16 list, const s32* items, s32 count);
// While the list asks something else, what is shown stays, until it is named again.
void shop_preview_hold(s32 hold);
// The row a list's glove is on, -1 while it isn't up to be chosen from.
s32 shop_list_row(s16 list);

#endif
