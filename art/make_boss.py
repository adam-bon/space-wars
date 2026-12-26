"""Draws the first boss: a vortex of iron blades around an eye.

Images are saved at twice their size in the game (name@2x.png). The six blades
are identical and lit from straight above, so they still look right while the
game spins them. The pupil is separate, so that the eye can follow the player.

Usage: python3 art/make_boss.py   (needs numpy, scipy and Pillow)
"""
from pathlib import Path
import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter

IMAGES = Path(__file__).resolve().parent.parent / "Resources" / "images"
BLADES = 250        # size in the game, in pixels
EYE = 96
rng = np.random.default_rng(7)


def grid(size):
    """Coordinates for a canvas four times the game size; the edge is at 1."""
    n = size * 4
    v = (np.arange(n) + .5) / n * 2 - 1
    return np.meshgrid(v, v)


def shade(mask, colour, bevel, bumps=0, dark=.25, shine=0):
    """Colour a shape as if it were raised, with edges that fall away over
    bevel pixels, lit from above."""
    d = distance_transform_edt(mask)
    t = np.clip(d / bevel, 0, 1)
    height = np.sqrt(1 - (1 - t) ** 2) * bevel + bumps
    gy, gx = np.gradient(gaussian_filter(height, 1.2))
    light = 1 / np.sqrt(1 + gx ** 2 + gy ** 2)
    light = dark + (1 - dark) * light ** 1.5
    rgb = np.array(colour)[None, None] * light[..., None]
    return np.clip(rgb + shine * 255 * np.clip(light - .93, 0, 1)[..., None] * 8, 0, 255)


def paint(img, mask, rgb):
    img[mask, :3] = rgb[mask]
    img[mask, 3] = 255


def save(img, size, name):
    img = np.clip(img, 0, 255).astype(np.uint8)
    # Shrink with the colours weighted by opacity, so edges don't go dark.
    f = img.astype(float)
    a = f[..., 3:] / 255
    small = np.concatenate([f[..., :3] * a, a], axis=2).reshape(size * 2, 2, size * 2, 2, 4).mean(axis=(1, 3))
    rgb = small[..., :3] / np.maximum(small[..., 3:], 1e-6)
    out = np.dstack([rgb, small[..., 3] * 255]).round().astype(np.uint8)
    Image.fromarray(out, "RGBA").save(IMAGES / name)


# ---------------------------------------------------------------- the blades
x, y = grid(BLADES)
n = x.shape[0]
r = np.hypot(x, y)
sector = 2 * np.pi / 6
# Follow a spiral out from the middle: u is how far round from the nearest
# blade's spine a point is, measured along the curve.
u = np.mod(np.arctan2(y, x) - 1.15 * np.log(np.maximum(r, .05)) + sector / 2, sector) - sector / 2
side = u * r
noise = gaussian_filter(rng.standard_normal((n, n)), 2.5)
noise /= noise.std()
scratches = gaussian_filter(rng.standard_normal((n, n)), (1, 9))
scratches /= scratches.std()
img = np.zeros((n, n, 4))


def flat(colour):
    return np.full((n, n, 3), np.array(colour, float))


taper = np.clip((.985 - r) / .60, 0, 1) ** .75
back, front = .150 * taper, .205 * taper            # each blade is fatter on its leading side
blade = (r > .30) & (side > -back) & (side < front) & (r < .985)

# Barbs along the back of each blade
for start, size in ((.52, .085), (.66, .070), (.79, .050)):
    f = np.clip((r - start) / size, 0, 1)
    barb = (f > 0) & (f < 1) & (side < 0) & (side > -(.150 * np.clip((.985 - start) / .60, 0, 1) ** .75 + size * .85 * f ** 1.6))
    blade |= barb

rim = (distance_transform_edt(~blade) < 5) & ~blade
paint(img, rim, flat((12, 8, 16)))
rgb = shade(blade, (104, 100, 122), 40, noise * .8 + scratches * .8, dark=.10, shine=.10)
paint(img, blade, rgb * (1 + .06 * scratches)[..., None])
edge = blade & (side > front - .030 * taper - .006)            # a honed cutting edge
paint(img, edge, shade(edge, (214, 212, 230), 9, dark=.35, shine=.3))

# A channel of energy down each blade, broken into segments
width = .036 * taper
channel = (np.abs(side - .012) < width) & (r > .42) & (r < .86) & (np.mod(r * 17, 1) > .16)
groove = distance_transform_edt(~channel) < 7
paint(img, groove & blade, flat((26, 6, 26)))
heat = np.clip(1 - np.abs(side - .012) / np.maximum(width, 1e-6), 0, 1)[..., None]
paint(img, channel, np.array((225, 20, 150.)) + (np.array((255, 190, 240.)) - np.array((225, 20, 150.))) * heat)

# The hub: dark iron, then a gold collar with rivets and fangs
hub = r < .47
paint(img, (r < .485) & ~hub, flat((12, 8, 16)))
plates = 3 * (np.mod(np.arctan2(y, x) * 24 / (2 * np.pi), 1) < .5)
paint(img, hub, shade(hub, (84, 78, 98), 26, gaussian_filter(plates * 1., 1) + noise * .6, dark=.12, shine=.1))
fang_angle = np.abs(np.mod(np.arctan2(y, x) * 18 / (2 * np.pi), 1) - .5) * 2      # 1 at a fang's point line
fang = (r > .36) & (r < .36 + .115 * np.clip(1 - fang_angle * 1.5, 0, 1))
paint(img, (distance_transform_edt(~fang) < 4) & (r > .36), flat((30, 18, 8)))
paint(img, fang, shade(fang, (244, 206, 112), 12, dark=.3, shine=.25))
collar = r < .385
paint(img, (r < .397) & ~collar, flat((30, 18, 8)))
paint(img, collar, shade(collar, (226, 172, 60), 13, dark=.18, shine=.35))
save(img, BLADES, "boss@2x.png")


# ---------------------------------------------------------------- the eye
x, y = grid(EYE)
n = x.shape[0]
r = np.hypot(x, y)
theta = np.arctan2(y, x)
veins = gaussian_filter(rng.standard_normal((n, n)), 5)
veins = np.abs(veins / veins.std())


def ball(name, white, vein):
    img = np.zeros((n, n, 4))
    whole = r < .90
    paint(img, r < .97, flat((14, 4, 10)))
    round_shade = np.sqrt(np.clip(1 - (r / .98) ** 2, 0, 1))[..., None] * .75 + .25
    rgb = np.array(white, float) * round_shade
    red = (np.clip(1 - veins / .10, 0, 1) * np.clip((r - .35) / .4, 0, 1))[..., None] * .85
    rgb = rgb * (1 - red) + np.array(vein, float) * red * round_shade
    paint(img, whole, rgb)
    save(img, EYE, name)


ball("boss_eye@2x.png", (250, 238, 222), (190, 20, 50))
ball("boss_eye_angry@2x.png", (255, 96, 84), (90, 0, 20))
ball("boss_eye_hit@2x.png", (255, 255, 255), (255, 255, 255))

IRIS = 50
x, y = grid(IRIS)
n = x.shape[0]
r = np.hypot(x, y)
theta = np.arctan2(y, x)
img = np.zeros((n, n, 4))
fibres = gaussian_filter(rng.standard_normal((1, 720)), (0, 1.5))[0]
fibres = (fibres / fibres.std())[((theta + np.pi) / (2 * np.pi) * 719).astype(int)]
t = np.clip(r / .92, 0, 1)[..., None]
colour = np.array((255, 190, 245.)) * (1 - t) + np.array((190, 0, 130.)) * t
paint(img, r < .98, flat((40, 0, 30)))
paint(img, r < .92, colour * (1 + .16 * fibres)[..., None])
paint(img, r < .50, flat((6, 2, 8)))
paint(img, np.hypot(x + .34, y + .36) < .17, flat((255, 255, 255)))
save(img, IRIS, "boss_pupil@2x.png")

# Its shots: round, because they fly in every direction. The soft outer glow
# is cut short, because every pixel that's drawn counts as a hit.
x, y = grid(20)
r = np.hypot(x, y)
img = np.zeros((*r.shape, 4))
img[..., :3] = np.where(r[..., None] < .42, (255, 240, 252), np.where(r[..., None] < .62, (255, 110, 210), (215, 10, 140)))
img[..., 3] = np.where(r < .70, 255, np.clip((.90 - r) / .20, 0, 1) * 170)
save(img, 20, "boss_shot@2x.png")
