"""Draws the bomb pickup's images, to match the 2017 art.

The bomb is 33x33 with hard edges, like the ammo and shield pickups. Its shots
are the player's bullet and its blast is the ammo orb, both recoloured.

Usage: python3 art/make_bomb.py   (needs Pillow)
"""
import math
from pathlib import Path
from PIL import Image, ImageDraw, ImageOps

IMAGES = Path(__file__).resolve().parent.parent / "Resources" / "images"
SIZE = 33
BIG = 8   # draw this many times larger, then shrink


def bomb(lit):
    img = Image.new("RGBA", (SIZE * BIG, SIZE * BIG), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    def disc(radius, fill, x=0, y=0):
        cx, cy = (SIZE / 2 + x) * BIG, (SIZE / 2 + y) * BIG
        r = radius * BIG
        draw.ellipse((cx - r, cy - r, cx + r, cy + r), fill=fill)

    for i in range(8):   # spikes, like a sea mine
        a = math.radians(i * 45)
        across = math.radians(90)
        tip, base, half = 16.4, 10, 2.6
        draw.polygon([
            ((SIZE / 2 + math.cos(a) * r + math.cos(a + across) * w) * BIG,
             (SIZE / 2 + math.sin(a) * r + math.sin(a + across) * w) * BIG)
            for r, w in ((base, -half), (tip, -.6), (tip, .6), (base, half))
        ], fill=(168, 178, 200))
    disc(12.2, (225, 231, 242))          # pale rim, as on the shield
    disc(11.0, (30, 33, 48))
    disc(10.4, (66, 72, 96))
    disc(8.6, (104, 112, 140), -1.2, -1.2)
    disc(7.6, (66, 72, 96), -.2, -.2)
    disc(5.8, (20, 8, 14))
    if lit:
        disc(5.8, (190, 14, 14))
        disc(4.6, (255, 60, 30))
        disc(2.4, (255, 235, 200), -.4, -.4)
    else:
        disc(4.6, (110, 14, 20))
        disc(1.4, (190, 60, 60), -1.3, -1.3)

    small = img.resize((SIZE, SIZE), Image.BOX)
    small.putalpha(small.getchannel("A").point(lambda a: 255 if a >= 128 else 0))
    return small


def recolour(name, shade, dark, mid, light):
    """The same picture in new colours. shade picks what decides them: the green
    channel separates blue from cyan, and the red one is only high near white."""
    src = Image.open(IMAGES / name).convert("RGBA")
    r, g, b, a = src.split()
    out = ImageOps.colorize({"green": g, "blue": b}[shade], dark, light, mid=mid)
    out.paste(Image.new("RGB", src.size, (255, 255, 235)), mask=r)   # white-hot middle
    out.putalpha(a)
    return out


bomb(False).save(IMAGES / "bomb.png")
bomb(True).save(IMAGES / "bomb_lit.png")
recolour("playerbullet.png", "blue", (0, 0, 0), (150, 40, 0), (255, 110, 0)).save(IMAGES / "bombshot.png")
blast = recolour("ammo.png", "green", (150, 10, 0), (255, 90, 0), (255, 215, 60))
blast.resize((99, 99), Image.BICUBIC).save(IMAGES / "blast.png")
