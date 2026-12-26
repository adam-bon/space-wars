"""Draws the second boss: a living ship, a fat, slimy worm that has grown
over its own machinery, with a lamprey's mouth full of steel.

Everything faces right, and the game turns it to follow the worm's path. The
boils are separate, because they change as a piece gets damaged. Images are
saved at twice their size in the game (name@2x.png).

Usage: python3 art/make_worm.py   (needs numpy, scipy and Pillow)
"""
import numpy as np
from scipy.ndimage import distance_transform_edt, gaussian_filter
from metal import grid, paint, save, shade

HEAD, PIECE, BOIL, SHOT = 128, 84, 34, 20      # sizes in the game, in pixels
PALE, BRUISE, RAW = (244, 186, 164), (176, 92, 124), (168, 34, 44)
SLIME = (168, 190, 66)
CLAW = (58, 30, 30)
IRON, STEEL, RUST = (112, 114, 128), (188, 194, 210), (128, 62, 26)
rng = np.random.default_rng(5)


def noise(n, size):
    v = gaussian_filter(rng.standard_normal((n, n)), size, mode="wrap")
    return v / v.std()


def mix(a, b, t):
    a, b = np.asarray(a, float), np.asarray(b, float)
    return a + (b - a) * np.clip(t, 0, 1)[..., None]


def start(size, margin):
    """margin leaves room around the drawing, so that turning it doesn't cut the corners off."""
    x, y = (v * margin for v in grid(size))
    n = x.shape[0]
    return x, y, np.zeros((n, n, 4))


def flesh(img, mask, folds, bevel, pale=PALE, bruise=BRUISE, veins=1.0, sore=None, ambient=.10):
    """Wet, lumpy skin: blotchy, veined, raw around the edges, and shiny on top.
    It's inflamed around sore, which is where the metal goes in."""
    n = mask.shape[0]
    rim = distance_transform_edt(~mask) < 5
    paint(img, rim & ~mask, np.full((n, n, 3), (34, 6, 14.)))
    t = np.clip(distance_transform_edt(mask) / bevel, 0, 1)
    lumps = noise(n, 5)
    height = np.sqrt(1 - (1 - t) ** 2) * bevel * .9 + folds + 2.4 * lumps
    gy, gx = np.gradient(gaussian_filter(height, 1.1))
    up = 1 / np.sqrt(1 + gx ** 2 + gy ** 2)
    skin = mix(pale, bruise, .34 + .30 * noise(n, 17))
    skin = mix(np.array(RAW, float), skin, .25 + t * 1.1)
    if sore is not None:
        near = np.clip(1 - distance_transform_edt(~sore) / 26, 0, 1)
        skin = mix(skin, (176, 24, 34), near * 1.1)
    vein = np.abs(noise(n, 7) + .35 * noise(n, 3))
    vein = np.clip(1 - vein / .13, 0, 1) * np.clip(t * 2.2 - .5, 0, 1) * .7 * veins
    skin = skin * (1 - vein[..., None]) + np.array((104, 14, 62.)) * vein[..., None]
    rgb = skin * (ambient + (1 - ambient) * up ** 1.5)[..., None]
    wet = np.clip((up - .90) / .10, 0, 1) ** 2 * np.clip(lumps - .45, 0, 1)
    paint(img, mask, rgb + np.array((255, 236, 226.)) * np.clip(wet * 1.5, 0, .9)[..., None])


def slime(img, where, amount, seed_size=9):
    """Thick yellow-green goo in blobs, see-through at the edges and shiny on top. amount is roughly the share that's covered."""
    n = where.shape[0]
    blobs = noise(n, seed_size)
    level = np.quantile(blobs, 1 - amount)
    goo = where & (blobs > level) & (img[..., 3] > 0)
    depth = gaussian_filter(np.clip((blobs - level) / .9, 0, 1), 1.5)
    height = np.sqrt(depth) * 13
    gy, gx = np.gradient(gaussian_filter(height, 2.5))
    see = (.10 + .62 * np.sqrt(depth))[..., None]
    rgb = img[..., :3] * (1 - see) + np.array(SLIME, float) * see * 1.05
    glint = np.exp(-(((gx + .42) / .20) ** 2 + ((gy + .42) / .20) ** 2)) * (depth > .06)      # where the surface tilts towards a light up and to the left
    paint(img, goo, rgb + 255 * np.clip(glint * .85, 0, .85)[..., None])


def drips(img, x, y, places):
    """Strings of slime hanging off the edge: (direction from the middle, start, length, thickness)."""
    n = x.shape[0]
    for angle, begin, length, thick in places:
        for side in (1, -1):
            c, s = np.cos(angle), np.sin(angle) * side
            u, v = x * c + y * s, -x * s + y * c
            f = np.clip((u - begin) / length, 0, 1)
            w = thick * (.42 + .20 * np.cos(f * 6) + .75 * np.exp(-((f - .88) / .12) ** 2))     # thin in the middle, with a drop at the end
            string = (u > begin) & (u < begin + length) & (np.abs(v) < w * np.clip((1 - f) / .08, 0, 1) ** .5)
            paint(img, (distance_transform_edt(~string) < 3) & ~string & (img[..., 3] == 0), np.full((n, n, 3), (40, 44, 6.)))
            paint(img, string, shade(string, SLIME, 7, dark=.45, shine=.5))
            paint(img, string & (np.hypot(u - begin - length * .84, v + w * .3) < thick * .30), np.full((n, n, 3), (255, 255, 236.)))


def pimples(img, x, y, spots):
    """Sore red lumps with a head on them."""
    for px, py, size in spots:
        d = np.hypot(x - px, y - py) / size
        on = img[..., 3] > 0
        paint(img, on & (d < 1.7), img[..., :3] * .45 + np.array((196, 24, 40.)) * .55)
        bump = on & (d < 1)
        paint(img, bump, mix((255, 250, 190), (222, 168, 70), d))
        paint(img, on & (np.hypot(x - px + size * .3, y - py + size * .3) < size * .28), np.full((*x.shape, 3), (255, 255, 255.)))


def metal(img, mask, colour, bevel, bumps=0, rust=.5, outline=5, shine=.25):
    """Scratched, rusty plate with a dark outline."""
    n = mask.shape[0]
    rim = distance_transform_edt(~mask) < outline
    paint(img, rim & ~mask, np.full((n, n, 3), (12, 6, 10.)))
    scratches = gaussian_filter(rng.standard_normal((n, n)), (.8, 7))
    scratches /= scratches.std()
    edge = np.clip(1 - distance_transform_edt(mask) / 16, 0, 1)
    rgb = shade(mask, (255, 255, 255), bevel, bumps + scratches * .5, dark=.14, shine=shine) / 255
    tint = mix(colour, RUST, (noise(n, 9) * .5 + edge * .5 - .35) * 1.6 * rust)
    paint(img, mask, rgb * tint * (1 + .06 * scratches)[..., None])


def rivets(img, x, y, points, size):
    for px, py in points:
        for side in (1, -1):
            d = np.hypot(x - px, y - py * side)
            paint(img, d < size * 1.45, np.full((*x.shape, 3), (18, 10, 14.)))
            paint(img, d < size, mix((236, 238, 246), (92, 92, 104), d / size))


def hose(img, x, y, path, left, right, width):
    """A ribbed tube from left to right, on both sides. path gives how far out it is."""
    off = np.abs(y) - path(x)
    tube = (np.abs(off) < width) & (x > left) & (x < right)
    ribs = 3.5 * (np.mod(x * 15, 1) < .5)
    metal(img, tube, (74, 66, 72), 9, gaussian_filter(ribs, 1.2), rust=.1, outline=4, shine=.5)


def staples(img, x, y, along, points, length):
    """A cut held shut with wire: along says how far each point is from the cut."""
    skin = distance_transform_edt(img[..., 3] > 0) > 12
    cut = skin & (np.abs(along) < .022)
    paint(img, cut, np.full((*x.shape, 3), (70, 0, 10.)))
    for p in points:
        wire = skin & (np.abs(along) < length) & (np.abs(np.abs(y) - p) < .017)
        paint(img, (distance_transform_edt(~wire) < 3) & ~wire, np.full((*x.shape, 3), (20, 4, 8.)))
        paint(img, wire, np.full((*x.shape, 3), np.array(STEEL, float)))


def claws(img, x, y, places, colour=(206, 104, 104)):
    """Wet, stubby legs down both sides, curling backwards."""
    ay = np.abs(y)
    for root_x, root_y, length, width in places:
        t = np.clip((ay - root_y) / length, 0, 1)
        claw = (ay > root_y) & (ay < root_y + length) & (np.abs(x - (root_x + .06 * np.sin(t * 3) - .24 * t ** 2.2)) < width * (1 - t) ** .8 + .006)
        paint(img, (distance_transform_edt(~claw) < 4) & ~claw, np.full((*x.shape, 3), (34, 6, 14.)))
        paint(img, claw, shade(claw, colour, 10, 1.5 * np.sin(t * 34), dark=.2, shine=.5))
        paint(img, claw & (t > .66), shade(claw, CLAW, 8, dark=.3, shine=.6))                  # a black claw on the end


def hairs(img, x, y, count, inner, outer, where):
    """Thin black bristles."""
    for _ in range(count):
        a = rng.uniform(*where) * rng.choice((-1, 1))
        bend = rng.uniform(-.25, .25)
        end = rng.uniform(inner + .08, outer)
        r, th = np.hypot(x, y), np.arctan2(y, x)
        off = np.angle(np.exp(1j * (th - a - bend * (r - inner))))
        paint(img, (r > inner - .1) & (r < end) & (np.abs(off * r) < .011), np.full((*x.shape, 3), (40, 18, 22.)))


# ---------------------------------------------------------------- a piece of the body: a fat roll of wet flesh, swallowing what's left of its machinery
def socket_lips(img, x, y, sore_ring):
    """The iron ring that holds a boil, with skin growing back over most of it."""
    r, th = np.hypot(x, y), np.arctan2(y, x)
    n = x.shape[0]
    ring = (r < .47) & (r > .33)
    metal(img, ring, (98, 98, 112), 9, rust=.9)
    rivets(img, x, y, [(.405 * np.cos(a), .405 * np.sin(a)) for a in (.5, 1.25, 1.9, 2.7)], .030)
    lips = (r > .365 + .05 * np.sin(th * 5 + .6) + .045 * np.sin(th * 3 + 2)) & (r < .60)
    flesh(img, lips & (img[..., 3] > 0), 2.5 * np.sin(th * 26), 13, pale=(236, 128, 124), bruise=(190, 60, 84), veins=.5)
    paint(img, r < .335, np.full((n, n, 3), (40, 0, 8.)))


x, y, img = start(PIECE, 1.10)
n = x.shape[0]
r = np.hypot(x, y)
drips(img, x, y, ((1.75, .66, .32, .060),))
hairs(img, x, y, 10, .74, .98, (1.1, 2.3))
claws(img, x, y, ((.02, .66, .30, .085),))
body = (np.abs(y) < (.80 + .022 * np.cos(x * 15)) * np.clip(1 - np.abs(x / .90) ** 5, 0, 1) ** .5) & (np.abs(x) < .88)
arc = x + .16 * y ** 2
rings = np.abs(np.sin(arc * 7.2 + .35))                                                # fat rolls, with deep creases between them
flesh(img, body, 9 * rings ** .7, 60, sore=r < .44, veins=1.3, ambient=.30)
crease = np.clip(1 - rings / .22, 0, 1)[..., None] * .62
paint(img, body, img[..., :3] * (1 - crease) + np.array((70, 6, 24.)) * crease)
hose(img, x, y, lambda v: .57 + .05 * np.sin(v * 5), -.30, .10, .045)                   # a pipe that dips in and out of the skin
socket_lips(img, x, y, .5)
staples(img, x, y, arc + .56, (.12, .30), .075)
pimples(img, x, y, ((-.30, .55, .046), (.34, -.56, .052), (.36, .58, .034), (-.34, -.62, .038)))
slime(img, body & (r > .42), .34, 13)
save(img, PIECE, "worm_piece@2x.png")

# ---------------------------------------------------------------- the tail: flesh squeezed over an engine
x, y, img = start(PIECE, 1.10)
ay = np.abs(y)
r = np.hypot(x, y)
nozzle = (x > -.99) & (x < -.40) & (ay < .25 + .16 * np.clip((-.40 - x) / .59, 0, 1))
fire = (x < -.80) & (x > -1.02) & (ay < .34 * np.sqrt(np.clip(1 - ((x + .80) / .24) ** 2, 0, 1)))
drips(img, x, y, ((1.75, .44, .42, .064),))
hairs(img, x, y, 12, .55, .85, (1.2, 2.0))
claws(img, x, y, ((.14, .54, .34, .085),))
metal(img, nozzle, (84, 80, 92), 16, 5 * (np.mod(x * 9, 1) < .45), rust=1.0)
paint(img, fire, mix((255, 236, 150), (220, 40, 0), (np.hypot((x + .80) / .24, y / .34)) * 1.1))
width = .74 * np.clip((x + .74) / 1.15, 0, 1) ** .55
tail = (ay < (width + .035 * np.sin(x * 13)) * np.sqrt(np.clip(1 - np.abs(np.clip(x, 0, 1) / .76) ** 3, 0, 1))) & (x > -.72 + .16 * np.sin(y * 16))
arc = x + .24 * y ** 2
rings = np.abs(np.sin(arc * 8 + .35))
flesh(img, tail, 8 * rings ** .7, 46, sore=(r < .44) | nozzle, veins=1.3, ambient=.30)
crease = np.clip(1 - rings / .22, 0, 1)[..., None] * .62
paint(img, tail, img[..., :3] * (1 - crease) + np.array((70, 6, 24.)) * crease)
socket_lips(img, x, y, .48)
pimples(img, x, y, ((.34, .46, .050), (-.36, -.22, .042), (.08, -.58, .040)))
slime(img, (tail | nozzle) & (r > .42) & ~fire, .34, 13)
save(img, PIECE, "worm_tail@2x.png")


# ---------------------------------------------------------------- the head: mostly mouth
def head(name, mouth, throat_glow):
    x, y, img = start(HEAD, 1.12)
    n = x.shape[0]
    drips(img, x, y, ((.62, .62, .42, .056), (1.25, .70, .34, .060), (2.0, .72, .26, .046)))
    hairs(img, x, y, 34, .74, 1.0, (1.4, 2.9))
    # Fleshy pincers with steel tips, either side of the mouth
    ay = np.abs(y)
    a = np.clip((x - .20) / .80, 0, 1)
    pincer = (x > .20) & (x < 1.0) & (np.abs(ay - (.70 + .22 * np.sin(a * 2.6) - .46 * a ** 2.2)) < .115 * (1 - a) ** .62 + .006)
    flesh(img, pincer, 4 * np.sin(x * 44), 16, pale=(226, 120, 116), bruise=(170, 50, 80), veins=.5)
    metal(img, pincer & (a > .58), STEEL, 9, rust=.5, outline=3, shine=.4)
    paint(img, pincer & (a > .80), img[..., :3] * .35 + np.array((150, 0, 10.)) * .65)
    th = np.arctan2(y, x)
    r = np.hypot(x, y)
    skull = r < .80 + .035 * np.sin(th * 5 + 1) + .02 * np.sin(th * 11)
    cx = .20
    mr, mt = np.hypot(x - cx, y), np.arctan2(y, x - cx)
    collar = (mr < mouth + .155) & (mr >= mouth + .035)
    spine = (ay < .115) & (x < cx - mouth - .16) & (x > -.74)
    # Skin bunched up in rolls around the mouth, with armour bolted through it
    flesh(img, skull, 6 * np.abs(np.sin((mr - mouth) * 15)) ** .6 * (mr > mouth) + 2 * np.sin(mt * 26) * (mr < mouth + .3), 52, sore=collar | spine, veins=1.25)
    metal(img, spine, IRON, 12, rust=.8)
    vents = spine & (ay < .075) & (np.mod(x * 11, 1) < .5) & (x > -.80)                   # something hot inside
    paint(img, vents, mix((255, 190, 70), (190, 20, 0), ay / .075))
    metal(img, collar, (104, 104, 120), 11, rust=.7)
    rivets(img, x, y, [(cx + (mouth + .095) * np.cos(b), (mouth + .095) * np.sin(b)) for b in np.linspace(.13, np.pi - .13, 10)], .026)
    # Skin creeping back over the collar
    creep = (mr > mouth + .085 + .055 * np.sin(mt * 4 + 1) + .04 * np.sin(mt * 9)) & (mr < mouth + .26) & skull
    flesh(img, creep, 3 * np.sin(mt * 40), 15, pale=(236, 128, 124), bruise=(190, 60, 84), veins=.6)
    # Raw gums squeezed inside the steel collar, then the throat
    gums = mr < mouth + .045 + .012 * np.sin(mt * 17 + 1)
    flesh(img, gums, 5 * np.sin(mt * 34), 14, pale=(206, 60, 74), bruise=(150, 20, 48), veins=.4)
    hole = mr < mouth
    depth = np.clip(mr / mouth, 0, 1)
    paint(img, hole, mix(np.array(throat_glow, float), (18, 0, 6), depth * 1.35))
    ribs = hole & (np.abs(np.sin(depth * 15)) < .22)
    paint(img, ribs, img[..., :3] * .55)
    # Three rings of teeth, pointing in. The outer ones are steel, and the rest are filthy.
    for ring, (edge, length, count, turn) in enumerate(((.62, .24, 13, .3), (.84, .30, 17, 0), (1.04, .34, 22, .5))):
        frac = np.abs(np.mod(mt * count / (2 * np.pi) + turn, 1) - .5) * 2
        uneven = 1 + .22 * np.sin(np.floor(mt * count / (2 * np.pi) + turn) * 2.4)
        point = (edge - length * uneven * np.clip(1 - frac * 1.22, 0, 1)) * mouth
        tooth = (mr < edge * mouth) & (mr > point)
        paint(img, (distance_transform_edt(~tooth) < 3.5) & ~tooth & (mr < edge * mouth), np.full((n, n, 3), (30, 4, 10.)))
        rot = np.clip((mr / mouth - (edge - length)) / length, 0, 1)      # brown at the root
        colour = mix((236, 240, 250), (120, 104, 104), rot * .9) if ring == 2 else mix((250, 240, 206), (142, 92, 44), rot ** 1.6 * .95)
        paint(img, tooth, shade(tooth, (255, 255, 255), 6, dark=.35, shine=.35) / 255 * colour)
    pimples(img, x, y, ((-.10, .72, .040), (.10, -.76, .046), (-.72, -.10, .036), (.34, .74, .034), (-.18, -.52, .034)))
    slime(img, skull & (mr > mouth + .05), .32, 13)
    # A camera on each side, with living eyes crowded around it
    for ex, ey, er in ((-.62, .24, .078), (-.30, .66, .070), (-.60, .47, .064), (-.36, .20, .056), (-.47, .62, .052)):
        d = np.hypot(x - ex, ay - ey)
        paint(img, d < er * 1.38, np.full((n, n, 3), (120, 24, 40.)))
        paint(img, d < er * 1.14, np.full((n, n, 3), (30, 0, 6.)))
        paint(img, d < er, mix((255, 206, 60), (150, 50, 0), d / er))
        paint(img, (np.abs(ay - ey) < er * .95) & (np.abs(x - ex) < er * .26 * np.sqrt(np.clip(1 - ((ay - ey) / er) ** 2, 0, 1))), np.full((n, n, 3), (6, 0, 2.)))
        paint(img, np.hypot(x - ex + er * .35, ay - ey + er * .35) < er * .22, np.full((n, n, 3), (255, 255, 255.)))
    lens = np.hypot(x + .40, ay - .42)
    metal(img, lens < .165, (150, 152, 168), 9, rust=.3, shine=.4)
    paint(img, lens < .118, np.full((n, n, 3), (10, 2, 6.)))
    paint(img, lens < .100, mix((255, 60, 40), (70, 0, 6), lens / .100))
    paint(img, lens < .036, np.full((n, n, 3), (255, 236, 214.)))
    paint(img, np.hypot(x + .445, ay - .375) < .020, np.full((n, n, 3), (255, 255, 255.)))
    save(img, HEAD, name)


head("worm_head@2x.png", .34, (96, 0, 12))
head("worm_head_open@2x.png", .53, (190, 16, 10))


# ---------------------------------------------------------------- the boils in its sockets: swollen, then burst, then a flash
def boil(name, stage):
    x, y = grid(BOIL)
    n = x.shape[0]
    r, th = np.hypot(x, y), np.arctan2(y, x)
    img = np.zeros((n, n, 4))
    edge = .90 + .05 * np.sin(th * 5 + stage)
    if stage == 2:
        paint(img, r < edge, np.full((n, n, 3), (255, 255, 255.)))
    else:
        paint(img, r < edge, mix((206, 40, 46), (110, 10, 34), r))                              # inflamed ring
        sac = r < (.70 + .03 * np.sin(th * 7))
        if stage == 0:                                                                          # tight and full of pus
            rgb = shade(sac, (238, 226, 120), 30, dark=.35, shine=.2)
            paint(img, sac, rgb)
            vein = sac & (np.abs(noise(n, 5)) < .10)
            paint(img, vein, np.full((n, n, 3), (190, 90, 50.)))
            paint(img, r < .17, np.full((n, n, 3), (255, 252, 214.)))
        else:                                                                                   # split open and bleeding
            paint(img, sac, mix((60, 0, 8), (190, 16, 20), r / .7))
            split = sac & (np.abs(np.sin(th * 2.5 + 6 * r)) < .30)
            paint(img, split, np.full((n, n, 3), (255, 150, 40.)))
            paint(img, r < .24, np.full((n, n, 3), (255, 226, 130.)))
        paint(img, np.hypot(x + .28, y + .32) < .12, np.full((n, n, 3), (255, 255, 255.)))
    save(img, BOIL, name)


boil("worm_core@2x.png", 0)
boil("worm_core_hurt@2x.png", 1)
boil("worm_core_hit@2x.png", 2)

# Its spit: a glob of blood
x, y = grid(SHOT)
r = np.hypot(x, y)
img = np.zeros((*r.shape, 4))
img[..., :3] = np.where(r[..., None] < .34, (255, 236, 220), np.where(r[..., None] < .60, (255, 70, 60), (190, 0, 16)))
img[..., 3] = np.where(r < .70, 255, np.clip((.90 - r) / .20, 0, 1) * 170)
save(img, SHOT, "worm_shot@2x.png")
