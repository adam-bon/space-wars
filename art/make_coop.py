"""Draws what co-op adds: the second player's ship and bullets, the wreck each
ship leaves behind, and the revive.

Usage: python3 art/make_coop.py   (needs numpy, scipy and Pillow)
"""
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import distance_transform_edt, gaussian_filter
from make_queen import Canvas, mix
from metal import IMAGES

rng = np.random.default_rng(7)


def load(name):
    return np.asarray(Image.open(IMAGES / name).convert("RGBA")).astype(float)


def save(a, name):
    Image.fromarray(np.clip(a, 0, 255).round().astype(np.uint8), "RGBA").save(IMAGES / name)


def second_ship():
    """The same ship, with green where the blue is. The silver stays silver."""
    a = load("Player.png")
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    high = np.maximum(g, b)
    blue = np.clip((b - r) / np.maximum(high, 1) * 3, 0, 1)[..., None]      # how blue each pixel is
    green = np.stack([r * .85, high * 1.12 + 8, r * .75 + (g - r).clip(0) * .12], 2)
    out = a.copy(); out[..., :3] = a[..., :3] * (1 - blue) + green * blue
    save(out, "player2.png")

    # Its bullets are gold, because the aliens' are green.
    a = load("playerbullet.png")
    out = a.copy(); out[..., 0] = np.maximum(a[..., 2], a[..., 0]); out[..., 1] = a[..., 2] * .74 + a[..., 1] * .26; out[..., 2] = a[..., 0]
    save(out, "playerbullet2.png")


def wreck(ship, name):
    """The ship, burnt and in pieces that have drifted apart."""
    big = np.asarray(Image.open(IMAGES / ship).convert("RGBA").resize((344, 352), Image.LANCZOS)).astype(float)
    h, w = big.shape[:2]
    size = 432
    y, x = np.mgrid[:h, :w]
    seeds = np.array([(80, 235), (170, 95), (265, 240), (120, 160), (225, 160), (172, 270), (60, 310), (290, 315)], float)   # x, y
    wobble = gaussian_filter(rng.normal(size=(h, w)), 7) * 90
    d = np.stack([np.hypot(x - sx + wobble, y - sy - wobble) for sx, sy in seeds])
    piece = d.argmin(0)
    soot = np.clip(.62 + .22 * gaussian_filter(rng.normal(size=(h, w)), 12) * 16, .30, .85)[..., None]
    out = np.zeros((size, size, 4))
    for k, (sx, sy) in enumerate(seeds):
        mask = (piece == k) & (big[..., 3] > 100)
        if mask.sum() < 400:
            continue
        inside = distance_transform_edt(piece == k)
        ember = np.clip(1 - inside / 11, 0, 1)[..., None] ** 1.4
        chunk = big.copy()
        chunk[..., :3] = chunk[..., :3] * soot
        chunk[..., :3] = chunk[..., :3] * (1 - ember) + np.array((255, 120, 20.)) * ember + 90 * ember ** 4
        chunk[..., 3] = np.where(mask, 255, 0)
        layer = Image.new("RGBA", (size, size))
        layer.paste(Image.fromarray(np.clip(chunk, 0, 255).astype(np.uint8), "RGBA"), ((size - w) // 2, (size - h) // 2))
        away = np.array([sx - w / 2, sy - h / 2]); away = away / (np.hypot(*away) + 1) * rng.uniform(16, 34)
        layer = layer.rotate(rng.uniform(-24, 24), Image.BICUBIC, center=((size - w) / 2 + sx, (size - h) / 2 + sy), translate=tuple(away))
        l = np.asarray(layer).astype(float)
        a = l[..., 3:] / 255
        out[..., :3] = out[..., :3] * (1 - a) + l[..., :3] * a
        out[..., 3] = np.maximum(out[..., 3], l[..., 3])
    for _ in range(26):        # sparks
        px, py = rng.uniform(70, size - 70, 2); r = rng.uniform(2.2, 5)
        yy, xx = np.mgrid[:size, :size]; s = np.hypot(xx - px, yy - py) < r
        out[s] = (255, rng.uniform(130, 220), 60, 255)
    a = out[..., 3:] / 255
    s = np.concatenate([out[..., :3] * a, a], 2).reshape(size // 2, 2, size // 2, 2, 4).mean((1, 3))
    save(np.dstack([s[..., :3] / np.maximum(s[..., 3:], 1e-6), s[..., 3] * 255]), name)


def heart_shape(c, scale, dy=0):
    x, y = c.x / scale, -(c.y - dy) / scale
    return (x ** 2 + y ** 2 - 1) ** 3 - x ** 2 * y ** 3 < 0


def revive():
    for name, scale, lit in (("revive", 7.4, .0), ("revive_lit", 8.6, .35)):
        c = Canvas(33, 33)
        r = np.hypot(c.x, c.y); a = np.arctan2(c.y, c.x)
        spikes = (r < 15.8) & (np.abs(np.sin(a * 4)) * r < 1.5 + .4 * (r < 14)) & (r > 9)
        disc = r < 13.4
        c.edge(disc | spikes, 2, (20, 20, 30))
        light, *_ = c.light(disc | spikes, 9, dark=.45)
        c.paint(disc | spikes, np.clip(np.array((196, 206, 232.)) * light[..., None], 0, 255))
        c.paint(r < 11.8, mix((70, 24, 52), (26, 8, 24), r / 11.8))
        if lit:
            glow = np.clip(1 - r / 12, 0, 1)[..., None]
            c.img[..., :3] = np.where((r < 11.8)[..., None], c.img[..., :3] + np.array((255, 70, 170)) * glow * .7, c.img[..., :3])
        h = heart_shape(c, scale, .8)
        c.edge(h, 2, (60, 0, 30))
        light, *_ = c.light(h, 16, dark=.35)
        c.paint(h, np.clip(mix((255, 70, 150), (255, 170, 214), np.clip((-c.y - c.x) / 16 + .25 + lit, 0, 1)) * (light * 1.1 + lit * .3)[..., None], 0, 255))
        beat = [(-11.5, .4), (-4.6, .4), (-2.7, -3.6), (-.4, 5.0), (1.8, -1.4), (3.2, .4), (11.5, .4)]
        line = np.zeros(c.shape, bool)
        for p, q in zip(beat, beat[1:]):
            t = np.clip(((c.x - p[0]) * (q[0] - p[0]) + (c.y - p[1]) * (q[1] - p[1])) / ((q[0] - p[0]) ** 2 + (q[1] - p[1]) ** 2), 0, 1)
            line |= np.hypot(c.x - p[0] - t * (q[0] - p[0]), c.y - p[1] - t * (q[1] - p[1])) < .85
        line &= r < 11.4
        c.paint((distance_transform_edt(~line) < 2.4) & (r < 11.6) & ~line, (90, 0, 46))
        c.paint(line, (255, 255, 255))
        c.save(name + "@2x.png")


def wreck_glow():
    """A soft pink ring around the wreck while someone's carrying a revive."""
    n = 260
    y, x = (np.mgrid[:n, :n] + .5) / 2 - n / 4
    r = np.hypot(x, y)
    a = np.exp(-((r - 54) / 5.0) ** 2) * .85 + np.clip(1 - r / 58, 0, 1) * .30
    core = np.exp(-((r - 54) / 1.6) ** 2)[..., None]
    out = np.zeros((n, n, 4)); out[..., :3] = np.array((255, 80, 170.)) * (1 - core) + 255 * core; out[..., 3] = np.clip(a, 0, 1) * 255 * (r < 64)
    save(out, "wreck_glow@2x.png")


if __name__ == "__main__":
    second_ship()
    wreck("Player.png", "wreck@2x.png")
    wreck("player2.png", "wreck2@2x.png")
    revive()
    wreck_glow()
