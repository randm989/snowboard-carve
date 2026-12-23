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


def grains(n, per_second, seconds, low, high, spread=0.7):
    """Crystals breaking: short bursts of noise at random times, a few loud and most quiet."""
    out = np.zeros(n)
    for _ in range(int(per_second * n / RATE)):
        k = int(RATE * seconds * rng.uniform(0.4, 1.6))
        t = np.arange(k) / RATE
        centre = np.exp(rng.uniform(np.log(low), np.log(high)))
        burst = np.sin(2 * np.pi * centre * t + rng.uniform(0, 6.3)) + 0.8 * rng.standard_normal(k)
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
    # The edge letting go: thin and airy, breaking up into loose crumbs.
    save('slipping', 0.45 * shaped(n, band(3000, 9000, 2)) * drift(n, 9, 0.5) + grains(n, 60, 0.02, 1800, 6000, 1.0), 0.13)
    # The edge digging in too hard: a low growl of packed snow being crushed.
    growl = 1 + 0.8 * np.sin(2 * np.pi * 26 * np.arange(n) / RATE + 1.2 * shaped(n, lambda f: (f < 6) * (f > 0.2)))
    save('biting', shaped(n, band(110, 600, 2)) * growl + 0.5 * grains(n, 45, 0.045, 180, 900, 0.8), 0.22)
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
    x = t(1.4)  # a body rolling through it
    body = np.zeros(len(x))
    for at, size in [(0, 1), (0.26, 0.7), (0.47, 0.5), (0.8, 0.3)]:
        y = np.maximum(0, x - at)
        body += size * (x >= at) * (1.2 * thump(y, 120, 50, 0.07) + 0.8 * shaped(len(x), band(180, 2200, 1)) * np.exp(-y / 0.11) * np.minimum(1, y / 0.004))
    save('fell', body, 0.14)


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


# Each set has its own beginning, so that adding a sound does not change the ones before it.
loops(); hits()
rng = np.random.default_rng(11)
life()
