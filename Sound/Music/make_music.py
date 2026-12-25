#!/usr/bin/env python3
"""Writes the game's music: python3 make_music.py [folder] [name ...]

Laid-back synthwave: 84 to 104 BPM, minor keys, two bars to a chord, a drumless opening whose filter slowly
lets go, long low bass notes, kick and snare taking turns, a sixteenth-note arpeggio, a melody that leaves gaps.
Needs numpy, scipy and ffmpeg. Every track loops: play the .wav end to start. For the game, copy those to
SourceArt/Sound and run Sound/import_sounds.py. The .mp3 files are for listening.
"""
import subprocess
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from scipy.io import wavfile

from synth import SR, Song, hat, hz, keys, kick, pluck, rim, snare, tom

LOUDNESS = -16  # LUFS, the same for all


def arpeggio(song, bars, chord_at, order, gain=1.0, step=0.25, bright=3200, up=12, bus="arp", skip=()):
    count = 0
    for bar in bars:
        chord = chord_at(bar)
        for i in range(int(4 / step)):
            if i % 16 in skip:
                count += 1
                continue
            note = order[count % len(order)]
            note = chord[note % len(chord)] + 12 * (note // len(chord)) + up
            accent = 1.0 if i % 4 == 0 else 0.68 + 0.12 * (i % 2)
            song.add(bus, bar * 4 + i * step, pluck(note, step * 1.6 * song.beat, bright, 500, 0.09, 0.28),
                     gain * accent, 0.35 * np.sin(count * 0.7), 0.002)
            count += 1


def low(song, beat, note, beats, gain=1.0, bright=600):
    length = round(beats * song.beat * 0.96, 3)
    song.add("bass", beat, pluck(note, length, bright, 210, 0.25, 3.0), gain)
    t = np.arange(int(length * SR)) / SR
    song.add("bass", beat, 0.7 * np.sin(2 * np.pi * hz(note) * t) * np.clip(t / 0.008, 0, 1) * np.clip((length - t) / 0.05, 0, 1), gain)


def phrase(song, line, bars, **kw):
    for bar in bars:
        song.lead(line, bar * 4, **kw)


def drums(song, bars, kicks=(0, 2), snares=(1, 3), hats=0.5, ghosts=(), sounds=None, soft=1.0):
    k, s, h, g = sounds
    for bar in bars:
        for b in kicks:
            song.hit_kick(bar * 4 + b, k, soft)
        for b in snares:
            song.add("snare", bar * 4 + b, s, soft, 0, 0.001)
        for b in ghosts:
            song.add("snare", bar * 4 + b, s, 0.13 * soft)
        if hats:
            for i in range(int(4 / hats)):
                off = (i * hats) % 1
                song.add("hat", bar * 4 + i * hats, h[1] if i == int(3.5 / hats) and bar % 4 == 3 else h[0],
                         (1.0 if off == 0.5 else 0.55 if off == 0 else 0.35) * song.rng.uniform(0.85, 1), 0.2, 0.002)


def fill(song, bar, notes=(50, 47, 43, 38)):
    for i, note in enumerate(notes):
        song.add("tom", bar * 4 + 3 + i * 0.25, tom(note), 0.8 + 0.07 * i, -0.4 + 0.27 * i)


def kit(song, deep=48, tone=185, length=0.16, top=7000):
    return kick(deep), snare(song.rng, tone, length, top), (hat(song.rng), hat(song.rng, 0.12)), rim(song.rng)


def first_chair():
    """Closest to the trailer: a slow two-chord sway, then a lift."""
    song = Song(96, 60, seed=11)
    sway = [[57, 60, 64, 67, 71], [57, 60, 65, 69, 72]]  # Am9, F/A
    lift = [[53, 57, 60, 64, 67], [55, 59, 62, 64, 69], [52, 55, 59, 62, 67], [57, 60, 64, 67, 71]]  # F, G6, Em7, Am
    roots = {0: 33, 1: 29}
    lifted = lambda bar: 28 <= bar < 36 or 48 <= bar < 56
    since = lambda bar: bar - (28 if bar < 40 else 48)
    chord = lambda bar: lift[since(bar) // 2 % 4] if lifted(bar) else sway[(bar // 2) % 2]
    root = lambda bar: [29, 31, 28, 33][since(bar) // 2 % 4] if lifted(bar) else roots[(bar // 2) % 2]
    for bar in range(0, 60, 2):
        song.pad(bar * 4, chord(bar), 8)
        if 8 <= bar < 58:
            low(song, bar * 4, root(bar), 5.5)
            low(song, bar * 4 + 5.5, root(bar) + 12, 1, 0.7)
            low(song, bar * 4 + 6.5, root(bar) + 7, 1.5, 0.8)
    for bar in [*range(4, 8), *range(12, 36), *range(40, 56)]:  # soft stabs off the beat
        for b in (0.5, 1.75, 2.5):
            for note in chord(bar)[1:4]:
                song.add("stab", bar * 4 + b, pluck(note + 12, 0.3, 1500, 350, 0.12, 0.3), 0.8 if b == 0.5 else 0.55, 0.15)
    sounds = kit(song)
    drums(song, [*range(12, 36), *range(40, 58)], (0, 2), (1, 3), 0.5, sounds=sounds)
    drums(song, range(8, 12), (0, 2), (), 0, sounds=sounds, soft=0.7)
    for bar in (11, 27, 39, 47):
        fill(song, bar)
    arpeggio(song, [*range(20, 36), *range(36, 58)], chord, (0, 2, 4, 3, 1, 2, 4, 5), step=0.25)
    tune = [(0.5, 76, 1), (1.5, 74, .5), (2, 71, 2), (6.5, 67, .5), (7, 69, .5), (7.5, 71, .5), (8, 72, 2.5), (10.5, 69, 1.5),
            (16.5, 76, 1), (17.5, 79, .5), (18, 74, 2), (22.5, 71, .5), (23, 72, .5), (23.5, 71, .5), (24, 69, 4)]
    high = [(0, 72, 1.5), (1.5, 76, .5), (2, 79, 3), (7, 77, .5), (7.5, 76, .5), (8, 74, 3), (11, 71, 1), (14, 74, 2),
            (16, 71, 1.5), (17.5, 74, .5), (18, 79, 3), (22, 76, 1), (23, 74, 1), (24, 76, 2), (26, 74, 2), (28, 69, 3)]
    phrase(song, tune, (20, 40))
    phrase(song, high, (28, 48))
    song.cut("pad", [(0, 420), (8, 1100), (20, 1500), (28, 2400), (36, 700), (40, 1600), (48, 2600), (56, 1300), (60, 420)], 120)
    song.cut("arp", [(0, 1500), (20, 1200), (28, 5000), (36, 1500), (48, 6000), (58, 1200), (60, 1200)], 250)
    song.cut("lead", [(0, 2300), (60, 2300)], 200)
    return finish(song, pad=-23.5, bass=-18.5, arp=-28, lead=-25.5, stab=-28.5)


def dusk_laps():
    """Slow and wide, for evening light: electric piano, half-time drums, a snare in a big gated room."""
    song = Song(84, 56, seed=22)
    chords = [[60, 63, 67, 70, 74], [56, 60, 63, 67, 70], [58, 62, 63, 67, 70], [58, 62, 65, 67, 72]]  # Cm9 Abmaj9 Ebmaj7 Bb6
    roots = [36, 32, 39, 34]
    chord, root = (lambda bar: chords[(bar // 2) % 4]), (lambda bar: roots[(bar // 2) % 4])
    for bar in range(0, 56, 2):
        song.pad(bar * 4, chord(bar), 8, 1.1, 2.0)
        for note in chord(bar):
            song.add("keys", bar * 4, keys(note, 2.6), 0.8, 0, 0.008)
        for b, picks in ((3.5, (2, 4)), (4.5, (1, 3)), (6, (0, 2, 3))):
            for i in picks:
                song.add("keys", bar * 4 + b, keys(chord(bar)[i] + (12 if b < 4 else 0), 1.2), 0.5, 0, 0.008)
        if 8 <= bar < 54:
            low(song, bar * 4, root(bar), 3.25)
            low(song, bar * 4 + 3.5, root(bar), 2, 0.8)
            low(song, bar * 4 + 6, root(bar) + 7, 1, 0.7)
            low(song, bar * 4 + 7, root(bar) + 10, 0.9, 0.7)
    sounds = kit(song, 45, 165, 0.22, 5500)
    beat = [*range(8, 28), *range(32, 52)]
    drums(song, beat, (0, 2.75), (2,), 0.5, sounds=sounds)
    for bar in beat:
        song.add("rim", bar * 4 + 3.75, sounds[3], 0.5, -0.4)
    for bar in (15, 27, 39):
        fill(song, bar, (46, 43, 39, 34))
    arpeggio(song, [*range(16, 28), *range(28, 54)], chord, (0, 1, 2, 4, 3, 2), step=0.5, bright=2400)
    tune = [(1, 79, 1.5), (2.5, 77, .5), (3, 75, 3), (8, 74, 1), (9, 75, 1), (10, 72, 4), (17, 79, 1.5), (18.5, 82, .5), (19, 77, 3),
            (24, 74, 1), (25, 72, 1), (26, 70, 1), (27, 74, 3)]
    phrase(song, tune, (16, 40))
    phrase(song, [(b, n - 12, d) for b, n, d in tune], (32,))
    song.cut("pad", [(0, 500), (8, 900), (16, 1500), (24, 2000), (28, 600), (40, 2200), (52, 900), (56, 500)], 130)
    song.cut("arp", [(0, 2000), (28, 1100), (40, 3500), (56, 1000)], 250)
    song.cut("lead", [(0, 1900), (56, 1900)], 180)
    return finish(song, pad=-26, bass=-18.5, arp=-29, lead=-26, keys=-26, gate=0.35, hall=3.0)


def night_groomer():
    """The one that moves: eighth notes in the bass, for faster runs."""
    song = Song(104, 72, seed=33)
    chords = [[55, 59, 62, 66, 71], [55, 60, 64, 67, 71], [57, 60, 64, 67, 72], [57, 62, 66, 69, 74]]  # Em9 Cmaj7 Am7 Bm7
    roots = [28, 36, 33, 35]
    chord, root = (lambda bar: chords[(bar // 2) % 4]), (lambda bar: roots[(bar // 2) % 4])
    for bar in range(0, 72, 2):
        song.pad(bar * 4, chord(bar), 8, 0.4, 1.2)
    playing = [*range(8, 40), *range(44, 68)]
    for bar in playing:
        for i in range(8):
            up = 12 if i in (3, 6) else 0
            low(song, bar * 4 + i / 2, root(bar) + up, 0.42, 1.0 if i % 2 == 0 else 0.75, 500 + 25 * min(bar, 24))
    sounds = kit(song, 50, 195, 0.13)
    drums(song, [*range(12, 40), *range(48, 68)], (0, 2, 2.5), (1, 3), 0.25, sounds=sounds)
    drums(song, [8, 9, 10, 11, 44, 45, 46, 47], (0, 1, 2, 3), (), 0, sounds=sounds, soft=0.7)
    for bar in (11, 23, 39, 47, 55):
        fill(song, bar, (52, 48, 45, 40))
    arpeggio(song, [*range(0, 40), *range(40, 72)], chord, (0, 3, 1, 4, 2, 5, 4, 1), step=0.25, skip=(5, 13))
    tune = [(0, 71, 3), (3, 74, 1), (4, 78, 2.5), (6.5, 76, 1.5), (8, 76, 4), (13, 74, .5), (13.5, 72, .5), (14, 71, 2),
            (16, 72, 3), (19, 71, 1), (20, 69, 2), (22, 67, 2), (24, 66, 3), (28, 69, 1.5), (29.5, 71, 2)]
    answer = [(1.5, 83, .5), (2, 81, .5), (2.5, 78, 3), (9.5, 79, .5), (10, 78, .5), (10.5, 76, 3), (17.5, 79, .5), (18, 76, .5),
              (18.5, 72, 3), (25.5, 78, .5), (26, 74, .5), (26.5, 71, 4)]
    phrase(song, tune, (16, 48))
    phrase(song, answer, (24,), bus="lead")
    phrase(song, tune, (32,))
    phrase(song, answer, (56,), bus="lead")
    song.cut("pad", [(0, 500), (12, 1300), (24, 2300), (40, 600), (48, 2500), (64, 1200), (72, 500)], 140)
    song.cut("arp", [(0, 700), (12, 2500), (24, 5500), (40, 900), (48, 6000), (66, 1800), (72, 700)], 250)
    song.cut("lead", [(0, 2500), (72, 2500)], 200)
    return finish(song, pad=-25, bass=-19, arp=-27, lead=-25.5)


def deep_powder():
    """Nearly no drums: for floating, trees and the open mountain."""
    song = Song(88, 56, seed=44)
    chords = [[58, 61, 65, 68, 72], [54, 58, 61, 65, 68], [56, 61, 65, 68, 73], [56, 60, 63, 65, 70]]  # Bbm9 Gbmaj9 Db Ab6
    roots = [34, 30, 37, 32]
    chord, root = (lambda bar: chords[(bar // 2) % 4]), (lambda bar: roots[(bar // 2) % 4])
    for bar in range(0, 56, 2):
        song.pad(bar * 4, chord(bar), 8, 1.6, 2.6)
        if bar >= 4:
            low(song, bar * 4, root(bar), 7.5, 1.0, 380)
    arpeggio(song, range(56), chord, (0, 2, 4, 6, 5, 3), step=0.5, bright=2600)
    sounds = kit(song, 44, 170, 0.1, 5000)
    drums(song, [*range(16, 32), *range(40, 52)], (0, 2.5), (), 0, sounds=sounds, soft=0.7)
    for bar in [*range(20, 32), *range(40, 52)]:
        song.add("rim", bar * 4 + 2, sounds[3], 0.8, 0.1)
        song.add("rim", bar * 4 + 3.75, sounds[3], 0.3, -0.4)
    tune = [(2, 77, 2), (4, 80, 3), (9, 77, 1), (10, 75, 1), (11, 73, 4), (18, 72, 1), (19, 73, 1), (20, 75, 3.5),
            (25, 72, 1), (26, 70, 5)]
    for start in (8, 24, 40):  # bells instead of a lead
        for b, note, d in tune:
            song.add("keys", start * 4 + b, keys(note, d * song.beat + 0.8), 1, 0.1 * (-1) ** note, 0.01)
    phrase(song, [(b, n - 12, d) for b, n, d in tune], (24, 40), glide=0.12)
    song.cut("pad", [(0, 600), (12, 1300), (24, 2100), (32, 700), (42, 1900), (56, 600)], 110)
    song.cut("arp", [(0, 1400), (24, 3500), (32, 1200), (42, 3000), (56, 1400)], 250)
    song.cut("lead", [(0, 1300), (56, 1300)], 180)
    return finish(song, pad=-24, bass=-20.5, arp=-27, lead=-30, keys=-26, kicks=-13, hall=4.2, wet=1.5)


def last_light():
    """Half way to lo-fi: a lazy swing, dusty drums and tape that wavers."""
    song = Song(90, 56, swing=0.22, seed=55)
    chords = [[58, 62, 65, 69, 72], [55, 58, 62, 65, 70], [57, 60, 64, 65, 69], [57, 60, 62, 65, 69]]  # Bbmaj9 Gm7 Fmaj7 Dm7
    roots = [34, 31, 29, 38]
    chord, root = (lambda bar: chords[bar % 4]), (lambda bar: roots[bar % 4])
    for bar in range(56):
        song.pad(bar * 4, chord(bar), 4, 0.5, 1.2)
        for b, g, picks in ((0, 1, range(5)), (1.75, .55, (1, 2, 4)), (2.5, .7, (0, 2, 3))):
            for i in picks:
                song.add("keys", bar * 4 + b, keys(chord(bar)[i], 0.9 if b else 1.0), g, 0, 0.01)
        if 4 <= bar < 54 and not 28 <= bar < 32:
            low(song, bar * 4, root(bar), 1.6)
            low(song, bar * 4 + 1.75, root(bar), 0.7, 0.7)
            low(song, bar * 4 + 2.5, root(bar) + 7, 1, 0.8)
            low(song, bar * 4 + 3.5, root(bar) + (12 if bar % 2 else 10), 0.45, 0.6)
    sounds = kit(song, 47, 200, 0.1, 5200)
    drums(song, [*range(8, 28), *range(32, 54)], (0, 1.75, 2.5), (1, 3), 0.5, (2.25, 3.75), sounds)
    for bar in range(16, 56):
        if not 28 <= bar < 32 or bar % 2:
            arpeggio(song, [bar], chord, (4, 2, 3, 1, 5, 2, 4, 1), step=0.25, bright=2000, skip=(0, 3, 6, 7, 11, 14))
    tune = [(0.5, 74, .5), (1, 77, 1.5), (2.5, 74, .5), (3, 72, 1.5), (6.5, 70, .5), (7, 72, .5), (7.5, 74, 2), (9.5, 69, 2.5),
            (13.5, 69, .5), (14, 72, .5), (14.5, 74, 1.5)]
    turn = [(0.5, 74, .5), (1, 77, 1.5), (2.5, 81, .5), (3, 79, 1.5), (6.5, 77, .5), (7, 74, .5), (7.5, 72, 2), (9.5, 76, 1), (10.5, 77, 1),
            (12, 74, 3)]
    for start in (16, 24, 36, 44):
        phrase(song, tune, (start,))
        phrase(song, turn, (start + 4,) if start != 24 else ())
    song.cut("pad", [(0, 600), (16, 1400), (28, 500), (32, 1200), (44, 1900), (56, 600)], 150)
    song.cut("arp", [(0, 2200), (56, 2200)], 300)
    song.cut("lead", [(0, 1500), (56, 1500)], 200)
    return finish(song, pad=-28, bass=-19, arp=-30, lead=-26, keys=-24.5, top=7500, tape=7, wet=0.7)


def finish(song, pad, bass, arp, lead, stab=-28, keys=-24, kicks=-8.5, gate=0.25, hall=2.6, wet=1.0, top=11000, tape=0):
    song.chorus("pad")
    song.echo("arp")
    song.echo("lead", gain=0.3)
    for name, db in dict(pad=pad, bass=bass, arp=arp, lead=lead, stab=stab, keys=keys).items():
        if name in song.bus:
            song.level(name, db)
    for name, db in dict(kick=kicks, snare=-10.5, hat=-21, tom=-14, rim=-21).items():
        if name in song.bus:
            song.peak(name, db)
    for name, depth in dict(pad=0.35, bass=0.5, arp=0.2, stab=0.25).items():
        if name in song.bus:
            song.duck(name, depth)
    sends = dict(pad=0.3, arp=0.4, lead=0.35, stab=0.4, keys=0.25, snare=0.12, tom=0.3, rim=0.4)
    song.room({name: g * wet for name, g in sends.items() if name in song.bus}, hall)
    if "snare" in song.bus:
        song.room({"snare": 0.35}, 1.6, 6000, gate)
    return song.mix(1.0, top, tape)


TRACKS = dict(first_chair=first_chair, dusk_laps=dusk_laps, night_groomer=night_groomer, deep_powder=deep_powder,
              last_light=last_light)


def loudness(path):
    said = subprocess.run(["ffmpeg", "-hide_banner", "-i", path, "-af", "ebur128=framelog=quiet", "-f", "null", "-"],
                          capture_output=True, text=True).stderr
    return float(said.rsplit("I:", 1)[1].split()[0])


def write(name, folder):
    sound = TRACKS[name]()
    raw = folder / f"{name}.wav"
    wavfile.write(raw, SR, sound.T.astype(np.float32))
    sound = sound * 10 ** ((LOUDNESS - loudness(raw)) / 20)
    most = np.abs(sound).max()
    if most > 0.9:  # rounds off the few peaks that would clip
        over = np.abs(sound) > 0.7
        sound[over] = np.sign(sound[over]) * (0.7 + 0.2 * np.tanh((np.abs(sound[over]) - 0.7) / 0.2))
    dither = np.random.default_rng(0).random(sound.shape) - 0.5
    wavfile.write(raw, SR, np.round(sound.T * 32767 + dither.T).astype(np.int16))
    tags = ["-metadata", f"title={name.replace('_', ' ').title()}", "-metadata", "album=Heelside"]
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", raw, *tags, "-b:a", "224k", folder / f"{name}.mp3"], check=True)
    small = folder / f"{name}.small.wav"  # for the game: nothing here goes above 11 kHz anyway
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", raw, "-ar", "32000", "-map_metadata", "-1", "-fflags", "+bitexact", small], check=True)
    small.replace(raw)
    return f"{name}: {sound.shape[1] / SR:.0f} s, highest peak before rounding {most:.2f}"


if __name__ == "__main__":
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "out")
    out.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(4) as pool:
        for line in pool.map(write, sys.argv[2:] or TRACKS, [out] * len(TRACKS)):
            print(line)
