"""Makes the sounds of shooting a boss: hit_metal for the eye's blades, and
hit_flesh for the worm and the queen. Three of each, so that rapid fire doesn't
repeat the same one.

Each is built from layers, like a film's punch: a click so it starts sharply, a
crack, a low thump that drops in pitch, and what the thing is made of.

Usage: python3 art/make_hit_sounds.py   (needs numpy and scipy)
"""
import wave
from pathlib import Path
import numpy as np
from scipy.signal import butter, sosfilt

RATE = 44100
SOUNDS = Path(__file__).parent.parent / "Resources" / "sounds"


def band(x, low, high):
    return sosfilt(butter(2, [low, high], "band", fs=RATE, output="sos"), x)


def fade(t, attack, decay):
    return np.minimum(1, t / attack) * np.exp(-t / decay)


def thump(t, start, end, drop, decay):
    """A sine that falls in pitch, which is what makes a hit feel heavy."""
    f = end + (start - end) * np.exp(-t / drop)
    return np.sin(2 * np.pi * np.cumsum(f) / RATE) * fade(t, .0012, decay)


def finish(s, name, peak):
    s = np.tanh(s / np.abs(s).max() * 2.0)                      # a bit of squash glues the layers together
    s *= np.minimum(1, np.arange(len(s))[::-1] / (RATE * .02))  # no click at the end
    s *= peak / np.abs(s).max()
    with wave.open(str(SOUNDS / f"{name}.wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes((s * 32767).astype("<i2").tobytes())


def metal(seed):
    rng = np.random.default_rng(seed)
    t = np.arange(int(RATE * .20)) / RATE
    noise = rng.standard_normal(len(t))
    pitch = 1 + (seed - 2) * .05
    s = .62 * thump(t, 460 * pitch, 118, .020, .050)
    s += .42 * thump(t, 820 * pitch, 235, .016, .030)           # the knock, which small speakers can play
    s += 1.70 * band(noise, 1600, 6500) * fade(t, .0004, .012)  # the crack
    s += .80 * band(noise, 400, 1400) * fade(t, .001, .028)
    for f, a, d in ((623, .22, .045), (941, .18, .034), (1487, .15, .024), (2213, .10, .016)):   # the ring of the blades, kept short
        s += a * np.sin(2 * np.pi * f * pitch * t + rng.uniform(0, 6)) * fade(t, .0008, d)
    finish(s, f"hit_metal{seed}", .64)


def flesh(seed):
    rng = np.random.default_rng(seed + 10)
    t = np.arange(int(RATE * .23)) / RATE
    noise = rng.standard_normal(len(t))
    pitch = 1 + (seed - 2) * .06
    s = .62 * thump(t, 380 * pitch, 96, .026, .062)
    s += .44 * thump(t, 640 * pitch, 190, .020, .036)
    s += 1.25 * band(noise, 1100, 4200) * fade(t, .0004, .010)
    wet = band(noise, 260, 1500) * (.55 + .45 * np.sin(2 * np.pi * (38 + 7 * seed) * t + seed)) * np.exp(-((t - .045) / .030) ** 2)   # the squelch, just after the thump
    s += 1.35 * wet
    s += .30 * np.sin(2 * np.pi * np.cumsum(330 * pitch + 260 * np.exp(-((t - .05) / .02) ** 2)) / RATE) * np.exp(-((t - .05) / .022) ** 2)
    finish(s, f"hit_flesh{seed}", .54)


for n in (1, 2, 3):
    metal(n)
    flesh(n)
