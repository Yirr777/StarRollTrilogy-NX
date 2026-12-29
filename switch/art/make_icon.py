"""Draws switch/icon.jpg (the .nro's and the NSP's 256x256 icon) and switch/art/icon-star.png: the three Star Roll
dice in a row on gold over a trail of board spaces, white with a star in its game's colour (blue for
Mario Party, red for 2, green for 3). Original art only.
    python switch/art/make_icon.py
"""
import math, os
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
N, SS = 512, 4
S = N * SS

def star(cx, cy, r_out, r_in, rot=-90):
    pts = []
    for i in range(10):
        r = r_out if i % 2 == 0 else r_in
        a = math.radians(rot + i * 36)
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts

def rotated_square(cx, cy, half, radius, angle, fill):
    """A rounded square of side 2*half turned by angle degrees, drawn on its own layer."""
    layer = Image.new("RGBA", (S, S))
    ImageDraw.Draw(layer).rounded_rectangle([cx - half, cy - half, cx + half, cy + half], radius, fill=fill)
    return layer.rotate(angle, resample=Image.BICUBIC, center=(cx, cy))

def make(top=(48, 142, 255), bottom=(16, 52, 150)):
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    for y in range(S):
        t = y / (S - 1)
        d.line([(0, y), (S, y)], fill=tuple(round(a + (b - a) * t) for a, b in zip(top, bottom)) + (255,))

    # The trail of spaces, along a gentle wave across the lower part, each whole inside the square.
    colours = [(60, 160, 255), (235, 64, 64), (60, 160, 255), (52, 190, 80), (60, 160, 255), (255, 200, 40),
               (235, 64, 64)]
    spaces = len(colours)
    for i, c in enumerate(colours):
        t = i / (spaces - 1)
        x = (56 + t * 400) * SS
        y = (418 - 30 * math.sin(t * math.pi * 1.6 + 0.3)) * SS
        rx, ry = 27 * SS, 18 * SS
        d.ellipse([x - rx, y - ry + 6 * SS, x + rx, y + ry + 6 * SS], fill=(10, 30, 90, 150))
        d.ellipse([x - rx, y - ry, x + rx, y + ry], fill=(255, 255, 255, 255))
        d.ellipse([x - rx + 5 * SS, y - ry + 5 * SS, x + rx - 5 * SS, y + ry - 5 * SS], fill=c + (255,))

    # The die: shadow, side, face, star.
    cx, cy, half, angle = 256 * SS, 205 * SS, 118 * SS, 10
    shadow = rotated_square(cx + 14 * SS, cy + 22 * SS, half, 46 * SS, angle, (5, 20, 70, 140))
    img.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(10 * SS)))
    img.alpha_composite(rotated_square(cx + 6 * SS, cy + 14 * SS, half, 46 * SS, angle, (196, 204, 226, 255)))
    img.alpha_composite(rotated_square(cx, cy, half, 46 * SS, angle, (246, 248, 253, 255)))
    d = ImageDraw.Draw(img)
    d.polygon(star(cx + 3 * SS, cy + 6 * SS, 78 * SS, 33 * SS, rot=-90 - angle), fill=(150, 80, 0, 255))
    d.polygon(star(cx, cy, 76 * SS, 32 * SS, rot=-90 - angle), fill=(255, 204, 36, 255), outline=(205, 125, 0, 255),
              width=4 * SS)
    d.polygon(star(cx - 8 * SS, cy - 10 * SS, 34 * SS, 14 * SS, rot=-90 - angle), fill=(255, 236, 140, 255))
    return img.resize((N, N), Image.LANCZOS)


def trilogy():
    """Three white dice in a row on gold, each with a star in its game's colour (blue Mario Party, red 2, green 3)."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    top, bottom = (255, 200, 70), (200, 100, 24)
    for y in range(S):
        t = y / (S - 1)
        d.line([(0, y), (S, y)], fill=tuple(round(a + (b - a) * t) for a, b in zip(top, bottom)) + (255,))
    colours = [(60, 160, 255), (235, 64, 64), (60, 160, 255), (52, 190, 80), (60, 160, 255), (255, 200, 40),
               (235, 64, 64)]
    for i, c in enumerate(colours):
        t = i / (len(colours) - 1)
        x = (56 + t * 400) * SS
        y = (440 - 20 * math.sin(t * math.pi * 1.6 + 0.3)) * SS
        rx, ry = 25 * SS, 16 * SS
        d.ellipse([x - rx, y - ry + 6 * SS, x + rx, y + ry + 6 * SS], fill=(90, 40, 8, 150))
        d.ellipse([x - rx, y - ry, x + rx, y + ry], fill=(255, 255, 255, 255))
        d.ellipse([x - rx + 5 * SS, y - ry + 5 * SS, x + rx - 5 * SS, y + ry - 5 * SS], fill=c + (255,))

    def die(cx, cy, half, angle, star_fill, star_edge, face=(246, 248, 253, 255), side=(196, 204, 226, 255)):
        shadow = rotated_square(cx + 12 * SS, cy + 20 * SS, half, 40 * SS, angle, (80, 30, 0, 140))
        img.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(9 * SS)))
        img.alpha_composite(rotated_square(cx + 5 * SS, cy + 12 * SS, half, 40 * SS, angle, side))
        img.alpha_composite(rotated_square(cx, cy, half, 40 * SS, angle, face))
        d = ImageDraw.Draw(img)
        r = half * 0.66
        d.polygon(star(cx + 3 * SS, cy + 5 * SS, r, r * 0.43, rot=-90 - angle), fill=(110, 60, 0, 220))
        d.polygon(star(cx, cy, r, r * 0.43, rot=-90 - angle), fill=star_fill, outline=star_edge,
                  width=4 * SS)
        d.polygon(star(cx - r * 0.1, cy - r * 0.13, r * 0.45, r * 0.19, rot=-90 - angle), fill=(255, 255, 255, 120))
    # In a row, the same size, in the games' order: none of them the main one.
    die(98 * SS, 195 * SS, 70 * SS, -8, (60, 150, 255, 255), (20, 70, 160, 255))    # Mario Party
    die(256 * SS, 195 * SS, 70 * SS, 4, (235, 64, 64, 255), (150, 20, 30, 255))     # Mario Party 2
    die(414 * SS, 195 * SS, 70 * SS, -6, (60, 190, 90, 255), (18, 100, 52, 255))    # Mario Party 3
    return img.resize((N, N), Image.LANCZOS)

icon = trilogy()
icon.save(os.path.join(HERE, "icon-star.png"), optimize=True)
icon.convert("RGB").resize((256, 256), Image.LANCZOS).save(os.path.join(ROOT, "switch", "icon.jpg"), quality=95)
print("icon.jpg and icon-star.png written")
