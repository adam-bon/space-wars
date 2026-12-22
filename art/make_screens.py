"""Builds the 2x full-screen images in Resources/images from the art in this folder.

    background-original.png   the purchased starfield, no watermark (1448x1086)
    watermarked/*.jpg         the 2017 800x600 screens, made on a watermarked copy

Writes background@2x.png, menu@2x.png and gameover@2x.png at 1600x1200.

The 2017 menu and game-over screens are text pasted over the watermarked
background. Subtracting that background leaves only the text; each word is a
flat colour, so it is redrawn as coverage x colour, scaled up, edge-sharpened
and laid over the clean starfield. Needs Pillow, numpy and scipy.
"""
import os

import numpy as np
from PIL import Image
from scipy import ndimage as ndi

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'Resources', 'images')
W, H = 1600, 1200

# The words' colours, as close as JPEG lets us read them (most are MS Paint's).
PALETTE = np.array([[181, 230, 29], [255, 255, 255], [63, 72, 204], [218, 0, 34], [127, 127, 127]], float)


def load(path):
    return np.asarray(Image.open(os.path.join(HERE, path)).convert('RGB'), float)


def to_linear(x):
    return np.where(x <= 0.04045, x / 12.92, ((x + 0.055) / 1.055) ** 2.4)


def to_srgb(x):
    x = np.clip(x, 0, 1)
    return np.where(x <= 0.0031308, x * 12.92, 1.055 * x ** (1 / 2.4) - 0.055)


def resize(channel, size):
    return np.asarray(Image.fromarray(channel.astype(np.float32), 'F').resize(size, Image.LANCZOS))


def save(rgb01, name):
    Image.fromarray((np.clip(rgb01, 0, 1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(OUT, name), optimize=True)


def text_layer(screen, old_bg):
    """Returns (coverage 0..1, palette index) per pixel of an 800x600 screen."""
    diff = screen - old_bg
    strength = np.abs(diff).max(2)
    words, count = ndi.label(ndi.binary_dilation(strength > 60, iterations=4))
    coverage = np.zeros(strength.shape)
    colour = np.zeros(strength.shape, int)
    for i in range(1, count + 1):
        word = words == i
        solid = word & (strength > 0.85 * strength[word].max())
        c = np.argmin(((PALETTE - np.median(screen[solid], 0)) ** 2).sum(1))
        span = PALETTE[c] - old_bg
        # screen = a*colour + (1-a)*old_bg, solved for a
        a = (diff * span).sum(2) / np.maximum((span * span).sum(2), 1)
        coverage[word] = np.clip(a[word], 0, 1)
        colour[word] = c
    coverage[coverage < 0.06] = 0
    return coverage, colour


def main():
    # Resize in linear light so faint stars keep their brightness.
    src = load('background-original.png') / 255
    bg = np.stack([to_srgb(resize(to_linear(src[..., c]), (W, H))) for c in range(3)], 2)
    save(bg, 'background@2x.png')

    old_bg = load('watermarked/background.jpg')
    for name in ('menu', 'gameover'):
        coverage, colour = text_layer(load(f'watermarked/{name}.jpg'), old_bg)
        a = np.clip(resize(coverage, (W, H)), 0, 1)
        t = np.clip((a - 0.2) / 0.6, 0, 1)
        a = (t * t * (3 - 2 * t))[..., None]        # sharpen edges back to ~1px
        c = np.asarray(Image.fromarray(colour.astype(np.uint8)).resize((W, H), Image.NEAREST))
        save(a * PALETTE[c] / 255 + (1 - a) * bg, f'{name}@2x.png')


if __name__ == '__main__':
    main()
