"""Turns scans of brush marks into the two pictures that the flying snow and the tracks are painted with.

  python paint_brushes.py <folder of painted marks> <folder for splats.png and bristles.png>

The scans are black ink on white, and are not in this repository. Look/make_textures.py makes plainer
stand-ins of the same layout. In both pictures a mark is not simply there or not: the darker a spot, the
longer its paint lasts, so a mark dries away from its thin ends inward (ClumpPaint in Look/spray.hlsl).
splats.png is 4 x 4 marks flying to the right: two rows of flecks, then two of splashes.
bristles.png tiles, with strokes along x. Its values are spread evenly over 0 to 1, so painting whatever
is above 1 - c covers exactly the share c of the snow.
"""
import os
import sys
import numpy as np
from PIL import Image
from scipy import ndimage

source, out = sys.argv[1:3]
rng = np.random.default_rng(3)
CELL = 256


def ink(name):
    return 1 - np.asarray(Image.open(os.path.join(source, name + ".png")).convert("L"), dtype=np.float32) / 255


def mark(name, x0, y0, x1, y1, alone=False):
    """One mark cut out of a sheet and fitted to a square. How long each spot lasts, 0 where it was never painted."""
    cut = ink(name)[y0:y1, x0:x1]
    if alone:  # without the edges of its neighbours
        parts, _ = ndimage.label(cut > 0.4)
        cut = cut * ndimage.binary_dilation(parts == np.argmax(np.bincount(parts.ravel())[1:]) + 1, iterations=3)
    painted = np.clip((cut - 0.35) / 0.3, 0, 1)
    thick = ndimage.distance_transform_edt(painted > 0.5)
    rough = ndimage.gaussian_filter(rng.normal(size=cut.shape), (2, 9))
    lasts = 0.30 + 0.45 * np.clip(thick / (0.09 * max(cut.shape)), 0, 1) ** 0.5 + 0.25 * np.clip(0.5 + rough / (4 * rough.std()), 0, 1)
    square = Image.fromarray(np.uint8(255 * painted * lasts)).resize((CELL - 16, CELL - 16), Image.LANCZOS)
    return np.pad(np.asarray(square), 8)


FLECKS = [("dabs", 140, 736, 392, 888), ("dabs", 456, 1032, 688, 1184), ("dabs", 1688, 1040, 1896, 1170), ("dabs", 1388, 1332, 1584, 1440),
          ("bursts-1", 1610, 1170, 1730, 1270, True), ("bursts-1", 2010, 1160, 2140, 1270, True), ("bursts-2", 1960, 1130, 2110, 1240, True), ("dabs", 1108, 1016, 1256, 1216)]
SPLASHES = [("bursts-1", 32, 100, 1140, 850), ("bursts-1", 1200, 148, 2310, 830), ("splashes-2", 12, 100, 1156, 564), ("bursts-2", 1160, 960, 2336, 1640),
            ("bursts-2", 1180, 80, 2336, 836), ("bursts-1", 1204, 930, 2300, 1640), ("bursts-1", 72, 990, 1180, 1620), ("splashes-1", 1244, 152, 2320, 552)]
rows = [np.hstack([mark(*spot) for spot in (FLECKS + SPLASHES)[k:k + 4]]) for k in range(0, 16, 4)]
Image.fromarray(np.vstack(rows)).save(os.path.join(out, "splats.png"))

# The inside of one long stroke, halved and joined to itself so that it tiles.
N = 1024
whole = ink("bristle-1")[120:1960, 330:1720]
whole = np.asarray(Image.fromarray(whole).resize((N + 256, N + 256), Image.LANCZOS))
for turn in range(2):  # mix the last strip into the first, then the same the other way up
    k = np.linspace(0, 1, 256)[:, None]
    whole = np.vstack([whole[:256] * k + whole[N:] * (1 - k), whole[256:N]]).T
whole = 0.55 * whole + 0.30 * ndimage.gaussian_filter(whole, (1.5, 14), mode="wrap") + 0.15 * ndimage.gaussian_filter(rng.random((N, N)), (0.8, 30), mode="wrap") * 8
even = np.argsort(np.argsort(whole.ravel())).reshape(N, N) / (N * N - 1)
Image.fromarray(np.uint8(255 * even)).resize((512, 512), Image.BOX).save(os.path.join(out, "bristles.png"))
