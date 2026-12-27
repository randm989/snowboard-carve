"""A small synthesiser for the game's music: soft pads, plucked arpeggios, bass, lead, electric piano, drums.

Everything wraps round: a note, echo or filter that runs past the end of a track is heard at its start, so
every track loops without a seam. Nothing here is sampled, so the tracks carry no licence.
"""
import functools

import numpy as np
from scipy import fft, signal

SR = 44100
TAU = 2 * np.pi


def hz(midi):
    return 440.0 * 2 ** ((midi - 69) / 12)


def saw(freq, phase=0.0, square=False):
    """Band-limited enough: a saw or square with its corners rounded. freq is one value per sample."""
    step = freq / SR
    at = np.cumsum(step) + phase

    def ramp(p):
        p = p % 1.0
        out = 2 * p - 1
        low, high = p < step, p > 1 - step
        x = p[low] / step[low]
        out[low] -= 2 * x - x * x - 1
        x = (p[high] - 1) / step[high]
        out[high] -= x * x + 2 * x + 1
        return out

    return (ramp(at) - ramp(at + 0.5)) * 0.6 if square else ramp(at)


def shape(length, attack, release):
    """Up over attack, full, down over release; the release comes after the length."""
    total = int((length + release) * SR)
    t = np.arange(total) / SR
    up = np.clip(t / attack, 0, 1)
    down = np.clip((length + release - t) / release, 0, 1)
    return (np.sin(up * np.pi / 2) * down ** 2).astype(np.float32)


@functools.lru_cache(None)
def pluck(midi, length, bright, dark, decay, ring, odd=False):
    """A filtered saw whose filter closes as it rings, built from its harmonics so it never aliases."""
    f = hz(midi)
    t = np.arange(int((length + 0.12) * SR)) / SR
    cut = dark + (bright - dark) * np.exp(-t / decay)
    out = np.zeros((2, len(t)), np.float32)
    for side, detune in enumerate((0.9985, 1.0015)):
        for k in range(1, max(2, min(70, int(9000 / f)) + 1), 2 if odd else 1):
            g = 1 / k / (1 + (k * f / cut) ** 4) ** 0.5
            if g.max() > 0.002:
                out[side] += g * np.sin(TAU * f * detune * k * t + 0.4 * k)
    body = np.minimum(1, t / 0.004) * np.exp(-t / ring) * np.clip((length + 0.12 - t) / 0.12, 0, 1)
    return out * body


@functools.lru_cache(None)
def keys(midi, length):
    """Electric piano, two sines, one bending the other."""
    f = hz(midi)
    t = np.arange(int((length + 0.5) * SR)) / SR
    bend = 1.5 * np.exp(-t / 0.5) * min(1.0, 330 / f)
    out = np.sin(TAU * f * t + bend * np.sin(TAU * f * t)) + 0.1 * np.exp(-t / 0.05) * np.sin(TAU * f * 7 * t)
    out = out * np.minimum(1, t / 0.003) * np.exp(-t / (1.7 * (262 / f) ** 0.4)) * np.clip((length + 0.5 - t) / 0.5, 0, 1)
    wide = 0.12 * np.sin(TAU * 4.6 * t)
    return np.stack([out * (1 + wide), out * (1 - wide)]).astype(np.float32)


def noise(rng, seconds, low, high):
    n = rng.standard_normal((2, int(seconds * SR) + 2000))
    return signal.sosfilt(signal.butter(2, [low, high], "band", fs=SR, output="sos"), n)[:, 2000:]


def kick(deep=48, length=0.32):
    t = np.arange(int(length * 1.6 * SR)) / SR
    pitch = deep + 105 * np.exp(-t / 0.028)
    out = np.sin(TAU * np.cumsum(pitch) / SR) * np.exp(-(t / length) ** 1.6 * 3)
    out += 0.12 * np.exp(-t / 0.004) * np.sin(TAU * 1700 * t)
    return np.tanh(1.5 * np.stack([out, out]))


def snare(rng, tone=185, length=0.16, top=7000):
    n = noise(rng, length * 4, 900, top)
    t = np.arange(n.shape[1]) / SR
    return n * np.exp(-t / length) * 0.7 + 0.6 * np.sin(TAU * tone * t + 2 * np.exp(-t / 0.02)) * np.exp(-t / 0.07)


def hat(rng, length=0.035):
    n = noise(rng, length * 7, 6500, 13000)
    return n * np.exp(-np.arange(n.shape[1]) / SR / length)


def rim(rng):
    t = np.arange(int(0.09 * SR)) / SR
    out = (np.sin(TAU * 1650 * t) + 0.7 * np.sin(TAU * 820 * t)) * np.exp(-t / 0.013)
    return np.stack([out, out]) + 0.2 * noise(rng, 0.09, 2000, 6000)[:, : len(t)] * np.exp(-t / 0.02)


def tom(midi):
    f = hz(midi)
    t = np.arange(int(0.6 * SR)) / SR
    out = np.sin(TAU * np.cumsum(f * (1 + 0.6 * np.exp(-t / 0.05))) / SR) * np.exp(-t / 0.16)
    return np.stack([out, out])


class Song:
    def __init__(self, bpm, bars, swing=0.0, seed=1):
        self.n = fft.next_fast_len(round(bars * 4 * 60 / bpm * SR), real=True)
        self.beat = self.n / SR / (bars * 4)  # s; a hair off the tempo, so the length suits the FFT
        self.bars, self.swing = bars, swing
        self.rng = np.random.default_rng(seed)
        self.bus = {}
        self.kicks = []

    def time(self, beat):
        """Seconds at a beat; swing holds back every second sixteenth."""
        late = self.swing * 0.25 if round(beat * 4) % 2 and abs(beat * 4 - round(beat * 4)) < 1e-6 else 0
        return (beat + late) * self.beat

    def add(self, bus, beat, sound, gain=1.0, pan=0.0, loose=0.0):
        out = self.bus.setdefault(bus, np.zeros((2, self.n), np.float32))
        if sound.ndim == 1:
            sound = np.stack([sound, sound])
        at = int((self.time(beat) + loose * self.rng.normal()) * SR) % self.n
        sides = np.array([[min(1, 1 - pan)], [min(1, 1 + pan)]], np.float32) * gain
        while sound.shape[1]:
            part = sound[:, : self.n - at]
            out[:, at : at + part.shape[1]] += part * sides
            sound, at = sound[:, part.shape[1] :], 0

    # Players

    def pad(self, beat, chord, beats, attack=0.7, release=1.6, gain=1.0, bus="pad"):
        body = shape(beats * self.beat, attack, release)
        for note in chord:
            for i in range(5):
                away = (i - 2) / 2
                f = np.full(len(body), hz(note) * 2 ** (away * 0.11 / 12))
                self.add(bus, beat, saw(f, self.rng.random()) * body, gain * 0.2, 0.8 * away)

    def lead(self, line, start=0, gain=1.0, bus="lead", glide=0.05, square=True):
        """line: (beat, note, beats). Each note slides in from the one before when they touch."""
        before = None
        for beat, note, beats in line:
            body = shape(beats * self.beat, 0.03, 0.22)
            t = np.arange(len(body)) / SR
            pitch = np.full(len(t), float(note))
            if before and abs(before[0] - beat) < 0.02:
                pitch += (before[1] - note) * np.exp(-t / glide)
            pitch += 0.13 * np.clip((t - 0.3) / 0.5, 0, 1) * np.sin(TAU * 5.1 * t)
            tone = 0.55 * saw(hz(pitch), square=square) + 0.45 * saw(hz(pitch + 0.07), 0.3)
            self.add(bus, start + beat, tone * body, gain * (0.92 + 0.08 * self.rng.random()))
            before = (beat + beats, note)

    def hit_kick(self, beat, sound, gain=1.0):
        self.add("kick", beat, sound, gain)
        self.kicks.append(self.time(beat))

    # Effects

    def cut(self, bus, points, high=None):
        """Low-pass that moves: points are (bar, Hz), joined on a log scale. high takes the bottom off."""
        x = fft.rfft(self.bus[bus], axis=1, workers=2)
        f = fft.rfftfreq(self.n, 1 / SR)
        if high:
            s = 1j * f / high
            x *= (s * s / (1 + 1.414 * s + s * s)).astype(np.complex64)
        bars, cuts = zip(*points)
        bar = np.arange(0, self.n, 64) / self.n * self.bars
        want = np.interp(bar, bars, np.log2(cuts))
        steps = np.arange(np.floor(want.min() * 2) / 2, want.max() + 0.5, 0.5)
        out = np.zeros_like(self.bus[bus])
        for c in steps:
            share = np.clip(1 - np.abs(want - c) * 2, 0, None)
            if share.max() == 0:
                continue
            s = 1j * f / 2 ** c
            low = fft.irfft(x * (1 / (1 + 1.3 * s + s * s)).astype(np.complex64), self.n, axis=1, workers=2)
            out += low * np.repeat(share, 64)[: self.n].astype(np.float32)
        self.bus[bus] = out

    def chorus(self, bus, depth=0.0025, rate=0.45, mix=0.5):
        dry = self.bus[bus]
        at = np.arange(self.n)
        turns = max(1, round(rate * self.n / SR))  # whole turns, so it wraps
        for side in (0, 1):
            late = (0.012 + depth * np.sin(TAU * turns * at / self.n + side * np.pi / 2)) * SR
            from_ = at - late
            low = np.floor(from_).astype(int)
            part = (from_ - low).astype(np.float32)
            wet = dry[side][low % self.n] * (1 - part) + dry[side][(low + 1) % self.n] * part
            dry[side] = dry[side] * (1 - mix / 2) + wet * mix

    def echo(self, bus, beats=0.75, back=0.45, gain=0.35, count=6):
        dry = self.bus[bus]
        wet = np.zeros_like(dry)
        side = dry.mean(0)
        for i in range(1, count + 1):
            side = np.roll(side, round(beats * self.beat * SR))
            side = (side + np.roll(side, 3) + np.roll(side, 6)) / 3  # each one duller
            wet[i % 2] += side * gain * back ** (i - 1)
            wet[1 - i % 2] += side * gain * back ** (i - 1) * 0.35
        self.bus[bus] = dry + wet

    def duck(self, bus, depth=0.4, seconds=0.28):
        """Makes room for the kick."""
        gain = np.ones(self.n, np.float32)
        dip = 1 - depth * (1 - np.clip(np.arange(int(seconds * SR)) / (seconds * SR), 0, 1)) ** 1.5
        dip[:200] = np.linspace(1, dip[200], 200)
        for k in self.kicks:
            at = (int(k * SR) + np.arange(len(dip))) % self.n
            gain[at] = np.minimum(gain[at], dip)
        self.bus[bus] = self.bus[bus] * gain

    def level(self, bus, db):
        """How loud a part is while it plays, whatever the notes were."""
        x = self.bus[bus]
        blocks = np.sqrt((x[:, : self.n // 4410 * 4410].reshape(2, -1, 4410) ** 2).mean((0, 2)))
        playing = blocks[blocks > blocks.max() * 0.1]
        x *= 10 ** (db / 20) / np.sqrt((playing ** 2).mean())

    def peak(self, bus, db):
        self.bus[bus] *= 10 ** (db / 20) / np.abs(self.bus[bus]).max()

    def room(self, sends, seconds=2.4, top=4500, gate=None):
        """Adds a hall. sends: how much of each part goes in."""
        total = sum(self.bus[b] * g for b, g in sends.items())
        t = np.arange(int(seconds * 1.6 * SR)) / SR
        tail = np.random.default_rng(7).standard_normal((2, len(t))) * np.exp(-6.9 * t / seconds)
        tail = signal.sosfilt(signal.butter(1, [220, top], "band", fs=SR, output="sos"), tail)
        tail *= np.clip(t / 0.02, 0, 1)
        if gate:
            tail *= np.clip((gate - t) / 0.03, 0, 1)
        tail /= np.sqrt((tail ** 2).sum(1, keepdims=True))
        whole = np.zeros((2, self.n), np.float32)
        whole[:, : len(t)] = tail
        wet = fft.irfft(fft.rfft(total, axis=1, workers=2) * fft.rfft(whole, axis=1, workers=2), self.n, axis=1, workers=2)
        key = "gate" if gate else "hall"
        self.bus[key] = self.bus.get(key, 0) + wet

    def wobble(self, x, cents=6):
        """Tape that doesn't run quite evenly."""
        at = np.arange(self.n)
        turns = round(0.55 * self.n / SR), round(4.3 * self.n / SR)
        late = 0.0
        for k, c in zip(turns, (cents, cents * 0.3)):
            late = late + (2 ** (c / 1200) - 1) * self.n / (TAU * k) * np.sin(TAU * k * at / self.n)
        low = np.floor(late).astype(int)
        part = (late - low).astype(np.float32)
        return x[:, (at + low) % self.n] * (1 - part) + x[:, (at + low + 1) % self.n] * part

    def mix(self, drive=1.0, top=11000, tape=0):
        x = sum(self.bus.values())
        if tape:
            x = self.wobble(x, tape)
        x = np.tanh(x * drive) / drive
        s = 1j * fft.rfftfreq(self.n, 1 / SR)
        h = 1 / (1 + 1.414 * s / top + (s / top) ** 2) * (s / 28 / (1 + s / 28))
        return fft.irfft(fft.rfft(x, axis=1, workers=2) * h.astype(np.complex64), self.n, axis=1, workers=2)
