"""Draws the queen, the hive-ship that all the aliens come from: armour plates
over wet flesh, egg sacs with aliens curled up inside, spore guns, and a heart
behind a mouthful of ribs. Also the crown for beating her.

The parts that change during the fight are separate pictures. Everything is
saved at twice its size in the game (name@2x.png).

Usage: python3 art/make_queen.py   (needs numpy, scipy and Pillow)
"""
import sys
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import distance_transform_edt, gaussian_filter
from metal import IMAGES
from make_curves import curve, mirror

rng = np.random.default_rng(12)
CHITIN, FLESH, BRUISE, RAW = (92, 58, 128), (206, 142, 168), (120, 48, 104), (150, 20, 52)
BONE, SLIME, AMBER = (226, 210, 176), (150, 196, 58), (255, 158, 30)


def mix(a, b, t):
    a, b = np.asarray(a, float), np.asarray(b, float)
    return a + (b - a) * np.clip(t, 0, 1)[..., None]


class Canvas:
    """Four times the game size. Points are in game pixels from the middle, y down."""

    def __init__(self, width, height):
        self.w, self.h = width, height
        self.shape = (height * 4, width * 4)
        self.img = np.zeros((*self.shape, 4), np.float32)
        self.x, self.y = np.meshgrid((np.arange(width * 4) + .5) / 4 - width / 2, (np.arange(height * 4) + .5) / 4 - height / 2)

    def noise(self, size):
        v = gaussian_filter(rng.standard_normal(self.shape).astype(np.float32), size, mode="wrap")
        return v / v.std()

    def polygon(self, points):
        im = Image.new("L", self.shape[::-1])
        ImageDraw.Draw(im).polygon([((px + self.w / 2) * 4, (py + self.h / 2) * 4) for px, py in points], fill=255)
        return np.asarray(im) > 0

    def tube(self, points, widths):
        """A tapering limb along a smooth line."""
        p = np.array(curve(points, closed=False))
        w = np.interp(np.linspace(0, 1, len(p)), np.linspace(0, 1, len(widths)), widths) / 2
        im = Image.new("L", self.shape[::-1]); d = ImageDraw.Draw(im)
        for (px, py), r in zip(p, w):
            cx, cy, r = (px + self.w / 2) * 4, (py + self.h / 2) * 4, r * 4
            d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=255)
        return np.asarray(im) > 0

    def paint(self, mask, rgb, alpha=255):
        self.img[mask, :3] = np.broadcast_to(np.asarray(rgb, np.float32), (*self.shape, 3))[mask]
        self.img[mask, 3] = np.maximum(self.img[mask, 3], alpha)

    def edge(self, mask, width, colour=(20, 6, 20)):
        self.paint((distance_transform_edt(~mask) < width) & ~mask, colour)

    def light(self, mask, bevel, bumps=0, dark=.12, soft=1.2):
        """How brightly each spot is lit, for a raised shape, and which way it leans."""
        t = np.clip(distance_transform_edt(mask) / bevel, 0, 1)
        gy, gx = np.gradient(gaussian_filter(np.sqrt(1 - (1 - t) ** 2) * bevel * .9 + bumps, soft))
        up = 1 / np.sqrt(1 + gx ** 2 + gy ** 2)
        tilt = np.clip(1 + (gx + gy) * .16, .75, 1.3)          # a light up and to the left
        return (dark + (1 - dark) * up ** 1.5) * tilt, up, t, gx, gy

    def flesh(self, mask, bevel, folds=0, pale=FLESH, bruise=BRUISE):
        self.edge(mask, 5, (34, 4, 24))
        lumps = self.noise(6)
        lit, up, t, *_ = self.light(mask, bevel, folds + 2.6 * lumps)
        skin = mix(pale, bruise, .42 + .32 * self.noise(20))
        skin = mix(RAW, skin, .15 + t * 1.2)
        vein = np.clip(1 - np.abs(self.noise(9) + .35 * self.noise(4)) / .13, 0, 1) * np.clip(t * 2 - .4, 0, 1) * .75
        skin = skin * (1 - vein[..., None]) + np.array((74, 8, 70.)) * vein[..., None]
        wet = np.clip((up - .9) / .1, 0, 1) ** 2 * np.clip(lumps - .5, 0, 1)
        self.paint(mask, np.clip(skin * lit[..., None] + 255 * np.clip(wet * 1.4, 0, .85)[..., None], 0, 255))

    def shell(self, mask, colour, bevel, bumps=0, rim=True):
        """Hard, glossy armour, paler and worn along its edges."""
        self.edge(mask, 6, (10, 4, 16))
        grain = self.noise(3) * .5 + self.noise(12) * 1.4
        lit, up, t, gx, gy = self.light(mask, bevel, bumps + grain, dark=.10)
        tint = mix(colour, np.array(colour) * .45, .3 + .35 * self.noise(16))
        if rim:
            tint = mix(tint, np.array(colour) * .5 + np.array((210, 170, 220.)) * .5, np.clip(1 - distance_transform_edt(mask) / 12, 0, 1) * .7)
        gloss = np.exp(-(((gx + .35) / .22) ** 2 + ((gy + .35) / .22) ** 2)) * .42
        self.paint(mask, np.clip(tint * (lit * (1 + .10 * self.noise(2)))[..., None] + np.array((220, 200, 255.)) * gloss[..., None], 0, 255))

    def bone(self, mask, bevel=10):
        self.edge(mask, 5, (30, 14, 16))
        lit, *_ = self.light(mask, bevel, self.noise(3) * .5)
        stain = np.clip(self.noise(8) * .5 + .15, 0, 1) * .6
        self.paint(mask, np.clip(mix(BONE, (126, 82, 60), stain) * lit[..., None] * 1.05, 0, 255))

    def slime(self, where, amount, size=10, lean=0):
        blobs = self.noise(size) + lean * self.y / 40
        level = np.quantile(blobs[where], 1 - amount)
        goo = where & (blobs > level) & (self.img[..., 3] > 0)
        depth = gaussian_filter(np.clip((blobs - level) / .9, 0, 1), 1.5)
        gy, gx = np.gradient(gaussian_filter(np.sqrt(depth) * 13, 2.5))
        see = (.10 + .62 * np.sqrt(depth))[..., None]
        glint = np.exp(-(((gx + .42) / .20) ** 2 + ((gy + .42) / .20) ** 2)) * (depth > .06)
        self.paint(goo, np.clip(self.img[..., :3] * (1 - see) + np.array(SLIME, float) * see * 1.05 + 255 * np.clip(glint * .85, 0, .85)[..., None], 0, 255))

    def drip(self, px, py, length, thick):
        """A string of slime hanging down, with a drop at the end."""
        f = np.clip((self.y - py) / length, 0, 1)
        w = thick * (.42 + .20 * np.cos(f * 6) + .75 * np.exp(-((f - .88) / .12) ** 2))
        string = (self.y > py) & (self.y < py + length) & (np.abs(self.x - px - np.sin(f * 3) * 1.5) < w * np.clip((1 - f) / .08, 0, 1) ** .5)
        self.edge(string, 3, (36, 44, 6))
        lit, *_ = self.light(string, 8, dark=.45)
        self.paint(string, np.clip(np.array(SLIME, float) * lit[..., None] * 1.1, 0, 255))
        self.paint(string & (np.hypot(self.x - px - 1.2 + w * .3, self.y - py - length * .84) < thick * .3), (250, 255, 230))

    def glow(self, px, py, r, colour, spread=2.4, strength=.8):
        d = np.hypot(self.x - px, self.y - py) / r
        shine = np.clip(1 - d / spread, 0, 1)[..., None] ** 2 * strength * (self.img[..., 3:] > 0)
        self.img[..., :3] = self.img[..., :3] * (1 - shine) + np.array(colour, np.float32) * shine
        core = d < 1
        self.paint(core, mix(colour, (255, 255, 255), 1.15 - d * 1.35))

    def save(self, name, white=0):
        """Shrink to twice the game size, with the colours weighted by opacity so that the edges don't go dark."""
        f = np.clip(self.img, 0, 255)
        if white:
            f = f.copy(); f[..., :3] += (255 - f[..., :3]) * white
        a = f[..., 3:] / 255
        s = np.concatenate([f[..., :3] * a, a], axis=2).reshape(self.h * 2, 2, self.w * 2, 2, 4).mean(axis=(1, 3))
        out = np.dstack([s[..., :3] / np.maximum(s[..., 3:], 1e-6), s[..., 3] * 255]).round().astype(np.uint8)
        Image.fromarray(out, "RGBA").save(IMAGES / name)


def sides(points):
    return points, [(-px, py) for px, py in points]


# where the parts go, from the middle of her body. src/SpaceWars.c has the same numbers
SACS = ((-292, 34), (-160, 62), (160, 62), (292, 34))
GUNS = ((-226, 58), (-92, 82), (92, 82), (226, 58))


def body():
    c = Canvas(740, 280)
    # hooked arms
    for s in (1, -1):
        f = lambda pts: [(px * s, py) for px, py in pts]
        c.bone(c.tube(f([(338, 30), (362, 62), (354, 100), (326, 126)]), [15, 13, 9, 1]), 14)
        c.shell(c.tube(f([(300, -30), (338, -10), (350, 34)]), [40, 34, 22]), CHITIN, 34)
        c.bone(c.tube(f([(120, 60), (128, 92), (118, 112)]), [12, 9, 1]), 10)
        c.bone(c.tube(f([(194, 50), (200, 78), (190, 98)]), [12, 9, 1]), 10)
    # the wet underside
    belly = c.polygon(curve(mirror([(0, -104), (120, -108), (250, -106), (330, -64), (338, -10), (318, 26), (270, 36), (226, 48), (160, 58), (110, 74), (62, 92), (0, 96)])))
    folds = 5 * np.sin(np.hypot(c.x * .8, (c.y + 190) * 1.5) * .30) + 4 * np.sin(np.abs(c.x) * .16 + c.y * .05)
    c.flesh(belly, 74, folds)
    for px, py in SACS + GUNS:             # sockets
        r = 36 if (px, py) in SACS else 25
        d = np.hypot(c.x - px, (c.y - py + 14) * 1.15) / r
        ring = (d < 1) & belly
        c.flesh(ring, 26, 5 * np.sin(np.arctan2(c.y - py + 14, c.x - px) * 13), pale=(196, 78, 104), bruise=(110, 16, 60))
        c.paint((d < .66) & belly, mix((26, 2, 18), (90, 8, 44), d * 1.2))
    c.slime(belly & (c.y > -10), .30)
    # armour, from the outside in, so that each plate overlaps the next
    def ridge(cx, cy, k):                   # grooves that curve around the plate, each band lapping over the next
        band = np.mod(np.hypot((np.abs(c.x) - cx) * 1.25, c.y - cy) * k + .06 * np.sin(np.arctan2(c.y - cy, np.abs(c.x) - cx) * 9), 1)
        return 15 * band ** .6 * np.clip((1 - band) / .10, 0, 1)
    plates = [[(236, -122), (300, -118), (346, -74), (352, -24), (322, 2), (276, 6), (246, -8), (274, -60)],
              [(148, -128), (236, -130), (276, -72), (262, -10), (214, 16), (166, 14), (152, -2), (186, -62)],
              [(56, -130), (150, -134), (188, -70), (170, -4), (122, 30), (76, 30), (66, 8), (98, -58)]]
    for plate, k in zip(plates, ((262, -150, .040), (166, -160, .038), (72, -166, .036))):
        for pts in sides(plate):
            c.shell(c.polygon(curve(pts)), CHITIN, 150, ridge(*k))
    for px, py, tx, ty, w in ((336, -20, 370, -44, 15), (326, -84, 356, -112, 15), (262, -2, 278, 30, 12), (166, 10, 180, 40, 12), (252, -64, 262, -92, 11), (164, -66, 172, -96, 11)):
        for s in (1, -1):
            c.bone(c.tube([(px * s, py), ((px + tx) / 2 * s + 2 * s, (py + ty) / 2), (tx * s, ty)], [w, w * .7, 1]), 12)
    # her head: a crest like a crown, and too many eyes
    for px, py, w in ((82, -138, 17), (52, -139, 19), (20, -139, 21)):
        for s in (1, -1):
            c.bone(c.tube([(px * .62 * s, -84), (px * .82 * s, -112), (px * s, py + 4)], [w, w * .8, 2]), 14)
    head = c.polygon(curve(mirror([(0, -112), (38, -108), (74, -84), (86, -44), (72, -6), (46, 16), (24, 24), (0, 26)])))
    c.shell(head, (122, 66, 146), 190, 11 * np.exp(-(c.x / 4) ** 2) + 5 * np.sin(np.hypot(c.x * .8, c.y - 40) * .42) * (np.abs(c.x) > 8))
    for s in (1, -1):
        for px, py, a, b, tilt in ((36, -34, 21, 10, .42), (50, -62, 10, 6, .55), (24, -64, 8.5, 5.5, .35), (60, -20, 7, 5, .5), (16, -84, 5.5, 4, .2), (38, -86, 5.5, 4, .4)):
            u = (c.x * s - px) * np.cos(tilt) + (c.y - py) * -np.sin(tilt) * -1
            v = -(c.x * s - px) * np.sin(tilt) * -1 + (c.y - py) * np.cos(tilt)
            d = np.hypot(u / a, v / b)
            c.edge(d < 1.22, 4, (12, 2, 12)); c.paint(d < 1.22, (44, 8, 34))
            eye = d < 1
            c.paint(eye, mix((255, 226, 90), (214, 40, 10), d ** 1.3))
            c.paint(eye & (np.abs(u) < a * .13 * np.sqrt(np.clip(1 - (v / b) ** 2, 0, 1)) + .4), (16, 0, 6))
            c.paint(np.hypot(u + a * .35, v + b * .4) < b * .2, (255, 255, 240))
    # the hole her heart sits in
    d = np.hypot(c.x / 50, (c.y - 66) / 46)
    c.flesh(d < 1.16, 26, 6 * np.sin(np.arctan2(c.y - 66, c.x) * 17), pale=(204, 70, 96), bruise=(104, 10, 56))
    c.paint(d < .92, mix((16, 0, 12), (92, 6, 40), d))
    c.slime(c.img[..., 3] > 0, .13, 13, lean=.55)
    for px, py, length, thick in ((-257, 28, 48, 5.5), (-127, 50, 54, 5), (-57, 78, 44, 5), (62, 76, 52, 5.5), (127, 50, 46, 4.5), (192, 38, 56, 5.5), (259, 28, 40, 5)):
        c.drip(px, py, length, thick)
    c.save("queen@2x.png")


def sac():
    for state in ("", "_hit", "_burst"):
        c = Canvas(76, 92)
        r = np.hypot(c.x / 33, (c.y - 5 - np.abs(c.x) * .0) / np.where(c.y > 5, 37, 42))
        shape = (r < 1) & (c.y > -40)
        if state == "_burst":
            ragged = np.sin(c.x * .55) * 5 + np.sin(c.x * 1.3 + 1) * 3
            shell = shape & (c.y < 2 + ragged)
            c.flesh(shell, 20, 0, pale=(150, 90, 70), bruise=(84, 26, 40))
            inside = shell & (r < .78) & (c.y > -24)
            c.paint(inside, mix((18, 0, 10), (96, 24, 20), r))
            c.slime(shell, .35, 7)
            for px, py, length in ((-18, -2, 30), (4, 2, 38), (20, -4, 24)):
                c.drip(px, py, length, 4.5)
        else:
            c.edge(shape, 6, (44, 12, 4))
            lit, up, t, gx, gy = c.light(shape, 60, c.noise(7) * 1.6, dark=.35)
            goo = mix((255, 214, 92), (214, 84, 8), r ** 1.6)
            # whatever's inside, curled up
            a = np.arctan2(c.y - 10, c.x + 1); q = np.hypot(c.x + 1, c.y - 10)
            curl = np.abs(q - 13 - a * 1.7) < 5.4 - np.abs(a) * .9
            baby = curl | (np.hypot(c.x - 9, c.y - 1) < 8.5) | (np.abs(q - 21 + 2 * np.sin(a * 9)) < 1.1) & (a > -.4)
            soft = gaussian_filter((baby & shape).astype(np.float32), 5)
            goo = goo * (1 - .74 * soft[..., None]) + np.array((58, 10, 20.)) * .74 * soft[..., None]
            vein = np.clip(1 - np.abs(c.noise(9)) / .10, 0, 1) * np.clip(r * 1.5 - .3, 0, 1) * .6
            goo = goo * (1 - vein[..., None]) + np.array((150, 26, 16.)) * vein[..., None]
            shine = np.exp(-(((c.x + 13) / 6) ** 2 + ((c.y + 12) / 10) ** 2)) * .8
            c.paint(shape, np.clip(goo * lit[..., None] * 1.2 + 255 * shine[..., None], 0, 255))
            c.glow(12, -2, 1.7, (255, 50, 20), 3)
            collar = (np.abs(c.y + 36) < 7 - (c.x / 12) ** 2) & (np.abs(c.x) < 26)
            c.flesh(collar, 14, 4 * np.sin(c.x * 1.1), pale=(196, 78, 104))
            c.slime(shape & (c.y > 18), .25, 6)
            c.drip(3, 38, 8, 3.5)
        c.save(f"queen_sac{state}@2x.png", .8 if state == "_hit" else 0)


def gun():
    for state in ("_shut", "", "_hit", "_dead"):
        c = Canvas(56, 68)
        base = c.polygon(curve(mirror([(0, -31), (15, -30), (24, -18), (22, 0), (12, 10), (0, 12)])))
        c.flesh(base, 22, 4 * np.sin(c.y * .8), pale=(180, 84, 120))
        if state == "_dead":
            c.paint(np.hypot(c.x / 15, (c.y + 2) / 11) < 1 + .2 * np.sin(np.arctan2(c.y + 2, c.x) * 7), (22, 2, 16))
            for s in (1, -1):
                c.bone(c.tube([(14 * s, -8), (20 * s, 6), (15 * s, 15)], [9, 6, 1]), 8)
            c.slime(base, .4, 6); c.drip(-4, 6, 20, 4); c.drip(8, 8, 14, 3.5)
        elif state == "_shut":
            for s in (1, -1):
                c.shell(c.polygon(curve([(0, -26), (17 * s, -22), (24 * s, -4), (16 * s, 16), (3 * s, 26), (0, 26)])), (104, 72, 132), 26, 3 * np.sin(c.y * .7))
            c.paint((np.abs(c.x + np.sin(c.y * .9) * 1.4) < .9) & (np.abs(c.y) < 25), (14, 2, 14))
        else:
            barrel = c.polygon(mirror([(0, -14), (13, -12), (11, 2), (15, 16), (13, 26), (0, 26)]))
            c.shell(barrel, (70, 92, 74), 22, 4 * (np.mod(c.y * .16, 1) < .5))
            for s in (1, -1):
                c.bone(c.tube([(14 * s, -20), (21 * s, 0), (15 * s, 28)], [10, 9, 1]), 10)
            c.paint(np.hypot(c.x / 10, (c.y - 25) / 5.5) < 1, (14, 26, 6))
            c.glow(0, 25, 6.5, (110, 255, 60), 3)
            c.glow(0, -6, 3, (110, 255, 60), 3)
        c.save(f"queen_gun{state}@2x.png", .8 if state == "_hit" else 0)


def heart():
    for state in ("", "_hit"):
        c = Canvas(88, 88)
        wobble = 1 + .05 * np.sin(np.arctan2(c.y, c.x) * 5 + .6)
        r = np.hypot(c.x / 34, c.y / 36) / wobble
        for a, l in ((-.6, 40), (-1.3, 42), (-1.95, 41), (-2.6, 40), (.35, 39), (2.8, 39)):
            tip = (np.cos(a) * l, np.sin(a) * l)
            c.flesh(c.tube([(tip[0] * .6, tip[1] * .6), tip], [13, 9]), 10, pale=(214, 60, 90), bruise=(120, 10, 50))
        shape = r < 1
        c.flesh(shape, 60, 5 * np.sin(c.x * .22 + np.sin(c.y * .12) * 2), pale=(255, 84, 104), bruise=(196, 14, 58))
        for px, py, s in ((0, 2, 11), (-15, -13, 5), (15, 12, 5.5), (13, -16, 4)):
            c.glow(px, py, s, (255, 90, 170), 3, .9)
        c.save(f"queen_heart{state}@2x.png", .8 if state == "_hit" else 0)
    # her ribs close over it like a mouth: the left half, and the game flips it for the right
    for s, name in ((-1, "left"), (1, "right")):
        c = Canvas(64, 116)
        f = lambda pts: [((px - 26) * s, py) for px, py in pts]
        for k, py in enumerate((-40, -22, -4, 14, 32)):
            reach = -6 if k % 2 else -1
            c.bone(c.tube(f([(50, py - 5), (30, py - 9), (12, py - 2), (reach, py + 8)]), [12, 12, 10, 2]), 13)
        c.shell(c.polygon(curve(f([(40, -54), (54, -44), (57, 0), (50, 42), (34, 54), (39, 28), (43, 0), (39, -30)]))), (112, 66, 140), 22, 3 * np.sin(c.y * .55))
        c.slime(c.img[..., 3] > 0, .16, 8)
        c.save(f"queen_ribs_{name}@2x.png")


def spit():
    c = Canvas(20, 20)
    r = np.hypot(c.x, c.y) / 9.4
    c.paint(r < 1, mix((255, 255, 235), (40, 200, 20), r ** 1.2))
    c.paint((r > .84) & (r < 1), (14, 92, 8))
    c.save("queen_shot@2x.png")


def crown():
    c = Canvas(30, 24)
    gold = c.polygon([(-13, 9), (-14, -6), (-7, 1), (0, -10), (7, 1), (14, -6), (13, 9)])
    c.edge(gold, 4, (60, 28, 0))
    lit, *_ = c.light(gold, 10, dark=.4)
    c.paint(gold, np.clip(np.array((255, 206, 44.)) * lit[..., None] * 1.15, 0, 255))
    c.paint(gold & (np.abs(c.y - 6) < .7), (150, 84, 8))
    for px, py, colour in ((0, -9, (255, 60, 90)), (-13, -6, (110, 255, 60)), (13, -6, (110, 255, 60))):
        c.edge(np.hypot(c.x - px, c.y - py) < 1.9, 3, (60, 28, 0)); c.glow(px, py, 1.9, colour, 1.01, 0)
    c.save("crown@2x.png")


jobs = {f.__name__: f for f in (body, sac, gun, heart, spit, crown)}
if __name__ == "__main__":
    for name in sys.argv[1:] or jobs:
        jobs[name]()
