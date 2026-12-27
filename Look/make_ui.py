# Makes Look/ui.png and BoardSim/core/UiAtlas.h: every brush mark and letter the menus and HUD use.
# The picture is white all over; its alpha is how much ink there is. The marks are random numbers,
# so only the letters carry a licence.
#
#   python3 Look/make_ui.py [folder]
#
# `folder` is where the two .ttf files are, or where to put them. Any that are missing are fetched
# from npm and converted, which needs `pip install fonttools brotli`. With no folder it uses
# ink-ui-fonts in the system's temporary folder. The font files never go in the repository.
#
# Fonts, both under the SIL Open Font License 1.1 (see ui-fonts.txt):
#   Title  Zhi Mang Xing, The ZhiMangXing Project Authors
#   Body   East Sea Dokdo, YoonDesign Inc.
import io
import math
import os
import sys
import tarfile
import tempfile
import urllib.request
import zlib
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
SIZE, PAD, SS = 2048, 8, 3  # SS: marks are drawn this many times too big, then shrunk
FONTS = {  # face: npm package, version, weight, baked size, extra space between letters (ems), how much bigger it is drawn
    "Title": ("zhi-mang-xing", "5.3.1", 400, 112, 0.014, 1),
    "Body": ("east-sea-dokdo", "6.0.0", 400, 56, 0.004, 1.48),  # its letters are small for their size
}


# ---- noise and shapes ----

def smooth(a, b, v):
    t = np.clip((v - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(rng, h, w, long, high, power=2.2):
    """Noise spread evenly over 0..1, with features about `long` pixels wide and `high` tall."""
    H, W = h + min(h, int(high * 2) + 8), w + min(w, int(long * 2) + 8)  # so opposite edges don't match
    fy, fx = np.fft.fftfreq(H)[:, None], np.fft.rfftfreq(W)[None]
    f = np.fft.rfft2(rng.normal(size=(H, W))) / (1 + (fx * long * 2) ** 2 + (fy * high * 2) ** 2) ** (power / 2)
    f[0, 0] = 0
    v = np.fft.irfft2(f, (H, W))[:h, :w]
    return np.argsort(np.argsort(v.ravel())).reshape(h, w) / max(1, h * w - 1)


def wave(rng, n, long, power=2.2):
    """The same in one dimension, about -1..1."""
    return noise(rng, 1, n, long, 1, power)[0] * 2 - 1


def shrink(a, by=SS):
    h, w = a.shape[0] // by, a.shape[1] // by
    return a[:h * by, :w * by].reshape(h, by, w, by).mean((1, 3))


def blur(a, r):
    return np.asarray(Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(r))) / 255.0


def curve(points, n=24):
    """A smooth line through the points (Catmull-Rom)."""
    p = np.array(points, float)
    if len(p) == 2:
        return p[0] + (p[1] - p[0]) * np.linspace(0, 1, n)[:, None]
    p = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    out = []
    for i in range(1, len(p) - 2):
        t = np.linspace(0, 1, n, endpoint=False)[:, None]
        a, b, c, d = p[i - 1:i + 3]
        out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    return np.vstack(out + [p[-2:-1]])


def loop(cx, cy, rx, ry, start, turn, wobble=0.0, n=90):
    t = start + np.linspace(0, turn, n)
    k = 1 + wobble * np.sin(t * 2 + start) + wobble * 0.7 * np.sin(t * 3 + 1.3)
    return np.stack([cx + rx * k * np.sin(t), cy - ry * k * np.cos(t)], -1)


def brush(rng, h, w, path, wide, dry=0.0, rough=0.05, hair=1.6, ends=0.5):
    """Ink left by one pull of a brush, as an h x w picture at full detail (SS times bigger).
    wide: full width in pixels, a number or a function of 0..1 along the path; dry: how much paper
    the bristles miss, the same way; rough: edge raggedness; hair: bristle size; ends: how far the
    ink runs past each end, in half widths."""
    f = lambda v, s: v(s) if callable(v) else np.full_like(s, v)
    p = np.array(path, float) * SS
    H, W = h * SS, w * SS
    y, x = np.mgrid[0:H, 0:W].astype(np.float32) + 0.5
    best = np.full((H, W), 1e9, np.float32)
    along, across = np.zeros((H, W), np.float32), np.zeros((H, W), np.float32)
    seg = np.hypot(*(p[1:] - p[:-1]).T)
    gone = np.concatenate([[0], np.cumsum(seg)])
    total = gone[-1]
    for i, (a, b) in enumerate(zip(p[:-1], p[1:])):
        if seg[i] < 1e-6:
            continue
        d = (b - a) / seg[i]
        u = (x - a[0]) * d[0] + (y - a[1]) * d[1]
        v = -(x - a[0]) * d[1] + (y - a[1]) * d[0]
        lo, hi = (-1e9 if i == 0 else 0), (1e9 if i == len(seg) - 1 else seg[i])
        r = np.hypot(u - np.clip(u, 0, seg[i]), v)
        near = r < best
        best[near] = r[near]
        along[near], across[near] = (gone[i] + np.clip(u, lo, hi))[near], v[near]
    s = np.clip(along / total, 0, 1)
    half = np.maximum(f(wide, s) * SS / 2, 0.01)
    # Bristles run along the path, so their noise is made straight and looked up bent.
    big = float(half.max())
    margin = int(big * 1.6) + 4
    L, B = int(total) + 2 * margin, 2 * margin
    fine = noise(rng, B, L, 130 * SS, hair * SS)
    broad = noise(rng, B, L, 60 * SS, hair * 5 * SS)
    ui = np.clip(along + margin, 0, L - 1).astype(int)
    vi = np.clip(across / half * big + margin, 0, B - 1).astype(int)
    bristle = 0.62 * fine[vi, ui] + 0.38 * broad[vi, ui]
    grain = noise(rng, H, W, 1.6 * SS, 1.6 * SS)
    # Ragged edges: each side wanders on its own, and hairs run past the ends unevenly.
    sides = [wave(rng, L, 26 * SS) * 0.6 + wave(rng, L, 5 * SS) * 0.4 for _ in range(2)]
    edge = half * (1 + rough * np.where(across < 0, sides[0][ui], sides[1][ui])) + (grain - 0.5) * rough * half * 0.5
    over = np.maximum(-along, along - total)
    out = np.where(over > 0, np.abs(across), best)  # round a corner, not square past it
    reach = f(ends, s)
    tip = over / np.maximum(half, 1) - reach - (bristle - 0.5) * reach * 1.2
    round_ = np.sqrt(np.clip(1 - np.maximum(tip + 0.75, 0) ** 2, 0, 1))
    ink = smooth(-0.8, 0.8, edge * round_ - out) * smooth(0, 0.12, round_)
    miss = np.clip(f(dry, s), 0, 1)
    rim = np.abs(across) / half
    amount = (bristle * 0.86 + grain * 0.14) - miss * (0.86 + 0.25 * rim)
    ink = ink * np.where(miss > 0.001, smooth(-0.05, 0.05, amount), 1)
    return ink


def join(*marks):
    out = marks[0]
    for m in marks[1:]:
        out = 1 - (1 - out) * (1 - m)
    return out


def shape(h, w, polygon):
    im = Image.new("L", (w * SS, h * SS))
    ImageDraw.Draw(im).polygon([(x * SS, y * SS) for x, y in polygon], fill=255)
    return np.asarray(im) / 255.0


def ragged(rng, a, soft, amount, long=3):
    """Softens a shape and cuts it again along noise, the way ink stops unevenly in paper."""
    h, w = a.shape
    n = 0.6 * noise(rng, h, w, long * SS, long * SS) + 0.4 * noise(rng, h, w, long * 4 * SS, long * 4 * SS)
    return smooth(-0.09, 0.09, blur(a, soft * SS) - 0.5 + (n - 0.5) * amount)


# ---- the marks ----

def solid(rng):
    return np.ones((24, 24))


def stroke_full(rng):
    h, w = 64, 900
    wide = lambda s: 50 * (0.86 + 0.14 * smooth(0, 0.05, s)) * (1 - 0.10 * smooth(0.1, 0.75, s)) * (1 - 0.72 * smooth(0.80, 1, s) ** 1.5)
    dry = lambda s: 0.10 * smooth(0.3, 0.7, s) + 0.56 * smooth(0.74, 1, s) + 0.16 * (1 - smooth(0, 0.035, s))
    a = brush(rng, h, w, curve([(26, 33), (240, 31), (560, 32.5), (870, 30)]), wide, dry, 0.07, 1.3, 0.75)
    return shrink(a)


def dab(rng, path, thick, second):
    """A short pull of a loaded brush, for a name: solid where the letters go, bristles at the end, a few drops."""
    h, w = 96, 300
    wide = lambda s: thick * (0.72 + 0.28 * smooth(0, 0.12, s)) * (1 - 0.45 * smooth(0.72, 1, s))
    dry = lambda s: 0.22 * (1 - smooth(0, 0.06, s)) + 0.60 * smooth(0.70, 1, s)
    a = brush(rng, h, w, curve(path), wide, dry, 0.09, 2.4, 0.5)
    # A second, drier pull along one side.
    a = join(a, brush(rng, h, w, curve(second), 13, lambda s: 0.35 + 0.4 * smooth(0.5, 1, s), 0.12, 2.0, 0.4))
    im = Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    for _ in range(9):
        x, y = rng.uniform(20, w - 14), rng.choice([rng.uniform(5, 14), rng.uniform(h - 14, h - 5)])
        r = rng.uniform(0.8, 2.6)
        d.ellipse([(x - r * 1.3) * SS, (y - r) * SS, (x + r * 1.3) * SS, (y + r) * SS], fill=255)
    return shrink(np.asarray(im) / 255.0)


def dab_a(rng):
    return dab(rng, [(26, 54), (110, 46), (200, 45), (282, 36)], 58, [(60, 76), (150, 74), (262, 62)])


def dab_b(rng):
    return dab(rng, [(24, 42), (100, 50), (190, 51), (280, 58)], 56, [(44, 18), (140, 24), (250, 34)])


def dab_c(rng):
    return dab(rng, [(28, 50), (90, 43), (190, 47), (284, 45)], 60, [(90, 77), (190, 78), (290, 68)])


def stroke_dry(rng):
    h, w = 64, 900
    skip = wave(rng, 1001, 170)  # the brush presses and lifts
    dry = lambda s: 0.53 + 0.11 * skip[(s * 1000).astype(int)] + 0.20 * smooth(0.8, 1, s) - 0.16 * (1 - smooth(0, 0.08, s))
    return shrink(brush(rng, h, w, curve([(38, 32), (300, 33), (600, 31), (868, 32)]), lambda s: 54 * (1 - 0.35 * smooth(0.8, 1, s)), dry, 0.10, 1.25, 0.6))


def stroke_thin(rng):
    h, w = 32, 900
    ripple = wave(rng, 1001, 140)
    wide = lambda s: (11 + 5 * ripple[(s * 1000).astype(int)]) * (0.55 + 0.45 * smooth(0, 0.03, s)) * (1 - 0.8 * smooth(0.72, 1, s)) + 7 * np.exp(-(s / 0.018) ** 2)
    return shrink(brush(rng, h, w, curve([(14, 17), (260, 15), (560, 17), (886, 15.5)]), wide, lambda s: 0.34 * smooth(0.72, 1, s), 0.10, 1.2, 0.6))


def stroke_body(rng):
    h, w = 64, 400
    wide = lambda s: 52 * (1 - 0.56 * smooth(0, 1, s) - 0.10 * np.sin(s * math.pi)) * (0.90 + 0.10 * smooth(0, 0.08, s)) * (1 - 0.45 * smooth(0.95, 1, s))
    a = brush(rng, h, w, curve([(34, 32), (140, 33), (270, 31.5), (380, 32)]), wide, lambda s: 0.20 * smooth(0.25, 0.6, s) * (1 - smooth(0.72, 0.9, s)), 0.07, 1.4, lambda s: 0.75 - 0.35 * smooth(0.5, 1, s))
    return shrink(a)


def paper(rng, h, w, inset, tear):
    """A torn sheet: a solid middle, then a thin fibrous lip where the layers came apart."""
    H, W = h * SS, w * SS
    y, x = np.mgrid[0:H, 0:W].astype(np.float32) / SS
    side = lambda n: tear * (0.60 * wave(rng, n, 60 * SS, 2.6) + 0.28 * wave(rng, n, 11 * SS) + 0.20 * wave(rng, n, 2.2 * SS))
    top, bottom, left, right = side(W), side(W), side(H), side(H)
    dx = np.minimum(x - inset - left[:, None], w - inset - right[:, None] - x)
    dy = np.minimum(y - inset - top[None], h - inset - bottom[None] - y)
    r = 5.0  # corners are worn round
    d = np.where((dx < r) & (dy < r), r - np.hypot(r - np.minimum(dx, r), r - np.minimum(dy, r)), np.minimum(dx, dy))
    grain = noise(rng, H, W, 1.5 * SS, 1.5 * SS)
    lip_wide = 1.2 + 4.2 * noise(rng, H, W, 34 * SS, 34 * SS) ** 2
    body = smooth(-0.35, 0.35, d + (grain - 0.5) * 1.3)
    lip = 0.52 * smooth(-0.5, 0.5, d + lip_wide + (grain - 0.5) * 2.2)
    # Loose fibres sticking out past the lip.
    im = Image.new("L", (W, H))
    draw = ImageDraw.Draw(im)
    for _ in range(int((w + h) * 0.22)):
        t, L = rng.uniform(0, 2 * (w + h)), rng.uniform(2.5, 6)
        if t < 2 * w:
            i = t % w
            px, py, out = i, (inset + top[int(i * SS)]) if t < w else (h - inset - bottom[int(i * SS)]), (-math.pi / 2 if t < w else math.pi / 2)
        else:
            i = (t - 2 * w) % h
            px, py, out = (inset + left[int(i * SS)]) if t < 2 * w + h else (w - inset - right[int(i * SS)]), i, (math.pi if t < 2 * w + h else 0)
        if (min(px, w - px) < inset + r and min(py, h - py) < inset + r):
            continue
        a, bend = out + rng.normal(0, 0.75), rng.normal(0, 0.16)
        pts = []
        for k in range(7):
            pts.append((px * SS, py * SS))
            px, py, a = px + math.cos(a) * L / 6, py + math.sin(a) * L / 6, a + bend
        draw.line(pts, fill=int(rng.uniform(50, 120)), width=2)
    return shrink(np.maximum(np.maximum(body, lip), np.asarray(im) / 255.0))


def panel(rng):
    return paper(rng, 420, 900, 11, 4.5)


def strip(rng):
    return paper(rng, 110, 900, 10, 3.6)


def drops(rng, h, w, cx, cy, count, near, far, small, large):
    y, x = np.mgrid[0:h * SS, 0:w * SS].astype(np.float32) / SS
    v = np.zeros((h * SS, w * SS), np.float32)
    for _ in range(count):
        a, d = rng.uniform(0, 2 * math.pi), near + (far - near) * rng.uniform() ** 1.3
        r = small + (large - small) * rng.uniform() ** 2.5
        u = (x - cx) * math.cos(a) + (y - cy) * math.sin(a) - d
        s = -(x - cx) * math.sin(a) + (y - cy) * math.cos(a)
        long = r * rng.uniform(1.0, 2.0)
        v = np.maximum(v, smooth(-0.5, 0.5, (1 - np.hypot(np.where(u < 0, u / long, u / r), s / r)) * r))
    return v


def blot(rng):
    n = 200
    y, x = np.mgrid[0:n * SS, 0:n * SS].astype(np.float32) / SS - n / 2
    a, r = np.arctan2(y, x), np.hypot(x, y)
    reach = 48 + 6 * np.sin(a * 2 + 1) + 4 * np.sin(a * 3 + 4) + 2 * np.sin(a * 7)
    for _ in range(17):  # spikes flung out of the body, each a thin neck
        at, long, thin = rng.uniform(-math.pi, math.pi), 3 + 30 * rng.uniform() ** 2.6, rng.uniform(0.04, 0.16)
        turn = np.angle(np.exp(1j * (a - at)))
        reach = np.maximum(reach, 44 + long * np.exp(-(turn / thin) ** 2) + 3 * np.exp(-(turn / (thin * 3)) ** 2))
    body = smooth(-1.2, 1.2, reach - r + (noise(rng, n * SS, n * SS, 3 * SS, 3 * SS) - 0.5) * 5)
    return shrink(join(ragged(rng, join(body, drops(rng, n, n, n / 2, n / 2, 20, 54, 84, 2.0, 7)), 0.7, 0.35, 2), drops(rng, n, n, n / 2, n / 2, 34, 56, 94, 0.6, 2.0)))


def dot(rng):
    n = 64
    y, x = np.mgrid[0:n * SS, 0:n * SS].astype(np.float32) / SS - n / 2
    a = np.arctan2(y, x)
    r = 25 + 0.9 * np.sin(2 * a + 0.6) + 0.6 * np.sin(3 * a + 2) + 0.4 * np.sin(5 * a)
    return shrink(smooth(-0.8, 0.8, r - np.hypot(x, y) + (noise(rng, n * SS, n * SS, 2.5 * SS, 2.5 * SS) - 0.5) * 0.9))


def seal(rng):
    n = 260
    H = n * SS
    y, x = np.mgrid[0:H, 0:H].astype(np.float32) / SS - n / 2
    # A square cut by hand: each side leans a little and the corners are knocked off unevenly.
    x2, y2 = x + 0.012 * y + 1.5 * np.sin(y / 37), y - 0.010 * x + 1.4 * np.sin(x / 31 + 1)
    half, k = 119, 13
    d = half - (np.abs(x2) ** k + np.abs(y2) ** k) ** (1 / k)
    chip = noise(rng, H, H, 9 * SS, 9 * SS)
    big = noise(rng, H, H, 30 * SS, 30 * SS)
    fine = noise(rng, H, H, 1.5 * SS, 1.5 * SS)
    a = smooth(-0.8, 0.8, d - 9 * smooth(0.74, 1, chip) - 6 * smooth(0.72, 1, big) + (fine - 0.5) * 2.2)
    # Where the stone did not press: specks, thick near the rim and nearly none in the middle.
    worn = -0.03 + 0.17 * np.exp(-np.maximum(d, 0) / 11) + 0.13 * smooth(0.8, 1, big)
    speck = 0.45 * fine + 0.55 * noise(rng, H, H, 5 * SS, 5 * SS)
    a = a * smooth(worn + 0.035, worn + 0.09, speck)
    for _ in range(4):  # hairline cracks running in from the edge
        s = rng.uniform(-90, 90)
        side = rng.integers(4)
        p = np.array([[s, -118], [118, s], [s, 118], [-118, s]][side], float)
        inn = np.array([[0, 1], [-1, 0], [0, -1], [1, 0]][side], float)
        pts = [p + n / 2]
        for _ in range(4):
            p = p + inn * rng.uniform(4, 9) + inn[::-1] * rng.normal(0, 4)
            pts.append(p + n / 2)
        a = a * (1 - brush(rng, n, n, curve(pts, 6), lambda t: 2.0 * (1 - t) + 0.4, 0, 0.3))
    return shrink(a)


def ring(rng):
    n = 260
    path = loop(130, 131, 100, 98, math.radians(208), math.radians(326), 0.012, 150)
    k = np.linspace(0, 1, len(path))[:, None]
    path = (path - 130) * (1 + 0.035 * k) + 130  # it opens slightly as it goes round
    wide = lambda s: 13 + 18 * np.exp(-((s - 0.06) / 0.13) ** 2) + 9 * np.exp(-((s - 0.52) / 0.2) ** 2) - 5 * smooth(0.75, 1, s)
    dry = lambda s: 0.08 + 0.28 * smooth(0.36, 0.75, s) + 0.34 * smooth(0.72, 1, s) - 0.08 * (1 - smooth(0, 0.2, s))
    return shrink(join(brush(rng, n, n, path, wide, dry, 0.10, 0.9, 0.6), drops(rng, n, n, 60, 214, 5, 14, 34, 0.7, 2.0)))


def bleed(rng):
    h, w = 512, 160
    H, W = h * SS, w * SS
    y, x = np.mgrid[0:H, 0:W].astype(np.float32) / SS
    # The ink's front bulges out in the middle and comes to nothing at both ends.
    ends = smooth(0, 200, y) * smooth(0, 200, h - y)
    feather = noise(rng, H, W, 16 * SS, 1.5 * SS)  # hairs of ink running along the fibres
    grain = noise(rng, H, W, 1.4 * SS, 1.4 * SS)
    clear = np.ones((H, W))
    for reach, dark, size in ((132, 0.20, 46), (104, 0.30, 34), (78, 0.42, 27), (52, 0.62, 22), (30, 0.80, 17)):
        # One wash over another, each going less far and darker, each with its own edge.
        front = noise(rng, H, W, size * 2.2 * SS, size * SS, 2.4)
        lobes = noise(rng, H, W, size * SS, size * 0.36 * SS, 2.0)
        d = reach * (0.04 + 0.96 * ends) * (0.18 + 0.72 * front + 0.24 * lobes) - x + (feather - 0.5) * (5 + 0.10 * reach) + (grain - 0.5) * 2.5
        pool = 0.72 + 0.28 * noise(rng, H, W, 30 * SS, 30 * SS)
        tide = 0.35 * np.exp(-(np.maximum(d, 0) / 2.2) ** 2)  # it dries darkest along its edge
        clear *= 1 - np.clip(dark * (pool + tide), 0, 1) * smooth(-0.8, 1.6 + reach * 0.03, d)
    near = (1 - smooth(0, 22, x + (feather - 0.5) * 8)) * smooth(0, 150, y) * smooth(0, 150, h - y)
    a = 1 - clear * (1 - near)
    return shrink(a * (1 - smooth(95, 158, x)) * smooth(0, 90, y) * smooth(0, 90, h - y))


def shade(rng):
    y = (np.arange(256) + 0.5) / 256
    return np.repeat(((1 - y) ** 2 * (1 + 2 * y))[:, None], 64, 1)


# ---- keys and buttons: heavy enough to read at a quarter of this size ----

LINE = 7.5


def box(rng, h, w, inset=9, corner=20):
    x0, y0, x1, y1 = inset, inset, w - inset, h - inset
    pts, c = [], corner
    for cx, cy, a in ((x1 - c, y0 + c, 0), (x1 - c, y1 - c, 90), (x0 + c, y1 - c, 180), (x0 + c, y0 + c, 270)):
        for t in np.radians(a + np.linspace(0, 90, 9)):
            pts.append((cx + c * math.sin(t), cy - c * math.cos(t)))
    start = (x0 + (x1 - x0) * 0.30, y0 + 0.6)
    pts = np.array([start] + pts + [(x0 + c, y0 + 0.4), (start[0] + 6, y0 - 0.4)])
    pts = np.vstack([curve([a, b], max(2, int(np.hypot(*(b - a)) / 6)))[:-1] if np.hypot(*(b - a)) > 6 else [a] for a, b in zip(pts[:-1], pts[1:])] + [pts[-1:]])
    pts = pts + np.stack([wave(rng, len(pts), 14), wave(rng, len(pts), 14)], -1) * 0.8
    return brush(rng, h, w, pts, lambda s: LINE * (1.12 - 0.34 * s), lambda s: 0.24 * smooth(0.8, 1, s), 0.12, 1.0)


def button(rng, *inside):
    ring_ = brush(rng, 96, 96, loop(48, 48, 39, 39, math.radians(rng.uniform(200, 240)), math.radians(366), 0.010), lambda s: LINE * (1.12 - 0.36 * s), lambda s: 0.24 * smooth(0.8, 1, s), 0.12, 1.0)
    return shrink(join(ring_, *inside))


def mark(rng, points, wide=8.5, h=96, w=96, dry=0.0, n=16):
    return brush(rng, h, w, curve(points, n), lambda s: wide * (1.10 - 0.28 * s), dry, 0.12, 1.0)


def key_cap(rng):
    return shrink(box(rng, 96, 96))


def key_wide(rng):
    return shrink(box(rng, 96, 200))


def pad_cross(rng):
    return button(rng, mark(rng, [(32, 32), (49, 48.5), (65, 65)]), mark(rng, [(65, 31), (48, 48), (31, 65)]))


def pad_circle(rng):
    return button(rng, brush(rng, 96, 96, loop(48, 48, 18, 18, 3.6, 6.5, 0.015), 8, 0, 0.12, 1.0))


def pad_square(rng):
    return button(rng, mark(rng, [(33, 32), (33, 63)], 8), mark(rng, [(33, 33), (63.5, 32)], 8), mark(rng, [(63, 32), (63.5, 63)], 8), mark(rng, [(33, 63), (64, 63.5)], 8))


def pad_triangle(rng):
    return button(rng, mark(rng, [(48, 27), (28, 60.5)], 8), mark(rng, [(48, 27), (68, 60)], 8), mark(rng, [(28, 60), (68.5, 60)], 8))


def letters(h, w, words, size, x, y):
    f = ImageFont.truetype(font_path("Body"), round(size * FONTS["Body"][5] * SS))
    im = Image.new("L", (w * SS, h * SS))
    ImageDraw.Draw(im).text((x * SS, y * SS), words, 255, f, anchor="ms", stroke_width=SS // 2, stroke_fill=255)
    return np.asarray(im) / 255.0


def trigger(rng, words, flip):
    # A trigger seen from the front: flat foot, tall shoulder on the outside.
    pts = [(14, 84), (10.5, 56), (15, 30), (34, 13), (62, 9.5), (90, 13), (106, 27), (109, 54), (106, 84)]
    pts = [(120 - x, y) for x, y in pts] if flip else pts
    side = brush(rng, 96, 120, curve(pts, 14), lambda s: LINE * (1.12 - 0.25 * s), 0, 0.12, 1.0)
    foot = brush(rng, 96, 120, curve([(14, 84), (60, 86), (106, 84)], 14), LINE, 0, 0.12, 1.0)
    return shrink(join(side, foot, letters(96, 120, words, 46, 60, 65)))


def pad_l2(rng):
    return trigger(rng, "L2", False)


def pad_r2(rng):
    return trigger(rng, "R2", True)


def stick(rng, word):
    return button(rng, brush(rng, 96, 96, loop(48, 48, 24.5, 24.5, 0.6, 6.4, 0.012), 4.5, 0, 0.14, 1.0), letters(96, 96, word, 34, 48, 60))


def pad_stick_l(rng):
    return stick(rng, "L")


def pad_stick_r(rng):
    return stick(rng, "R")


def pad_dpad(rng):
    a, b = 10, 33
    c = [(b, a), (96 - b, a), (96 - b, b), (96 - a, b), (96 - a, 96 - b), (96 - b, 96 - b), (96 - b, 96 - a), (b, 96 - a), (b, 96 - b), (a, 96 - b), (a, b), (b, b), (b, a)]
    return shrink(join(*[mark(rng, [p, q], LINE, n=6) for p, q in zip(c[:-1], c[1:])]))


def pad_options(rng):
    y0, y1, r = 21, 75, 26
    t = np.radians(np.linspace(0, 180, 16))
    right = np.stack([96 - 8 - r + r * np.sin(t), 48 - 27 * np.cos(t)], -1)
    left = np.stack([8 + r - r * np.sin(t), 48 + 27 * np.cos(t)], -1)
    pill = brush(rng, 96, 96, np.vstack([[(40, y0)], right, left, [(44, y0)]]), lambda s: LINE * (1.1 - 0.3 * s), 0, 0.12, 1.0)
    return shrink(join(pill, *[mark(rng, [(32, y), (64, y + 0.6)], 6.2) for y in (36, 48.5, 61)]))


def arrow(rng):
    wide = lambda s: 6 + 7 * np.sin(np.clip(s * 1.05, 0, 1) * math.pi) ** 0.8
    return shrink(brush(rng, 64, 64, np.vstack([curve([(20, 10), (32, 20), (44, 31.5)]), curve([(44, 32.5), (32, 44), (19, 55)])]), wide, lambda s: 0.36 * smooth(0.75, 1, s), 0.12, 1.0))


def tick(rng):
    wide = lambda s: 6 + 9 * smooth(0, 0.25, s) - 9.5 * smooth(0.36, 1, s)
    return shrink(brush(rng, 96, 96, np.vstack([curve([(13, 50), (25, 60), (36, 75)]), curve([(36.5, 75), (53, 45), (84, 13)])]), wide, lambda s: 0.44 * smooth(0.6, 1, s), 0.09, 1.0, 0.4))


def tree(rng):
    h, w = 96, 64
    marks = [brush(rng, h, w, curve([(32, 4), (31.5, 45), (32.5, 92)]), lambda s: 1.6 + 3.0 * s, 0, 0.2, 1.0)]
    y = 11.0
    while y < 82:
        t = (y - 8) / 76
        for side in (-1, 1):
            reach = (3 + 23 * t ** 0.85) * rng.uniform(0.72, 1.12)
            fall = 2.5 + 6 * t + rng.uniform(-1, 2)
            marks.append(brush(rng, h, w, curve([(32, y), (32 + side * reach * 0.55, y + fall * 0.35), (32 + side * reach, y + fall)], 8), lambda s, k=2.6 + 3.4 * t: k * (1.25 - 0.95 * s), lambda s: 0.25 * smooth(0.5, 1, s), 0.25, 0.8, 0.4))
        y += 4.6 + 1.6 * t
    return shrink(join(*marks))


def rider(rng):
    h, w = 160, 128
    b = lambda pts, wide, dry=0.0: brush(rng, h, w, curve(pts, 12), wide, dry, 0.05, 1.1, lambda s: 0.6 + 0 * s)
    oval = lambda cx, cy, rx, ry: shape(h, w, loop(cx, cy, rx, ry, 0, 2 * math.pi, 0.02))
    marks = [
        oval(80, 9, 5, 4.6),                                                      # bobble
        oval(76.5, 23, 9.6, 11.5),                                                # hat
        b([(73, 41), (66, 58), (57, 76)], lambda s: 23 + 9 * np.sin(s * 2.9)),    # back, tipped into the turn
        b([(78, 45), (92, 53), (99, 66)], lambda s: 12 - 3 * s),                  # arms, low and wide
        b([(99, 66), (108, 71)], lambda s: 8 - 1.5 * s),
        b([(64, 45), (44, 50), (28, 62)], lambda s: 12 - 3 * s),
        b([(28, 62), (19, 67)], lambda s: 8 - 1.5 * s),
        b([(60, 80), (80, 94), (87, 104)], lambda s: 20 - 5 * s),                 # legs, knees bent
        b([(87, 104), (83, 118), (86, 130)], lambda s: 14 - 3 * s),
        b([(54, 80), (42, 98), (39, 108)], lambda s: 20 - 5 * s),
        b([(39, 108), (43, 122), (40, 138)], lambda s: 14 - 3 * s),
        b([(83, 132), (92, 131)], 10), b([(37, 141), (46, 140)], 10),             # boots
        b([(8, 146), (20, 148.5), (64, 142), (106, 133), (119, 126)], lambda s: 4 + 3 * np.sin(s * math.pi)),  # board
    ]
    a = ragged(rng, join(*marks), 0.5, 0.25, 2)
    gaps = [b([(63, 35), (74, 36.5), (86, 34)], 2.2), b([(44, 71), (57, 82), (70, 80)], 1.8)]  # paper left at the collar and hem
    return shrink(a * (1 - join(*gaps)))


# name, maker, which edges run off the screen (their ink carries on into the gap round them)
SPRITES = [
    ("Solid", solid, "inset"), ("StrokeFull", stroke_full, ""), ("StrokeDry", stroke_dry, ""), ("StrokeThin", stroke_thin, ""),
    ("StrokeBody", stroke_body, ""), ("DabA", dab_a, ""), ("DabB", dab_b, ""), ("DabC", dab_c, ""), ("Panel", panel, ""), ("Strip", strip, ""), ("Blot", blot, ""), ("Dot", dot, ""), ("Seal", seal, ""),
    ("Ring", ring, ""), ("Bleed", bleed, "l"), ("Shade", shade, "tlr"), ("KeyCap", key_cap, ""), ("KeyWide", key_wide, ""),
    ("PadCross", pad_cross, ""), ("PadCircle", pad_circle, ""), ("PadSquare", pad_square, ""), ("PadTriangle", pad_triangle, ""),
    ("PadL2", pad_l2, ""), ("PadR2", pad_r2, ""), ("PadStickL", pad_stick_l, ""), ("PadStickR", pad_stick_r, ""), ("PadDpad", pad_dpad, ""),
    ("PadOptions", pad_options, ""), ("Arrow", arrow, ""), ("Tick", tick, ""), ("Tree", tree, ""), ("Rider", rider, ""),
]


# ---- letters ----

def font_folder():
    return sys.argv[1] if len(sys.argv) > 1 else os.path.join(tempfile.gettempdir(), "ink-ui-fonts")


def font_path(face):
    name, version, weight = FONTS[face][:3]
    file = f"{name}-latin-{weight}-normal"
    path = os.path.join(font_folder(), file + ".ttf")
    if not os.path.exists(path):
        from fontTools.ttLib import TTFont
        url = f"https://registry.npmjs.org/@fontsource/{name}/-/{name}-{version}.tgz"
        print("fetching", url)
        os.makedirs(font_folder(), exist_ok=True)
        with tarfile.open(fileobj=io.BytesIO(urllib.request.urlopen(url).read())) as tar:
            font = TTFont(io.BytesIO(tar.extractfile(f"package/files/{file}.woff2").read()))
        font.flavor = None
        font.save(path)
    return path


def glyphs(face):
    """Each letter as (picture, left, top, advance), cropped to its ink."""
    size, space, bigger = FONTS[face][3:]
    k = 4
    font = ImageFont.truetype(font_path(face), round(size * bigger * k))
    # East Sea Dokdo's small w is nearly as tall as its big one, so "down" would read as "doWn".
    small = font.font_variant(size=round(size * bigger * k * 0.76)) if face == "Body" else font
    rng = np.random.default_rng(11)
    out = []
    for c in range(32, 127):
        pen = small if chr(c) == "w" else font
        advance = pen.getlength(chr(c)) / k + space * size
        m = 6  # room round the letter, in final pixels
        l, t, r, b = pen.getbbox(chr(c), anchor="ls")
        if r <= l or b <= t:
            out.append((None, 0, 0, advance))
            continue
        x0, y0 = math.floor(l / k) - m, math.floor(t / k) - m
        w, h = math.ceil(r / k) + m - x0, math.ceil(b / k) + m - y0
        im = Image.new("L", (w * k, h * k))
        ImageDraw.Draw(im).text((-x0 * k, -y0 * k), chr(c), 255, pen, anchor="ls")
        a = np.asarray(im) / 255.0
        if face == "Title":  # the ink stops a little unevenly in the paper
            n = 0.55 * noise(rng, h * k, w * k, 2.2 * k, 2.2 * k) + 0.45 * noise(rng, h * k, w * k, 7 * k, 7 * k)
            a = smooth(-0.10, 0.10, blur(a, 0.9 * k) - 0.48 + (n - 0.5) * 0.24)
        a = shrink(a, k)
        ys, xs = np.where(a > 0.004)
        # One clear pixel all round, so an enlarged letter has soft edges.
        ya, yb, xa, xb = max(0, ys.min() - 1), ys.max() + 2, max(0, xs.min() - 1), xs.max() + 2
        out.append((a[ya:yb, xa:xb], x0 + xa, -(y0 + ya), advance))
    return out


# ---- the sheet ----

def main():
    items, faces = [], {}
    for name, make, edges in SPRITES:
        items.append((name, make(np.random.default_rng(zlib.crc32(name.encode()))), edges))
    for face in FONTS:
        faces[face] = glyphs(face)
        items += [((face, i), g[0], "") for i, g in enumerate(faces[face]) if g[0] is not None]
    sheet, spots = np.zeros((SIZE, SIZE)), {}
    x = y = PAD
    row = 0
    for name, a, edges in sorted(items, key=lambda i: (-i[1].shape[0], -i[1].shape[1])):
        h, w = a.shape
        if x + w + PAD > SIZE:
            x, y, row = PAD, y + row + PAD, 0
        if y + h + PAD > SIZE:
            sys.exit("The sheet is full.")
        sheet[y:y + h, x:x + w] = a
        half = PAD // 2
        if "l" in edges:
            sheet[y:y + h, x - half:x] = a[:, :1]
        if "r" in edges:
            sheet[y:y + h, x + w:x + w + half] = a[:, -1:]
        if "t" in edges:
            sheet[y - half:y, x - half:x + w + half] = sheet[y, x - half:x + w + half]
        spots[name] = (x + 8, y + 8, w - 16, h - 16) if edges == "inset" else (x, y, w, h)
        x, row = x + w + PAD, max(row, h)
    print("sheet used to row", y + row, "of", SIZE)
    rgba = np.full((SIZE, SIZE, 4), 255, np.uint8)
    rgba[..., 3] = np.round(np.clip(sheet, 0, 1) * 255)
    Image.fromarray(rgba, "RGBA").save(os.path.join(HERE, "ui.png"), optimize=True)

    out = ["// Made by Look/make_ui.py along with Look/ui.png. Do not edit by hand.", "#pragma once", "", "namespace ui {", "",
           f"inline constexpr double atlasSize = {SIZE};", "",
           "// Pixels in the picture at the face's baked size. left: from the pen to the picture's left edge;",
           "// top: from the baseline up to its top edge.",
           "struct Glyph { short x, y, w, h; float left, top, advance; };",
           "enum Face { " + ", ".join(FONTS) + ", FaceCount };",
           "struct FaceInfo { float size; Glyph glyphs[95]; };  // printable ASCII, from the space on",
           "inline constexpr FaceInfo faces[FaceCount] = {"]
    for face in FONTS:
        out.append(f"    {{{FONTS[face][3]}.0f, {{  // {face}")
        for i, (_, left, top, advance) in enumerate(faces[face]):
            s = spots.get((face, i), (0, 0, 0, 0))
            shown = "backslash" if i == 60 else "space" if i == 0 else chr(i + 32)
            out.append(f"        {{{s[0]}, {s[1]}, {s[2]}, {s[3]}, {left}.0f, {top}.0f, {advance:.3f}f}},  // {shown}")
        out.append("    }},")
    out += ["};", "", "struct Rect { short x, y, w, h; };", "enum Sprite {"]
    out += [f"    {name}," for name, _, _ in SPRITES] + ["    SpriteCount", "};", "inline constexpr Rect sprites[SpriteCount] = {"]
    out += ["    {%d, %d, %d, %d},  // %s" % (*spots[name], name) for name, _, _ in SPRITES] + ["};", "", "}  // namespace ui", ""]
    with open(os.path.join(HERE, "..", "BoardSim", "core", "UiAtlas.h"), "w", newline="\n") as f:
        f.write("\n".join(out))


if __name__ == "__main__":
    main()
