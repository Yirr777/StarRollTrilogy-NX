#!/usr/bin/env python3
"""Turn RT64's texture dump (DUMP_TEXTURES=1 on the Switch: <hash>.v<n>.tmem + <hash>.v<n>.tile.json) into pictures.

Each texture becomes <hash>.png, decoded from its TMEM as RT64's TextureDecoder.hlsli samples it, so the button glyphs
(or any texture) can be found by eye and replaced by an RT64 pack (rt64.json + pictures, keyed by the same hash).

    python switch/tools/rt64_dump_to_png.py DUMP_DIR OUT_DIR [--sheet sheet.png]

--sheet also lays every picture out on one contact sheet, labelled by the first characters of its hash.
Needs Pillow.
"""
import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw

TMEM_BYTES = 0x1000
PALETTE = 0x800
FMT_RGBA, FMT_YUV, FMT_CI, FMT_IA, FMT_I = 0, 1, 2, 3, 4
SIZ_4, SIZ_8, SIZ_16, SIZ_32 = 0, 1, 2, 3


def load(tmem, rel, mask, orad, odd, start, stride):
    row_start = (rel // stride) * stride if stride else 0
    if odd:
        word = (rel - row_start) // 4
        addr = start + row_start + ((word ^ 1) * 4) + (rel & 3)
    else:
        addr = start + rel
    return tmem[((addr & mask) | orad) & 0xFFF]


def rgba16(v):
    r = ((v >> 11) & 31) * 255 // 31
    g = ((v >> 6) & 31) * 255 // 31
    b = ((v >> 1) & 31) * 255 // 31
    return (r, g, b, 255 if v & 1 else 0)


def ia16(v):
    i, a = v >> 8, v & 255
    return (i, i, i, a)


def sample(tmem, x, y, fmt, siz, start, stride, tlut, palette):
    odd = y & 1
    rgba32 = fmt == FMT_RGBA and siz == SIZ_32
    shift = 2 if rgba32 else siz
    mask = 0x7FF if (rgba32 or tlut) else 0xFFF
    pa = y * stride + ((x << shift) >> 1)
    p0 = load(tmem, pa, mask, 0, odd, start, stride)
    p1 = load(tmem, pa + 1, mask, 0, odd, start, stride)
    p4 = (p0 >> (0 if x & 1 else 4)) & 0xF
    if tlut:
        if siz == SIZ_4:
            addr = PALETTE + (palette << 7) + (p4 << 3)
        else:
            addr = PALETTE + (p0 << 3)
        v = tmem[(addr + 1) & 0xFFF] | (tmem[addr & 0xFFF] << 8)
        return rgba16(v) if tlut == "RGBA16" else ia16(v)
    if siz == SIZ_4:
        if fmt == FMT_IA:
            i = (p4 >> 1) * 255 // 7
            return (i, i, i, 255 if p4 & 1 else 0)
        i = p4 * 17
        return (i, i, i, i)
    if siz == SIZ_8:
        if fmt == FMT_IA:
            i, a = (p0 >> 4) * 17, (p0 & 15) * 17
            return (i, i, i, a)
        return (p0, p0, p0, p0)
    if siz == SIZ_16:
        v = p1 | (p0 << 8)
        if fmt == FMT_RGBA:
            return rgba16(v)
        if fmt == FMT_IA:
            return ia16(v)
        return (p0, p0, p0, p1)
    # 32-bit
    pa2 = pa if rgba32 else pa + 2
    orad = TMEM_BYTES >> 1 if rgba32 else 0
    p2 = load(tmem, pa2, mask, orad, odd, start, stride)
    p3 = load(tmem, pa2 + 1, mask, orad, odd, start, stride)
    if fmt == FMT_RGBA:
        return (p0, p1, p2, p3)
    return (p0, p1, p0, p1)


def decode(tmem, info):
    tile = info["tile"]
    w, h = int(info["width"]), int(info["height"])
    tlut = info.get("tlut", "None")
    tlut = None if tlut in ("None", 0) else ("RGBA16" if tlut in ("RGBA16", 1) else "IA16")
    fmt, siz = tile["fmt"], tile["siz"]
    start, stride = tile["tmem"] * 8, tile["line"] * 8
    img = Image.new("RGBA", (w, h))
    px = img.load()
    for y in range(h):
        for x in range(w):
            px[x, y] = sample(tmem, x, y, fmt, siz, start, stride, tlut, tile.get("palette", 0))
    return img


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    sheet = None
    if "--sheet" in sys.argv:
        sheet = sys.argv[sys.argv.index("--sheet") + 1]
        args = [a for a in args if a != sheet]
    src, out = Path(args[0]), Path(args[1])
    out.mkdir(parents=True, exist_ok=True)
    pics = []
    for info_path in sorted(src.glob("*.tile.json")):
        base = info_path.name[: -len(".tile.json")]
        tmem_path = src / (base + ".tmem")
        if not tmem_path.exists():
            continue
        info = json.loads(info_path.read_text())
        w, h = int(info["width"]), int(info["height"])
        if w <= 0 or h <= 0 or w > 1024 or h > 1024:
            continue
        img = decode(tmem_path.read_bytes(), info)
        hash_hex = base.split(".")[0]
        img.save(out / (hash_hex + ".png"))
        pics.append((hash_hex, img, info))
    print(f"{len(pics)} textures")
    if sheet and pics:
        cell = 72
        cols = 16
        rows = (len(pics) + cols - 1) // cols
        board = Image.new("RGBA", (cols * cell, rows * (cell + 12)), (40, 40, 60, 255))
        d = ImageDraw.Draw(board)
        for n, (hash_hex, img, info) in enumerate(pics):
            thumb = img.copy()
            thumb.thumbnail((cell - 4, cell - 4), Image.NEAREST)
            cx, cy = (n % cols) * cell, (n // cols) * (cell + 12)
            board.alpha_composite(thumb, (cx + 2, cy + 2))
            d.text((cx + 2, cy + cell), f"{n}:{hash_hex[:6]}", fill=(255, 255, 0, 255))
        board.save(sheet)
        index = Path(sheet).with_suffix(".txt")
        index.write_text("\n".join(f"{n}\t{h}\t{i['width']}x{i['height']}\tfmt{i['tile']['fmt']} siz{i['tile']['siz']}"
                                   for n, (h, _, i) in enumerate(pics)) + "\n")


if __name__ == "__main__":
    main()
