# Makes the board sounds from filtered noise and scattered grains. Everything is synthesised here,
# so there is no recording and no licence behind them. Loops are built on a circle, so they join up.
# Usage: python Sound/make_sounds.py   (needs numpy). Writes the .wav files beside this script.
import wave
from pathlib import Path
import numpy as np

RATE = 44100
here = Path(__file__).parent
rng = np.random.default_rng(7)


def shaped(n, curve):
    """Noise whose spectrum follows curve(hertz). It repeats every n samples without a seam."""
    f = np.fft.rfftfreq(n, 1 / RATE)
    s = np.fft.irfft(np.fft.rfft(rng.standard_normal(n)) * curve(np.maximum(f, 1)), n)
    return s / np.std(s)


def band(low, high, slope=2):
    """Passes low to high hertz, falling away on both sides."""
    return lambda f: 1 / np.sqrt((1 + (low / f) ** (2 * slope)) * (1 + (f / high) ** (2 * slope)))


def drift(n, hertz, depth):
    """A loudness that wanders about 1, no faster than hertz."""
    return np.exp(depth * shaped(n, lambda f: (f < hertz) * (f > 1.01)))


def sway(n, waves, depth):
    """Like drift, but slower: up to `waves` slow swells in the whole loop."""
    t = np.arange(n) / n
    x = sum(rng.standard_normal() * np.sin(2 * np.pi * (k * t + rng.uniform())) for k in range(1, waves + 1))
    return np.exp(depth * x / np.std(x))


def grains(n, per_second, seconds, low, high, spread=0.7, ring=1.0):
    """Crystals breaking: short bursts of noise at random times, a few loud and most quiet.
    Each has a note of its own, which in long bursts sounds like stones knocking. `ring` 0 leaves it out."""
    out = np.zeros(n)
    for _ in range(int(per_second * n / RATE)):
        k = int(RATE * seconds * rng.uniform(0.4, 1.6))
        t = np.arange(k) / RATE
        centre = np.exp(rng.uniform(np.log(low), np.log(high)))
        burst = ring * np.sin(2 * np.pi * centre * t + rng.uniform(0, 6.3)) + 0.8 * rng.standard_normal(k)
        burst *= np.exp(-5 * t / t[-1]) * np.minimum(1, t / 0.0004) * np.exp(spread * rng.standard_normal())
        out[(rng.integers(n) + np.arange(k)) % n] += burst
    return out / np.std(out)


def through(x, curve):
    f = np.maximum(np.fft.rfftfreq(len(x), 1 / RATE), 1)
    y = np.fft.irfft(np.fft.rfft(x) * curve(f), len(x))
    return y / np.std(y)


def save(name, x, rms, peak=0.89):
    """At an even loudness, with the few loudest grains rounded off instead of clipped."""
    x = x - x.mean()
    x = x / np.std(x) * rms
    x = peak * np.tanh(x / peak)
    with wave.open(str(here / f'{name}.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes((x * 32767).astype('<i2').tobytes())


def loops():
    n = 4 * RATE
    # A flat base over snow: a soft, even hiss.
    save('glide', shaped(n, band(350, 2600, 1)) * drift(n, 5, 0.12) + 0.25 * grains(n, 500, 0.004, 1500, 5000), 0.13)
    # A clean carve: a tight, steady tearing with some weight under it.
    save('hold', shaped(n, band(1300, 5200, 2)) * drift(n, 14, 0.12) + 0.5 * shaped(n, band(110, 280, 2)) + 0.5 * grains(n, 1400, 0.003, 2000, 6500), 0.15)
    # An edge dragged across: a loud, coarse rasp that jumps from ridge to ridge.
    ridges = drift(n, 55, 0.45)
    save('scrub', shaped(n, band(350, 3000, 1.5)) * ridges + 0.6 * grains(n, 500, 0.012, 400, 2500) + 0.35 * shaped(n, band(90, 260, 2)) * ridges, 0.19)
    # The edge letting go: airy snow that flutters as it breaks loose. No single crumb stands out.
    save('slipping', shaped(n, band(1100, 4500, 2)) * drift(n, 12, 0.55) + 0.5 * through(grains(n, 700, 0.012, 1800, 6000, 0.5, 0), band(1500, 6000)), 0.13)
    # The edge digging in too hard: a low growl of packed snow being crushed. It has to stay soft: with
    # pitched grains in it the warning sounded like rock chimes.
    growl = 1 + 0.8 * np.sin(2 * np.pi * 26 * np.arange(n) / RATE + 1.2 * shaped(n, lambda f: (f < 6) * (f > 0.2)))
    save('biting', shaped(n, band(130, 1300, 1.5)) * growl + 0.6 * through(grains(n, 260, 0.03, 180, 900, 0.5, 0), band(250, 2200)) * growl, 0.18)
    # Ice and metal: hollow scraping with a ring in it.
    ring = lambda f: 0.12 * band(500, 6000, 1)(f) + sum(a / np.sqrt(1 + ((f - c) / w) ** 2) for c, w, a in [(640, 25, 1), (1530, 40, 0.8), (2710, 60, 0.6), (4300, 90, 0.4)])
    save('hard', through(shaped(n, band(400, 6000, 1)) * drift(n, 40, 0.4), ring), 0.14)
    save('wind', shaped(n, band(160, 650, 1)) * drift(n, 2, 0.25), 0.14)


def hits():
    def t(s): return np.arange(int(s * RATE)) / RATE
    def thump(x, start, end, fade): return np.sin(2 * np.pi * np.cumsum(end + (start - end) * np.exp(-x / 0.03)) / RATE) * np.exp(-x / fade)
    x = t(0.6)  # the edge stops dead
    save('caught', 1.6 * thump(x, 190, 55, 0.09) + 0.7 * shaped(len(x), band(500, 4000)) * np.exp(-x / 0.035) + 0.35 * grains(len(x), 300, 0.02, 400, 2500) * np.exp(-x / 0.14), 0.16)
    x = t(0.5)  # both feet into the snow
    save('landed', 1.3 * thump(x, 110, 48, 0.08) + 0.6 * shaped(len(x), band(200, 1500)) * np.exp(-x / 0.07) * np.minimum(1, x / 0.006), 0.15)


def life():
    """What the small things beside the run sound like (core/Life.h). All of it is quiet."""
    def t(s): return np.arange(int(s * RATE)) / RATE
    x = t(1.1)  # a few small birds leaving at once
    wings = np.zeros(len(x))
    for _ in range(6):
        start, rate = rng.uniform(0, 0.28), rng.uniform(17, 23)
        y = np.maximum(0, x - start)
        beat = np.maximum(0, np.sin(2 * np.pi * rate * y)) ** 3
        wings += (x >= start) * beat * np.exp(-y / 0.24) * np.minimum(1, y / 0.02) * shaped(len(x), band(500, 2600, 1)) * rng.uniform(0.5, 1)
    save('flutter', wings, 0.07)
    x = t(0.55)  # a lump of snow into deep snow: hardly any thud, mostly crumbs
    soft = np.sin(2 * np.pi * np.cumsum(58 + 50 * np.exp(-x / 0.03)) / RATE) * np.exp(-x / 0.05)
    save('flump', 0.8 * soft + 0.7 * shaped(len(x), band(180, 1300, 1)) * np.exp(-x / 0.06) * np.minimum(1, x / 0.008) + 0.25 * grains(len(x), 160, 0.012, 900, 3500) * np.exp(-x / 0.13), 0.09)
    x = t(2.0)  # two clear whistled notes, the second lower, from across the valley
    song = np.zeros(len(x))
    for start, long_, pitch in [(0.05, 0.40, 3850), (0.55, 0.52, 3330)]:
        y = (x - start) / long_
        on = (y > 0) * (y < 1) * np.sin(np.pi * np.clip(y, 0, 1)) ** 0.6
        song += on * np.sin(2 * np.pi * np.cumsum(pitch * (1 - 0.012 * np.clip(y, 0, 1) + 0.003 * np.sin(2 * np.pi * 27 * x))) / RATE)
    far = np.zeros(len(x))  # the hills give a little of it back
    for wait, k in [(0, 1), (0.11, 0.20), (0.19, 0.13), (0.33, 0.09), (0.52, 0.05)]:
        n = int(wait * RATE)
        far[n:] += k * song[:len(x) - n]
    save('call', far, 0.05)


def blast():
    """Dynamite under snow (core/Blasts.h): a dull blow more than a crack, then clods coming down and the hills answering."""
    x = np.arange(int(3.6 * RATE)) / RATE
    blow = np.sin(2 * np.pi * np.cumsum(38 + 75 * np.exp(-x / 0.045)) / RATE) * np.exp(-x / 0.28) * np.minimum(1, x / 0.002)
    body = shaped(len(x), band(45, 420, 1)) * np.exp(-x / 0.20) * np.minimum(1, x / 0.003)
    crack = shaped(len(x), band(600, 3800, 1)) * np.exp(-x / 0.022)
    first = 1.5 * blow + 0.8 * body + 0.35 * crack
    hills = np.zeros(len(x))
    for wait, k, dull in [(0.34, 0.30, 500), (0.61, 0.24, 380), (0.95, 0.20, 300), (1.45, 0.13, 220)]:
        n = int(wait * RATE)
        hills[n:] += k * np.std(first) * through(first, band(30, dull, 1))[:len(x) - n]
    roll = 0.10 * shaped(len(x), band(35, 170, 1)) * np.exp(-x / 0.9) * np.minimum(1, x / 0.25)
    clods = 0.10 * grains(len(x), 90, 0.02, 160, 1500, ring=0.3) * np.clip((x - 0.45) / 0.5, 0, 1) * np.exp(-np.maximum(0, x - 1.0) / 0.55)
    save('blast', (first + hills + roll + clods) * np.minimum(1, (x[-1] - x) / 0.3), 0.13)


def snapped():
    """A trunk that folds (core/Snaps.h): fibres tearing and one dry crack, the crown rushing over, and a dead stop 0.3 s later with its snow coming down."""
    x = np.arange(int(1.9 * RATE)) / RATE
    def crack(at, low, high, fade):
        t = np.maximum(0, x - at)
        return (x >= at) * shaped(len(x), band(low, high, 1.5)) * np.exp(-t / fade)
    split = 1.5 * crack(0.012, 700, 5200, 0.010) + 1.0 * crack(0.030, 260, 1600, 0.035) + 0.6 * crack(0.055, 900, 4200, 0.008) + 0.7 * crack(0.085, 400, 2600, 0.014)
    groan = np.sin(2 * np.pi * np.cumsum(210 - 380 * np.clip(x, 0, 0.3)) / RATE) * np.sign(np.sin(2 * np.pi * 63 * x)) * np.clip(x / 0.03, 0, 1) * np.clip((0.31 - x) / 0.04, 0, 1)
    rush = shaped(len(x), band(500, 2600, 1)) * np.clip(x / 0.28, 0, 1) ** 3 * np.exp(-np.maximum(0, x - 0.30) / 0.03)
    stop = np.maximum(0, x - 0.30)
    blow = (x >= 0.30) * (np.sin(2 * np.pi * np.cumsum(46 + 60 * np.exp(-stop / 0.03)) / RATE) * np.exp(-stop / 0.12) * 1.6 + shaped(len(x), band(120, 900, 1)) * np.exp(-stop / 0.05))
    snow = 0.20 * shaped(len(x), band(900, 5000, 1)) * np.clip((x - 0.34) / 0.12, 0, 1) * np.exp(-np.maximum(0, x - 0.46) / 0.32)
    save('snapped', (split + 0.35 * groan + 0.5 * rush + blow + snow) * np.minimum(1, (x[-1] - x) / 0.2), 0.12)


def mountain():
    """The mountain around the ride (core/Ambience.h). All of it lies under the board's sounds."""
    def t(s): return np.arange(int(s * RATE)) / RATE
    def thump(x, start, end, fade): return np.sin(2 * np.pi * np.cumsum(end + (start - end) * np.exp(-x / 0.03)) / RATE) * np.exp(-x / fade)
    def far(x, echoes):
        """The hills give a little of it back, duller each time."""
        out = x.copy()
        for wait, k, dull in echoes:
            n = int(wait * RATE)
            out[n:] += k * through(x, band(20, dull, 1))[:len(x) - n] * np.std(x)
        return out

    n = 8 * RATE
    # Open ground: a low, round wind with a hollow note that wanders.
    hollow = shaped(n, lambda f: 1 / np.sqrt(1 + ((f - 330) / 28) ** 2)) * sway(n, 5, 0.5)
    save('breeze', shaped(n, band(90, 420, 1)) * sway(n, 7, 0.25) + 0.35 * hollow, 0.13)
    # The same wind through needles: a soft wash, no low end.
    save('pines', shaped(n, band(700, 3000, 1)) * sway(n, 6, 0.3) * drift(n, 7, 0.06), 0.10)
    # The lift: a motor far down the line, and the cable singing.
    n = 4 * RATE
    x = np.arange(n) / RATE
    hum = sum(a * np.sin(2 * np.pi * f * x + p) for f, a, p in [(60, 0.5, 0), (120, 1, 1), (180, 0.5, 2), (240, 0.4, 0.5), (360, 0.2, 1.5)])
    save('lift', hum * sway(n, 5, 0.12) + 0.5 * shaped(n, band(250, 700, 2)) * drift(n, 6, 0.2), 0.09)

    x = t(5.0)  # snow letting go on another mountain
    save('rumble', shaped(len(x), band(45, 160, 1.5)) * np.minimum(1, x / 1.1) ** 2 * np.exp(-np.maximum(0, x - 1.1) / 1.1) * drift(len(x), 7, 0.35) * np.clip((5 - x) / 0.5, 0, 1), 0.10)
    x = t(1.7)  # a trunk leaning in the wind: a slow stick and slip
    rate = 26 + 16 * np.sin(np.pi * x / 1.5) ** 2
    ticks = np.diff(np.floor(np.cumsum(rate) / RATE), prepend=0) * rng.uniform(0.5, 1, len(x))
    wood = lambda f: sum(a / np.sqrt(1 + ((f - c) / w) ** 2) for c, w, a in [(310, 22, 1), (640, 35, 0.7), (1130, 60, 0.35)])
    save('creak', far(through(ticks, wood) * np.sin(np.pi * np.clip(x / 1.5, 0, 1)) ** 1.5, [(0.13, 0.15, 900)]), 0.05)
    x = t(1.9)  # a woodpecker, a long way in
    peck, at, gap = np.zeros(len(x)), 0.05, 0.062
    for i in range(15):
        y = np.maximum(0, x - at)
        peck += (x >= at) * np.sin(np.pi * (i + 2) / 17) * np.exp(-y / 0.012) * (np.sin(2 * np.pi * 980 * y) + 0.6 * np.sin(2 * np.pi * 1610 * y))
        at += gap
        gap *= 0.97
    save('peck', far(peck, [(0.16, 0.22, 1500), (0.31, 0.12, 1100), (0.55, 0.06, 800)]), 0.045)
    x = t(7.0)  # one stroke of a bell down in the valley
    bell = sum(a * np.sin(2 * np.pi * 262 * r * x) * np.exp(-x / d) for r, a, d in [(0.5, 0.5, 2.6), (1, 1, 1.9), (1.19, 0.55, 1.5), (1.5, 0.35, 1.1), (2, 0.5, 0.9), (2.67, 0.15, 0.4)])
    save('bell', far(bell * np.minimum(1, x / 0.03) * np.clip((7 - x) / 0.6, 0, 1), [(0.4, 0.2, 600), (0.9, 0.12, 450)]), 0.06)
    x = t(0.7)  # a chair's grip over the wheels of a tower
    clack = np.zeros(len(x))
    for at in (0, 0.09, 0.19, 0.27):
        y = np.maximum(0, x - at)
        clack += (x >= at) * rng.uniform(0.6, 1) * np.exp(-y / 0.03) * (np.sin(2 * np.pi * 430 * y) + 0.5 * np.sin(2 * np.pi * 1170 * y) + 0.4 * shaped(len(x), band(500, 2500)))
    save('clack', far(clack, [(0.12, 0.15, 1200)]), 0.06)

    rng.uniform(-1, 1, 151)  # a sound that is gone took these; without them every sound below would change

    # Landings on deep snow and on something hard. Packed snow is 'landed'.
    x = t(0.7)
    save('puffed', 0.7 * thump(x, 80, 42, 0.07) + 0.9 * shaped(len(x), band(250, 2200, 1)) * np.exp(-x / 0.13) * np.minimum(1, x / 0.025), 0.12)
    x = t(0.5)
    save('clapped', 0.8 * thump(x, 210, 95, 0.05) + 0.7 * np.exp(-x / 0.05) * (np.sin(2 * np.pi * 710 * x) + 0.6 * np.sin(2 * np.pi * 1690 * x)) + 0.5 * shaped(len(x), band(900, 5000)) * np.exp(-x / 0.02), 0.14)

    # Falls. What the body does after the first moment differs, so these only cover that moment. Each starts as the body meets the snow.
    x = t(1.1)  # washed out: the edge lets go and the rider sits into it, more slide than hit
    y = np.maximum(0, x - 0.02)
    save('washed', 0.7 * shaped(len(x), band(900, 5000, 1)) * np.minimum(1, x / 0.05) * np.exp(-x / 0.22) + 0.9 * (x > 0.02) * thump(y, 95, 48, 0.09) + 0.5 * grains(len(x), 220, 0.015, 600, 3000) * np.exp(-x / 0.3), 0.12)
    x = t(1.2)  # over-edged: thrown up, and this is the ground coming back
    save('thrown', 0.6 * shaped(len(x), band(250, 1600)) * np.exp(-x / 0.05) + 1.3 * thump(x, 125, 50, 0.1) + 0.7 * shaped(len(x), band(200, 2400, 1)) * np.exp(-x / 0.12), 0.14)
    x = t(0.9)  # a caught edge: straight down, all at once
    save('slammed', 1.6 * thump(x, 160, 46, 0.12) + 1.0 * shaped(len(x), band(300, 3500, 1)) * np.exp(-x / 0.05) + 0.4 * grains(len(x), 260, 0.02, 400, 2500) * np.exp(-x / 0.25), 0.16)
    x = t(1.2)  # crumpled: the legs give, and the snow under them
    y = np.maximum(0, x - 0.13)
    save('crumpled', 1.2 * thump(x, 100, 40, 0.12) + 0.8 * (x > 0.13) * thump(y, 85, 40, 0.12) + 0.8 * grains(len(x), 140, 0.05, 160, 900) * np.exp(-x / 0.2), 0.15)


def moves():
    """Tracks, deep snow, a swung tail, and what a fallen rider does on the snow. All soft, with no note in any of it."""
    def t(s): return np.arange(int(s * RATE)) / RATE
    def thump(x, start, end, fade): return np.sin(2 * np.pi * np.cumsum(end + (start - end) * np.exp(-x / 0.03)) / RATE) * np.exp(-x / fade)
    def crumbs(n, per_second, seconds, low, high): return through(grains(n, per_second, seconds, low, high, 0.5, 0), band(low, high))
    def press(x, low, high, rise, fade): return shaped(len(x), band(low, high, 1)) * np.minimum(1, x / rise) * np.exp(-x / fade)
    n = 4 * RATE
    # A jacket sliding over snow: duller than any edge, and uneven.
    save('dragging', shaped(n, band(220, 1500, 1)) * drift(n, 9, 0.3) + 0.35 * crumbs(n, 260, 0.02, 400, 2200), 0.12)
    # Deep snow packing down: low, close and grainy.
    save('sinking', shaped(n, band(110, 800, 1)) * drift(n, 16, 0.3) + 0.55 * crumbs(n, 420, 0.016, 250, 1300), 0.12)
    # A tail skimming round: air and loose snow, with nothing dug in.
    save('sweeping', shaped(n, band(800, 3600, 1)) * drift(n, 10, 0.2) + 0.25 * shaped(n, band(250, 700, 1)), 0.11)
    x = t(0.35)  # the lip of a track under the board
    save('crossed', 0.8 * thump(x, 95, 52, 0.045) + 0.7 * press(x, 220, 1500, 0.006, 0.04) + 0.3 * crumbs(len(x), 300, 0.012, 500, 2500) * np.exp(-x / 0.06), 0.10)
    x = t(0.3)  # a glove
    save('patted', press(x, 260, 1500, 0.012, 0.045) + 0.45 * crumbs(len(x), 380, 0.012, 350, 1800) * np.minimum(1, x / 0.02) * np.exp(-x / 0.07), 0.08)
    x = t(0.4)  # a knee, heavier
    save('knelt', 0.7 * thump(x, 78, 44, 0.06) + 0.8 * press(x, 160, 900, 0.015, 0.07) + 0.4 * crumbs(len(x), 300, 0.018, 250, 1200) * np.minimum(1, x / 0.02) * np.exp(-x / 0.1), 0.09)
    x = t(0.45)  # the board, flat and light
    save('setdown', 0.7 * thump(x, 135, 72, 0.045) + 0.8 * press(x, 320, 2400, 0.004, 0.045) + 0.3 * crumbs(len(x), 320, 0.012, 500, 2600) * np.exp(-x / 0.1), 0.10)


def places():
    """What tells one place from another: snow off a branch, and other people on the hill (core/Ambience.h)."""
    def t(s): return np.arange(int(s * RATE)) / RATE
    def crumbs(n, per_second, seconds, low, high): return through(grains(n, per_second, seconds, low, high, 0.5, 0), band(low, high))
    n = 5 * RATE
    # Somebody else's board, a few metres off: a soft rush with a little scrape in it.
    save('passing', shaped(n, band(300, 2400, 1)) * drift(n, 6, 0.25) + 0.3 * crumbs(n, 300, 0.012, 700, 3500) * drift(n, 3, 0.4), 0.12)
    x = t(1.3)  # a handful of snow slides off a branch and patters down
    save('sift', shaped(len(x), band(1200, 5200, 1)) * np.minimum(1, x / 0.12) * np.exp(-x / 0.22) + 0.5 * crumbs(len(x), 160, 0.01, 900, 4000) * np.minimum(1, x / 0.3) ** 2 * np.exp(-np.maximum(0, x - 0.3) / 0.2), 0.05)
    x = t(1.1)  # somebody goes down: a soft thud and a slide
    thud = np.sin(2 * np.pi * np.cumsum(48 + 42 * np.exp(-x / 0.03)) / RATE) * np.exp(-x / 0.08)
    save('tumbled', 0.9 * thud + 0.8 * shaped(len(x), band(250, 1700, 1)) * np.minimum(1, x / 0.012) * np.exp(-x / 0.24) + 0.3 * crumbs(len(x), 220, 0.018, 400, 2200) * np.exp(-x / 0.3), 0.10)
    x = t(0.5)  # and somebody lands
    thud = np.sin(2 * np.pi * np.cumsum(52 + 45 * np.exp(-x / 0.03)) / RATE) * np.exp(-x / 0.06)
    save('thumped', thud + 0.6 * shaped(len(x), band(220, 1500, 1)) * np.minimum(1, x / 0.008) * np.exp(-x / 0.06), 0.09)


def speed():
    """The air at speed, above the low 'wind': it flutters past the ears, and stays under the edge's own sounds."""
    n = 6 * RATE
    save('rush', shaped(n, band(420, 1300, 1.5)) * drift(n, 9, 0.22) * sway(n, 5, 0.12), 0.12)


def cats():
    """Snowcats at work: three big diesels side by side, never quite in step, then their tracks and tillers close to."""
    n = 6 * RATE
    t = np.arange(n) / n
    beat = np.zeros(n)
    for turns, loud in [(83, 1), (85, 0.8), (88, 0.7)]:  # firing strokes a second. Whole numbers of them fit the loop
        strokes = 6 * turns
        at = strokes * t + 0.25 * sum(rng.standard_normal() * np.sin(2 * np.pi * (k * t + rng.uniform())) for k in range(1, 6)) + rng.uniform()
        uneven = rng.uniform(0.75, 1.1, 6)[np.floor(at).astype(int) % 6]  # six cylinders, each a little different
        beat += loud * uneven * np.exp(-5 * (at % 1)) * np.maximum(0.2, 1 + 0.35 * shaped(n, lambda f: f < 900))
    body = lambda f: band(60, 420, 1.5)(f) + 0.5 / np.sqrt(1 + ((f - 260) / 60) ** 2) + 0.25 / np.sqrt(1 + ((f - 560) / 120) ** 2)
    save('engine', through(beat, body) + 0.25 * shaped(n, band(120, 700, 1)) * drift(n, 6, 0.2), 0.14)
    # Steel bars pressing into the snow one after another, over the tiller grinding it small.
    bars = np.exp(1.1 * np.sin(2 * np.pi * 27 * t + 0.8 * np.sin(2 * np.pi * 2 * t)))
    save('treads', shaped(n, band(250, 1500, 1.5)) * bars + 0.7 * through(grains(n, 400, 0.02, 300, 2000, 0.5, 0), band(300, 2600)) * bars + 0.7 * shaped(n, band(500, 2600, 1.5)) * drift(n, 30, 0.3), 0.13)


def letters():
    """One letter of somebody speaking in a scene: a soft brush handle on paper, short enough to come fifteen times a second."""
    n = int(RATE * 0.07)
    y = np.arange(n) / RATE
    x = np.exp(-y / 0.014) * (np.sin(2 * np.pi * 340 * y) + 0.45 * np.sin(2 * np.pi * 690 * y) * np.exp(-y / 0.006)) + 0.25 * np.exp(-y / 0.004) * shaped(n, band(700, 3000))
    save('blip', x * np.minimum(1, y / 0.001) * np.minimum(1, (y[-1] - y) / 0.01), 0.09)


def quakes():
    """A mountain on the move: the blow as it lets go, and the ground shaking under it. Most of it is lower than small
    speakers reach, so both carry some grit an octave or two up, where those still hear it."""
    def t(s): return np.arange(int(s * RATE)) / RATE
    x = t(6.5)
    slide = 2 * np.pi * np.cumsum(41 + 45 * np.exp(-x / 0.2)) / RATE
    body = np.sin(slide) * np.exp(-x / 1.7) + 0.8 * np.sin(2 * slide + 0.4) * np.exp(-x / 1.3) + 0.6 * np.sin(3 * slide) * np.exp(-x / 0.9)
    brass = np.tanh(2.2 * body) * np.minimum(1, x / 0.012)
    crack = shaped(len(x), band(60, 420, 1.5)) * np.exp(-x / 0.16) * 0.5
    after = shaped(len(x), band(28, 120, 1.5)) * np.minimum(1, x / 0.3) * np.exp(-x / 1.9) * 0.4
    save('boom', (brass + crack + after) * np.clip((6.5 - x) / 1.2, 0, 1), 0.24)
    n = 9 * RATE
    deep = shaped(n, band(26, 62, 2)) * drift(n, 5, 0.35)
    stone = shaped(n, band(75, 210, 1.5)) * drift(n, 9, 0.6)
    falls = through(grains(n, 26, 0.09, 90, 420, 0.9, 0.2), band(80, 500, 1.5))
    save('quake', (deep + 0.6 * stone + 0.4 * falls) * sway(n, 6, 0.16), 0.2)


def hums():
    """Something small and warm that rings by itself: a low chord in glass, every note in two halves that beat against each other.
    Its middle lies where a board on snow is quiet, so it can be faint and still be heard."""
    n = 12 * RATE
    t = np.arange(n) / n
    x = np.zeros(n)
    for hertz, loud in ((146.8, 0.5), (220.2, 1.0), (293.7, 0.8), (440.3, 0.55), (554.4, 0.22), (880.7, 0.16), (1321.0, 0.05)):
        turns = round(hertz * 12)
        for part, more in enumerate((0, 3 + turns % 5)):  # whole turns in the loop, so it joins up
            swell = 1 + 0.35 * np.sin(2 * np.pi * ((1 + (turns + part) % 3) * t + rng.uniform()))
            x += loud * swell * np.sin(2 * np.pi * ((turns + more) * t + rng.uniform()))
    x += 0.10 * shaped(n, band(900, 2600, 2)) * sway(n, 5, 0.5) * np.std(x)  # a little breath
    save('hum', x, 0.13)


def solid():
    """Hard things: a crash into one, ice and metal under a flat board, and the steel edge cut into either."""
    def t(s): return np.arange(int(s * RATE)) / RATE
    def after(x, at): return np.maximum(0, x - at), x >= at
    def steel(x, notes, wide): return through(x, lambda f: sum(a / np.sqrt(1 + ((f - c) / (wide * c)) ** 2) for c, a in notes))
    # A body, then the board, into a trunk or a rock: one blunt blow with no note in it. What rings in a thing this heavy is gone at once.
    x = t(1.3)
    drop = np.sin(2 * np.pi * np.cumsum(44 + 95 * np.exp(-x / 0.022)) / RATE) * np.exp(-x / 0.13)
    blow = shaped(len(x), band(55, 330, 1.5)) * np.exp(-x / 0.075)
    wood = shaped(len(x), band(240, 1100, 1.5)) * np.exp(-x / 0.028)
    crack = shaped(len(x), band(1200, 6500, 1.5)) * np.exp(-x / 0.006)
    mix = 2.0 * drop + 1.1 * blow + 0.9 * wood + 0.8 * crack
    for at, loud, low, high, fade in [(0.021, 0.95, 500, 3200, 0.013), (0.064, 0.35, 300, 2200, 0.018), (0.150, 0.40, 90, 900, 0.050), (0.235, 0.16, 400, 2600, 0.014)]:  # the board, its binding, the rest of the rider
        y, on = after(x, at)
        mix += loud * on * shaped(len(x), band(low, high, 1.5)) * np.exp(-y / fade)
    mix = 2.4 * np.tanh(mix / 2.4)  # a blow this hard is more than the air takes cleanly
    y, on = after(x, 0.20)
    mix += 0.06 * on * (1 - np.exp(-y / 0.08)) * np.exp(-y / 0.28) * shaped(len(x), band(900, 4500, 1))  # snow shaken loose
    save('knocked', mix * np.minimum(1, (x[-1] - x) / 0.2), 0.27)

    n = 4 * RATE
    at = np.arange(n) / n
    # Deep snow parting: all breath and no grain, like a hand over velvet.
    save('swish', shaped(n, band(230, 1150, 1)) * sway(n, 7, 0.10) + 0.16 * shaped(n, band(1800, 5200, 1)) * sway(n, 9, 0.22), 0.13)
    # A flat base on ice: thin and glassy, with next to nothing under it.
    save('skim', shaped(n, band(1500, 6500, 1)) * drift(n, 6, 0.10) + 0.25 * steel(shaped(n, band(800, 9000, 1)), [(2900, 1), (4700, 0.7)], 0.05), 0.10)
    # The same edge, cut in: a blade dragged over ice, that catches and lets go too fast to count, and chips it.
    bite = drift(n, 110, 0.55)
    save('slice', shaped(n, band(2200, 9000, 2)) * bite + 0.7 * steel(shaped(n, band(1500, 11000, 1)), [(3150, 1), (4870, 0.8), (7300, 0.6)], 0.025) * bite + 0.35 * shaped(n, band(350, 1100, 2)) * bite
         + 0.5 * through(grains(n, 260, 0.004, 3000, 9000, 0.8, 0), band(2500, 10000)), 0.15)
    # Waxed steel: silk, and the hollow of the tube under it.
    save('waxed', shaped(n, band(260, 1500, 1)) * sway(n, 5, 0.08) + 0.45 * steel(shaped(n, band(100, 1500, 1)), [(187, 1), (415, 0.7), (760, 0.35)], 0.06) * sway(n, 6, 0.15) + 0.10 * shaped(n, band(2500, 6000, 1)), 0.12)
    # A knife on a honing steel: stroke after stroke, each one brightening toward its end.
    stroke = (6 * at) % 1
    swell = np.minimum(1, stroke / 0.10) * np.minimum(1, (1 - stroke) / 0.16)
    notes = [(2350, 0.7), (3890, 1), (5630, 0.9), (7810, 0.7), (10350, 0.4)]
    dark, bright = steel(shaped(n, band(1200, 12000, 1)), notes[:3], 0.006), steel(shaped(n, band(1200, 14000, 1)), notes[1:], 0.006)
    save('whet', (0.30 + 0.70 * swell) * (dark * (1 - stroke) + bright * stroke + 0.55 * shaped(n, band(3000, 10000, 1.5)) * drift(n, 60, 0.25)), 0.13)
    # And pressed too hard: the same steel, grinding.
    grit = drift(n, 75, 0.8)
    harsh = shaped(n, band(1300, 8500, 1.5)) * grit + 0.8 * steel(shaped(n, band(900, 9000, 1)), [(1730, 0.8), (2580, 1), (3470, 0.9), (5210, 0.7)], 0.012) * grit
    save('grind', np.tanh(1.3 * harsh / np.std(harsh)) + 0.35 * shaped(n, band(160, 600, 1.5)) * grit, 0.15)


def timed():
    """What tells a rider that it was timed well: soft, low, and gone again at once."""
    n = 4 * RATE
    # The bottom of a board on snow, for the moment that the weight comes back onto it. Some of it lies high enough for small speakers.
    save('weight', shaped(n, band(55, 170, 2)) + 0.4 * shaped(n, band(170, 420, 1.5)), 0.17)
    x = np.arange(int(0.5 * RATE)) / RATE  # an open hand on a down pillow
    soft = np.sin(2 * np.pi * np.cumsum(58 + 46 * np.exp(-x / 0.025)) / RATE) * np.exp(-x / 0.075) * np.minimum(1, x / 0.003)
    cloth = shaped(len(x), band(150, 850, 1.5)) * np.minimum(1, x / 0.003) * np.exp(-x / 0.035)
    air = shaped(len(x), band(700, 3200, 1)) * np.minimum(1, x / 0.018) * np.exp(-x / 0.075)
    save('plumped', (1.3 * soft + 0.9 * cloth + 0.22 * air) * np.minimum(1, (x[-1] - x) / 0.1), 0.12)


# Each set has its own beginning, so that adding a sound does not change the ones before it.
loops(); hits()
rng = np.random.default_rng(11)
life()
rng = np.random.default_rng(13)
mountain()
rng = np.random.default_rng(19)
moves()
rng = np.random.default_rng(23)
places()
rng = np.random.default_rng(29)
speed()
rng = np.random.default_rng(31)
cats()
rng = np.random.default_rng(37)
quakes()
rng = np.random.default_rng(37)
blast()
rng = np.random.default_rng(41)
letters()
rng = np.random.default_rng(43)
snapped()
rng = np.random.default_rng(47)
hums()
rng = np.random.default_rng(53)
solid()
rng = np.random.default_rng(59)
timed()
