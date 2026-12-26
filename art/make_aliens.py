"""Draws the aliens added in version 2.0: the thief, and the splitter with the
little ships it breaks into. Saved at twice their size in the game (name@2x.png).

Usage: python3 art/make_aliens.py   (needs numpy, scipy and Pillow)
"""
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import binary_dilation, gaussian_filter
from metal import paint, save, shade

rng = np.random.default_rng(20)


class Sheet:
    """A square canvas, four times the game size. Points are in game pixels
    from the middle, with y going down."""

    def __init__(self, size):
        self.size, self.n = size, size * 4
        self.img = np.zeros((self.n, self.n, 4))
        v = (np.arange(self.n) + .5) / 4 - size / 2
        self.x, self.y = np.meshgrid(v, v)
        self.grit = sum(gaussian_filter(rng.normal(size=(self.n, self.n)), s) * s for s in (1.5, 4, 9))
        self.grit /= self.grit.std()

    def polygon(self, points):
        im = Image.new("L", (self.n, self.n))
        ImageDraw.Draw(im).polygon([((px + self.size / 2) * 4, (py + self.size / 2) * 4) for px, py in points], fill=255)
        return np.asarray(im) > 0

    def line(self, a, b, width):
        ax, ay, bx, by = *a, *b
        t = np.clip(((self.x - ax) * (bx - ax) + (self.y - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2), 0, 1)
        return np.hypot(self.x - ax - t * (bx - ax), self.y - ay - t * (by - ay)) < width / 2

    def part(self, mask, colour, bevel=16, rough=.10, shine=.5, outline=3):
        """One piece of the hull, on top of whatever is there, with a dark edge."""
        if outline:
            edge = binary_dilation(mask, iterations=outline) & ~mask
            self.img[edge] = (10, 7, 9, 255)
        rgb = shade(mask, (255, 255, 255), bevel, bumps=self.grit * .5, dark=.22, shine=shine) / 255
        colour = np.broadcast_to(np.asarray(colour, float), (self.n, self.n, 3))
        paint(self.img, mask, np.clip(colour * rgb * (1 + rough * self.grit[..., None]), 0, 255))

    def glow(self, px, py, r, colour, spread=2.2):
        """A lit spot that shines on whatever is around it."""
        d = np.hypot(self.x - px, self.y - py) / r
        there = self.img[..., 3] > 0
        shine = np.clip(1 - d / spread, 0, 1)[..., None] ** 2 * .8
        self.img[..., :3] = np.where(there[..., None], self.img[..., :3] * (1 - shine) + np.array(colour) * shine, self.img[..., :3])
        core = d < 1
        self.img[core, :3] = (np.array(colour) + (255 - np.array(colour)) * np.clip(1.15 - d[core] * 1.3, 0, 1)[:, None])
        self.img[core, 3] = 255


def curve(points, closed=True, steps=14):
    """A smooth line through some points (Catmull-Rom)."""
    p = np.array(points, float)
    n = len(p)
    out = []
    for i in range(n if closed else n - 1):
        a, b, c, d = (p[(i + k) % n] if closed else p[min(max(i + k, 0), n - 1)] for k in (-1, 0, 1, 2))
        for t in np.arange(steps) / steps:
            out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    return out if closed else out + [p[-1]]


def mirror(points):
    """Finish a shape that was given as its right half, from top to bottom."""
    return points + [(-px, py) for px, py in reversed(points) if px]


def thief():
    s = Sheet(84)
    yellow, steel, black = (242, 186, 22), (92, 94, 108), (38, 35, 40)
    for side in (1, -1):
        f = lambda pts: [(px * side, py) for px, py in pts]
        # wings, swept back
        s.part(s.polygon(f([(6, -8), (22, -26), (39, -37), (35, -24), (38, -19), (30, -13), (31, -8), (20, -4), (9, 0)])), (70, 58, 40), bevel=7, rough=.2, shine=.2)
        for tip in ((37, -35), (36, -20), (29, -9)):
            s.part(s.line((8 * side, -5), (tip[0] * side, tip[1]), 1.6), steel, bevel=4, outline=1)
        # arms
        s.part(s.line((9 * side, 2), (26 * side, -1), 6), steel, bevel=10)
        s.part(s.line((26 * side, -1), (30 * side, 13), 6.5), steel, bevel=10)
        # pincers
        s.part(s.polygon(f(curve([(26, 10), (34, 9), (40, 19), (38, 30), (27, 40), (32, 29), (31, 20)]))), yellow, bevel=11)
        s.part(s.polygon(f(curve([(31, 13), (26, 11), (20, 17), (18, 27), (23, 37), (23.5, 27), (28, 20)]))), yellow, bevel=9)
        for px, py in ((35.5, 24), (33.5, 31)):
            s.part(s.line((px * side, py), ((px - 5) * side, py - 1.5), 1.8), black, bevel=3, outline=0)
        s.part(np.hypot(s.x - 26 * side, s.y + 1) < 4.4, yellow, bevel=9)
    # abdomen, with a wasp's stripes
    body = s.polygon(curve(mirror([(0, -40), (6, -34), (11, -25), (11, -15), (6, -7), (0, -5)])))
    stripes = np.where((np.mod(s.y + 40 - np.abs(s.x) * .35, 9.5) < 4.2)[..., None], np.array(black, float), np.array(yellow, float))
    s.part(body, stripes, bevel=34, rough=.06, shine=.8)
    s.part(s.polygon(curve(mirror([(0, -12), (9, -10), (14, -1), (11, 8), (0, 11)]))), black, bevel=22, shine=.9)
    s.part(s.polygon(curve(mirror([(0, -7), (4, -6), (6, 1), (3, 7), (0, 8)]))), yellow, bevel=12)
    s.part(s.polygon(curve(mirror([(0, 7), (7, 8), (10, 14), (6, 21), (0, 23)]))), steel, bevel=18, shine=.7)
    for side in (1, -1):
        s.part(s.line((3 * side, 20), (5.5 * side, 27), 2.2), black, bevel=4, outline=1)
        s.glow(4.4 * side, 14.5, 2.5, (255, 40, 20))
    save(s.img, s.size, "thief@2x.png")


def wedge(s, turn, move=(0, 0)):
    """One of the splitter's three ships. Pointing down, unless it's turned."""
    a = np.radians(turn)
    f = lambda pts: [(px * np.cos(a) - (py + move[1]) * np.sin(a) + move[0], px * np.sin(a) + (py + move[1]) * np.cos(a)) for px, py in pts]
    red, dark, steel = (206, 26, 34), (96, 10, 22), (96, 92, 104)
    for side in (1, -1):
        s.part(s.polygon(f([(side * px, py) for px, py in ((10, 9), (24, 7), (19, 16), (25, 20), (16, 26))])), steel, bevel=8, shine=.6)   # fins
    s.part(s.polygon(f(curve(mirror([(0, 4), (9, 5), (17, 13), (16, 24), (8, 33), (3, 41), (0, 43)])))), red, bevel=26, rough=.12, shine=.8)
    for side in (1, -1):
        s.part(s.polygon(f([(side * px, py) for px, py in ((4, 9), (9, 9), (13.5, 15), (12.5, 23), (7, 29), (8.5, 19))])), dark, bevel=8, outline=1)
        s.part(s.line(*f([(side * 5, 33), (side * 9, 38)]), 2), steel, bevel=4, outline=1)
    s.part(s.polygon(f(curve(mirror([(0, 12), (3, 14), (4.5, 21), (2.5, 28), (0, 30)])))), (40, 26, 30), bevel=9, outline=1)
    gx, gy = f([(0, 21)])[0]
    s.glow(gx, gy, 2.7, (255, 190, 40), spread=3)


def splitter():
    s = Sheet(96)
    for turn in (0, 120, 240):
        wedge(s, turn)
    for turn in (60, 180, 300):     # the clamps that hold them together
        a = np.radians(turn)
        end = (-np.sin(a) * 15, np.cos(a) * 15)
        s.part(s.line((0, 0), end, 6), (96, 92, 104), bevel=10, shine=.7)
        s.part(np.hypot(s.x - end[0], s.y - end[1]) < 4.6, (58, 54, 64), bevel=9)
    s.part(np.hypot(s.x, s.y) < 9.5, (70, 64, 76), bevel=9)
    s.glow(0, 0, 6, (255, 150, 20), spread=2.4)
    save(s.img, s.size, "splitter@2x.png")
    s = Sheet(52)
    wedge(s, 0, move=(0, -24))
    save(s.img, s.size, "splinter@2x.png")


thief()
splitter()
