"""Draws the three power-ups the boss drops: the game's own bullet, shield and
bomb in a gold ring like the one around the boss's eye. Saved at twice their
size in the game (name@2x.png).

Usage: python3 art/make_powerups.py   (needs numpy and Pillow)
"""
from pathlib import Path
import numpy as np
from PIL import Image

IMAGES = Path(__file__).resolve().parent.parent / "Resources" / "images"
SIZE = 60           # size in the game, in pixels


def ring(glow):
    n = SIZE * 8
    v = (np.arange(n) + .5) / n * 2 - 1
    x, y = np.meshgrid(v, v)
    r = np.hypot(x, y)
    img = np.zeros((n, n, 4))
    inside = np.clip(1 - r / .80, 0, 1)[..., None]
    img[..., :3] = np.array((10, 8, 20.)) + np.array(glow, float) * inside * .75
    band = 1 - np.abs(r - .885) / .10                       # 1 along the middle of the gold band
    gold = np.array((236, 184, 70.)) * (.30 + .70 * np.clip(band, 0, 1) ** .6)[..., None] + 90 * np.clip(band - .7, 0, 1)[..., None]
    on_band = (r > .785) & (r < .985)
    img[on_band, :3] = gold[on_band]
    rivet = np.hypot(np.mod(np.arctan2(y, x) * 8 / (2 * np.pi), 1) * .69 - .345, r - .885) < .045
    img[rivet, :3] = (90, 56, 14)
    img[(np.abs(r - .785) < .018) | (r > .965), :3] = (30, 18, 8)
    img[..., 3] = 255 * (r < .99)
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGBA").resize((SIZE * 2, SIZE * 2), Image.BOX)


def power_up(name, glow, parts):
    img = ring(glow)
    for file, x, y in parts:
        icon = Image.open(IMAGES / file).convert("RGBA")
        icon = icon.resize((icon.width * 2, icon.height * 2), Image.BICUBIC)
        img.alpha_composite(icon, (SIZE + x * 2 - icon.width // 2, SIZE + y * 2 - icon.height // 2))
    img.save(IMAGES / name)


power_up("power_rapid@2x.png", (0, 40, 150), [("playerbullet.png", -11, 8), ("playerbullet.png", 11, 8), ("playerbullet.png", 0, -7)])
power_up("power_shield@2x.png", (60, 150, 220), [("small_shield.png", 0, 1)])
power_up("power_bomb@2x.png", (200, 60, 10), [("bomb_lit.png", 0, 0)])
