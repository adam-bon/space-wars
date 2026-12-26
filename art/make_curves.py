"""Smooth outlines, shared by the scripts that draw the aliens and the queen."""
import numpy as np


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
