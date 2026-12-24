# Makes the ink look's textures from random numbers, so there is nothing to license.
# noise.png tiles: red blots, green dry-brush streaks along V, blue grain, alpha paper fibre.
# splats.png is a 4 x 4 sheet of blots: the first two rows are snow clumps, the last two ink splats.
# bristles.png tiles: strokes along U, spread evenly over 0 to 1.
# The game's own brush marks are painted, and are laid out the same way: BoardSim/tools/paint_brushes.py.
# bristles.png tiles: strokes along U, spread evenly over 0..1. The game's own marks are painted: BoardSim/tools/paint_brushes.py.
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
rng = np.random.default_rng(5)
N = 512


def noise(fx, fy, power):
    """Tiling noise with most of its detail below fx, fy waves across the picture."""
    kx, ky = np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N)
    r = np.sqrt((kx / fx) ** 2 + (ky / fy) ** 2)
    f = np.fft.fft2(rng.normal(size=(N, N))) / (1 + r) ** power
    f[0, 0] = 0
    v = np.fft.ifft2(f).real
    return np.argsort(np.argsort(v.ravel())).reshape(N, N) / (N * N - 1)  # evenly spread over 0..1


fibre = np.maximum(noise(150, 6, 3), noise(6, 150, 3))
sheet = np.stack([noise(5, 5, 2.6), 0.65 * noise(70, 1.6, 3) + 0.35 * noise(220, 5, 3), noise(180, 180, 2), 0.5 * fibre + 0.5 * noise(24, 24, 2)], -1)
Image.fromarray((sheet * 255).astype(np.uint8), "RGBA").save(os.path.join(HERE, "noise.png"))

C = 128
y, x = np.mgrid[0:C, 0:C] / C * 2 - 1
atlas = np.zeros((4 * C, 4 * C))
for i in range(16):
    ink = i >= 8
    v = np.zeros((C, C))
    for _ in range(12 if ink else 16):  # a body of overlapping blobs
        a, d = rng.uniform(0, 6.28), rng.uniform(0, 0.28 if ink else 0.42)
        r = rng.uniform(0.12, 0.30)
        v += np.exp(-(((x - d * np.cos(a)) ** 2 + (y - d * np.sin(a)) ** 2) / r ** 2) * 1.6)
    for _ in range(14 if ink else 7):  # and droplets flung off it
        a, d = rng.uniform(0, 6.28), rng.uniform(0.45, 0.85)
        r = rng.uniform(0.02, 0.075)
        along = (x - d * np.cos(a)) * np.cos(a) + (y - d * np.sin(a)) * np.sin(a)
        across = -(x - d * np.cos(a)) * np.sin(a) + (y - d * np.sin(a)) * np.cos(a)
        v += 1.4 * np.exp(-((along / (r * (2.2 if ink else 1))) ** 2 + (across / r) ** 2))
    rough = noise(30, 30, 2.5)[:C, :C]
    v = np.clip((v * (0.75 + 0.5 * rough) - 0.35) * 2.2, 0, 1) * (np.hypot(x, y) < 0.97)
    atlas[i // 4 * C:(i // 4 + 1) * C, i % 4 * C:(i % 4 + 1) * C] = v
Image.fromarray((atlas * 255).astype(np.uint8), "L").save(os.path.join(HERE, "splats.png"))

Image.fromarray((noise(1.6, 70, 3).astype(float) * 255).astype(np.uint8), "L").save(os.path.join(HERE, "bristles.png"))
