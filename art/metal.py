"""Drawing helpers shared by the scripts that draw the bosses."""
from pathlib import Path
import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter

IMAGES = Path(__file__).resolve().parent.parent / "Resources" / "images"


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
