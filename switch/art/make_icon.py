"""Draws switch/icon.jpg (the .nro's and the NSP's 256x256 icon) and switch/art/icon-star.png: Star Roll's dice with
stars on their faces over a trail of board spaces, on gold filling the whole square (the HOME menu rounds the corners
itself), as three dice fanned out, one for each game: Star Roll Trilogy. Original art only.
    python switch/art/make_icon.py
"""
import math, os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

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

def make():
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    top, bottom = (255, 196, 64), (196, 96, 20)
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
        d.ellipse([x - rx, y - ry + 6 * SS, x + rx, y + ry + 6 * SS], fill=(80, 10, 20, 150))
        d.ellipse([x - rx, y - ry, x + rx, y + ry], fill=(255, 255, 255, 255))
        d.ellipse([x - rx + 5 * SS, y - ry + 5 * SS, x + rx - 5 * SS, y + ry - 5 * SS], fill=c + (255,))

    # Three dice fanned out, one for each game: the two behind tilted out, the front one straight, each with its star.
    def die(cx, cy, half, angle, face, side, star_fill, star_edge):
        shadow = rotated_square(cx + 12 * SS, cy + 20 * SS, half, 40 * SS, angle, (70, 20, 8, 140))
        img.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(9 * SS)))
        img.alpha_composite(rotated_square(cx + 5 * SS, cy + 12 * SS, half, 40 * SS, angle, side))
        img.alpha_composite(rotated_square(cx, cy, half, 40 * SS, angle, face))
        d = ImageDraw.Draw(img)
        r = half * 0.64
        d.polygon(star(cx + 3 * SS, cy + 5 * SS, r, r * 0.43, rot=-90 - angle), fill=(110, 60, 0, 200))
        d.polygon(star(cx, cy, r, r * 0.43, rot=-90 - angle), fill=star_fill, outline=star_edge, width=4 * SS)
        d.polygon(star(cx - r * 0.1, cy - r * 0.13, r * 0.45, r * 0.19, rot=-90 - angle), fill=(255, 255, 255, 110))
    die(118 * SS, 226 * SS, 84 * SS, 16, (255, 236, 238, 255), (214, 160, 170, 255), (235, 64, 64, 255), (150, 20, 30, 255))
    die(394 * SS, 226 * SS, 84 * SS, -16, (232, 242, 255, 255), (160, 180, 214, 255), (60, 150, 255, 255), (20, 70, 160, 255))
    die(256 * SS, 192 * SS, 94 * SS, 0, (246, 248, 253, 255), (196, 204, 226, 255), (255, 204, 36, 255), (205, 125, 0, 255))
    return img.resize((N, N), Image.LANCZOS)

icon = make()
icon.save(os.path.join(HERE, "icon-star.png"), optimize=True)
icon.convert("RGB").resize((256, 256), Image.LANCZOS).save(os.path.join(ROOT, "switch", "icon.jpg"), quality=95)
print("icon.jpg and icon-star.png written")
