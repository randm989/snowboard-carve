# Records the lines in BoardSim/core/VoiceLines.h with ElevenLabs text to speech. The recordings may be used in
# the game but not handed out as loose files, so they go to SourceArt/Sound/Voices, which git ignores.
# Only the lines without a recording are made. Needs nothing but Python, and the key in ELEVENLABS_API_KEY:
#   python Sound/make_voices.py                   says what is missing and what it would cost, and makes nothing
#   python Sound/make_voices.py --make 12         makes the first 12, spread over everybody, to listen to
#   python Sound/make_voices.py --make            makes all that are missing
#   python Sound/make_voices.py --make --again keen_a_fell_1 showy_b_up_1      makes these afresh, another take
import array
import concurrent.futures
import json
import math
import os
import random
import re
import sys
import time
import urllib.error
import urllib.request
import wave

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "SourceArt", "Sound", "Voices")
API = os.environ.get("ELEVENLABS_URL", "https://api.elevenlabs.io")
RATE = 24000
# Two people for each manner, a and b. These are ElevenLabs' default voices, which it takes away on 31 December 2026:
# lines written after that need other voices, and then that person's lines should all be made again.
CAST = {
    "keen": [("Liam", "TX3LPaxmHKxFdv7VOQHJ"), ("Jessica", "cgSgspJ2msm6clMCkdW9")],
    "mellow": [("Bill", "pqHfZKP75CvOlQylNhV4"), ("Matilda", "XrExE9yKIg1WjnnlVkGX")],
    "worrier": [("Eric", "cjVigY5qzO86Huf0OWal"), ("Lily", "pFZP5JQG7iQjIQuC4Bku")],
    "learner": [("Will", "bIHbv24MWmeRgasZH58o"), ("Sarah", "EXAVITQu4vr4xnSDxMaL")],
    "showy": [("Charlie", "IKne3meq5aSn9XLyUdCD"), ("Laura", "FGY2WhTYpPnrIDTdsKH5")],
    "teacher": [("Chris", "iP95p4xoKVk53GoZ742B"), ("Alice", "Xb7hH8MSUJpSbSDYk0k2")],
}


def lines():
    text = open(os.path.join(HERE, "..", "BoardSim", "core", "VoiceLines.h"), encoding="utf-8").read()
    count, made = {}, []
    for manner, say, how, words in re.findall(r'\{Manner::(\w+), Say::(\w+), Feel::\w+, "([^"]*)", "([^"]*)"\}', text):
        manner, say = manner.lower(), say.lower()
        n = count[manner, say] = count.get((manner, say), 0) + 1
        for who, (_, voice) in zip("ab", CAST[manner]):
            made.append((f"{manner}_{who}_{say}_{n}", voice, f"[{how}] {words}"))
    return made


def ask(voice, text, seed):
    body = json.dumps({"text": text, "model_id": "eleven_v3", "language_code": "en", "seed": seed, "voice_settings": {"stability": 0.5}}).encode()
    for wait in (2, 5, 15, 40, None):
        request = urllib.request.Request(f"{API}/v1/text-to-speech/{voice}?output_format=pcm_{RATE}", body, {"xi-api-key": os.environ["ELEVENLABS_API_KEY"], "Content-Type": "application/json"})
        try:
            with urllib.request.urlopen(request, timeout=120) as answer:
                return answer.read()
        except urllib.error.HTTPError as e:
            if wait is None or e.code not in (429, 500, 502, 503):
                raise RuntimeError(f"{e.code}: {e.read()[:300]}")
        except (urllib.error.URLError, TimeoutError):
            if wait is None:
                raise
        time.sleep(wait)


def tidy(raw):
    """Without the silence around it, as loud as the others, and with ends that do not click."""
    s = array.array("h", raw[: len(raw) // 2 * 2])
    if sys.byteorder == "big":
        s.byteswap()
    step = RATE // 100
    loud = [math.sqrt(sum(v * v for v in s[i : i + step]) / step) for i in range(0, len(s) - step, step)]
    top = max(loud, default=0)
    if top < 100:
        raise RuntimeError("came back silent")
    heard = [i for i, v in enumerate(loud) if v > 0.03 * top]
    s = s[max(0, heard[0] - 2) * step : (heard[-1] + 8) * step]
    talk = [v for v in loud if v > 0.15 * top]
    gain = min(0.11 * 32768 / math.sqrt(sum(v * v for v in talk) / len(talk)), 0.89 * 32767 / max(abs(v) for v in s))
    out, fade = array.array("h"), RATE // 50
    for i, v in enumerate(s):
        out.append(int(v * gain * min(1, i / 120, (len(s) - 1 - i) / fade)))
    if sys.byteorder == "big":
        out.byteswap()
    return out


def make(job, again):
    name, voice, text = job
    # Written under another name first, so that a run cut short leaves no half files.
    path = os.path.join(OUT, name + ".wav")
    s = tidy(ask(voice, text, random.randrange(1 << 31) if again else 7))
    with wave.open(path + ".part", "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(s.tobytes())
    os.replace(path + ".part", path)
    return len(s) / RATE


def main():
    args = sys.argv[1:]
    again = args[args.index("--again") + 1 :] if "--again" in args else []
    every = lines()
    unknown = set(again) - {j[0] for j in every}
    if unknown:
        sys.exit("no such line: " + ", ".join(sorted(unknown)))
    jobs = [j for j in every if (j[0] in again if again else not os.path.exists(os.path.join(OUT, j[0] + ".wav")))]
    limit = next((int(a) for a in args if a.isdigit()), 0)
    if limit:
        jobs = jobs[:: max(1, len(jobs) // limit - 1) | 1][:limit]
    print(f"{len(every)} recordings in all, {len(jobs)} to make, about {sum(len(j[2]) for j in jobs)} credits")
    if "--make" not in args or not jobs:
        return
    if not os.environ.get("ELEVENLABS_API_KEY"):
        sys.exit("ELEVENLABS_API_KEY is not set")
    os.makedirs(OUT, exist_ok=True)
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        for job, done in [(j, pool.submit(make, j, bool(again))) for j in jobs]:
            try:
                seconds = done.result()
                print(f"{job[0]:22} {seconds:4.1f} s  {'LONG, listen to it  ' if seconds > 1.5 + 0.11 * len(job[2].split('] ')[1]) else ''}{job[2]}", flush=True)
            except Exception as e:
                failed += 1
                print(f"{job[0]:22} FAILED {e}", flush=True)
    sys.exit(f"{failed} failed. Run it again for those." if failed else 0)


main()
