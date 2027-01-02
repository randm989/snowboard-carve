# Records what people say with ElevenLabs text to speech: the lines in BoardSim/core/VoiceLines.h, called out on the hill,
# and every line of the scenes in BoardSim/data/scenes. The recordings may be used in the game but not handed out as
# loose files, so they go to SourceArt/Sound/Voices, which git ignores.
# Only the lines without a recording are made. Needs nothing but Python, and the key in ELEVENLABS_API_KEY:
#   python Sound/make_voices.py                   says what is missing and what it would cost at most, and makes nothing
#   python Sound/make_voices.py --make 12         makes the first 12, spread over everybody, to listen to
#   python Sound/make_voices.py --make            makes all that are missing
#   python Sound/make_voices.py --make --again keen_a_fell_1 say_walt_1f0c22ab      makes these afresh, another take
# A scene is recorded as one conversation, so that people answer each other, and then cut into its lines. A line's file is
# named after who says it, the mood and the words (Scene::Beat::clip), so a changed line has no recording until this is run
# again, and a line that only moved keeps its own. How long each is and when the mouth is open goes to
# BoardSim/data/private/spoken.txt, which the game reads.
import array
import base64
import concurrent.futures
import glob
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
SCENES = os.path.join(HERE, "..", "BoardSim", "data", "scenes")
SPOKEN = os.path.join(HERE, "..", "BoardSim", "data", "private", "spoken.txt")
MOUTHS = 12  # times a second, as in Scenes.h
# From the Voice Library, all with two years' notice before one may go. Who talks in the scenes:
PEOPLE = {
    "Walt": "Q4oILuo4P8VeXtE6FMLI", "Rook": "6IwYbsNENZgAB1dtBZDp", "Isa": "54Cze5LrTSyLgbO6Fhlc", "Bram": "mrQhZWGbb2k9qWJb5qeA",
    "Joey": "n7Wi4g1bhpw4Bs8HK5ph", "Sam": "yM93hbw8Qtvdma2wCnJG", "Patrol": "DMyrgzQFny3JI1Y1paM5",
}
# Two people for each manner, a and b. Those with a name call out in their own voice: List.h gives each of them this manner and place.
CAST = {
    "keen": [PEOPLE["Rook"], "BZgkqPqms7Kj9ulSkVzn"],
    "mellow": [PEOPLE["Walt"], "kdnRe2koJdOK4Ovxn2DI"],
    "worrier": [PEOPLE["Bram"], PEOPLE["Sam"]],
    "learner": ["4e32WqNVWRquDa1OcRYZ", PEOPLE["Joey"]],
    "showy": ["rHWSYoq8UlV0YIBKMryp", PEOPLE["Isa"]],
    # Louder than life: chosen on 2026-12-31 for how well they act.
    "angry": ["KLZOWyG48RjZkAAjuM89", "FCdKzv68Ofr4VUDcZXIy"],
    "panicked": ["EaX6rnyDKjJx35tchi80", "KUipzqwG252qsmbeeNHX"],
    "frustrated": ["O9Nfm6ANLL7Jj3qDdBKR", "VWH2c3eNaWZMOIq4VMUS"],
    "stoked": ["BD0Vhxn8UB99dnOFbsR9", "Nggzl2QAXh3OijoXD116"],
    "impatient": ["UXrpoYalpW5MpGiFHq3z", "gE0owC0H9C8SzfDyIUtB"],
    "hungry": ["yZ3w1DL4ZAxIdOscv2t8", "MgqVq3OCTPeVHCEDr4HU"],
    "drunk": ["wo6udizrrtpIxWGp2qJk", "SB13jgWjPxi4e4JoTT1H"],
    "nice": ["nZpMT2RjIpaat0IaA7Sd", "VdlAJiY20k9brfuVL9hQ"],
    "teacher": ["Cz0K1kOv9tD8l0b5Qu53", "MnUw1cSnpiLoLhpd3Hqp"],
    "bro": ["dSX8MUEljgxrFygPwhF5", "eadgjmk4R4uojdsheG9t"],  # a was then lowered by 13% and b raised by 4%, which this script doesn't do
}
MOODS = {"happy": "cheerful", "grin": "mischievous", "annoyed": "annoyed", "worried": "nervous", "wry": "dry, amused"}
SHOUTED = {("good-riddance", "during"), ("good-riddance", "lost")}  # with an avalanche behind them
LOUDER = 5  # dB that a shouted line is louder than the others, to be heard over the ride, and those that need more:
LOUDEST = {"say_bram_3fb3196d": 8, "say_pip_e6129a87": 8, "say_isa_eb562cec": 8, "say_isa_e34c61ff": 8}


def lines():
    text = open(os.path.join(HERE, "..", "BoardSim", "core", "VoiceLines.h"), encoding="utf-8").read()
    count, made = {}, []
    for manner, say, how, words in re.findall(r'\{Manner::(\w+), Say::(\w+), Feel::\w+, "([^"]*)", "([^"]*)"\}', text):
        manner, say = manner.lower(), say.lower()
        n = count[manner, say] = count.get((manner, say), 0) + 1
        for who, voice in zip("ab", CAST[manner]):
            made.append((f"{manner}_{who}_{say}_{n}", voice, f"[{how}] {words}"))
    return made


def clip(who, mood, words):
    h = 2166136261
    for c in f"{who}|{mood}|{words}".encode():
        h = (h ^ c) * 16777619 & 0xFFFFFFFF
    return f"say_{who.lower()}_{h:08x}"


WRITTEN = set()  # lines of missions with `voices off`: whatever is recorded of them is kept, and nothing new is made


def talks():
    """Every scene as a list of (file name, voice, words with how they are said)."""
    made, loud = [], False
    for path in sorted(glob.glob(os.path.join(SCENES, "*.scene"))):
        off = False
        for row in open(path, encoding="utf-8"):
            off = off or row.strip() == "voices off"
            if row.startswith("scene "):
                made.append([])
                loud = (os.path.basename(path)[:-6], row.split()[1]) in SHOUTED
            said = re.match(r"(\w+)(?: \((\w+)\))?: (.*\S)", row)
            if not said:
                continue
            who, mood, words = said[1], said[2] or "", said[3]
            if who not in PEOPLE:
                sys.exit(f"{os.path.basename(path)}: {who} has no voice in PEOPLE yet")
            how = ", ".join(["shouting"] * loud + [MOODS.get(mood, mood)] * bool(mood))
            if off:
                WRITTEN.add(clip(who, mood, words))
            made[-1].append((clip(who, mood, words), PEOPLE[who], (f"[{how}] " if how else "") + words))
    return [t for t in made if t]


def ask(path, body):
    body = json.dumps(dict(body, model_id="eleven_v4", language_code="en")).encode()
    for wait in (2, 5, 15, 40, None):
        request = urllib.request.Request(f"{API}/v1/{path}?output_format=pcm_{RATE}", body, {"xi-api-key": os.environ["ELEVENLABS_API_KEY"], "Content-Type": "application/json"})
        try:
            with urllib.request.urlopen(request, timeout=240) as answer:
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


def louder(s, decibels):
    """Turned up, with the peaks held under the ceiling: the gain dips smoothly around each, so that nothing is torn."""
    top, reach = 0.89 * 32767, RATE // 200
    want, up = math.sqrt(sum(v * v for v in s)) * 10 ** (decibels / 20), 10 ** (decibels / 20)
    for _ in range(4):  # what the dips take away is given back
        need = [min(1.0, top / max(1.0, abs(v) * up)) for v in s]
        blocks = [min(need[i : i + reach]) for i in range(0, len(need), reach)]
        low = [min(blocks[max(0, i - 2) : i + 3]) for i in range(len(blocks))]
        low = [sum(low[max(0, i - 1) : i + 2]) / len(low[max(0, i - 1) : i + 2]) for i in range(len(low))]
        out = array.array("h")
        for i, v in enumerate(s):
            at = max(0.0, min(len(low) - 1.0, i / reach - 0.5))
            k = int(at)
            gain = low[k] + (low[min(k + 1, len(low) - 1)] - low[k]) * (at - k)
            out.append(int(max(-top, min(top, v * up * gain))))
        up *= want / math.sqrt(sum(v * v for v in out))
    return out


def radio(s):
    """The same words out of a small loudspeaker: neither lows nor highs, a little torn, as loud as before."""
    def loud(x):
        return math.sqrt(sum(v * v for v in x) / len(x)) or 1.0

    was = loud(s)
    x = [v / was for v in s]
    for hertz, high in ((450, True), (450, True), (2600, False), (2600, False)):
        k, low, out = 1 - math.exp(-2 * math.pi * hertz / RATE), 0.0, []
        for v in x:
            low += k * (v - low)
            out.append(v - low if high else low)
        x = out
    size = loud(x)
    x = [math.tanh(1.2 * v / size) for v in x]
    size = was / loud(x)
    return array.array("h", (max(-29000, min(29000, int(v * size))) for v in x))


def keep(name, s):
    if name.startswith("say_patrol_"):
        s = radio(s)  # who is only ever heard over the radio
    if name.startswith("say_"):  # a sound starts a little late, and the next line must not cut its end off
        s = s + array.array("h", bytes(int(0.2 * RATE) * 2))
    # Written under another name first, so that a run cut short leaves no half files.
    path = os.path.join(OUT, name + ".wav")
    with wave.open(path + ".part", "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(s.tobytes())
    os.replace(path + ".part", path)
    return len(s) / RATE


def make(job, again):
    name, voice, text = job
    seed = random.randrange(1 << 31) if again else 7
    return [(name, text, keep(name, tidy(ask(f"text-to-speech/{voice}", {"text": text, "seed": seed, "voice_settings": {"stability": 0.5}}))))]


def quiet(raw, start, end):
    """The middle of the last silence between two times, or the quietest moment, for a cut that takes nothing from the word before it."""
    s = array.array("h", raw[int(start * RATE) * 2 : int(end * RATE) * 2])
    if sys.byteorder == "big":
        s.byteswap()
    step = RATE // 100
    loud = [sum(v * v for v in s[i : i + step]) for i in range(0, len(s) - step, step)]
    if not loud:
        return end
    last = len(loud) - 1 - loud[::-1].index(min(loud))
    still = max(4 * min(loud), 60 * 60 * step)
    if min(loud) <= still:
        last = max(i for i, v in enumerate(loud) if v <= still)
    first = last
    while first > 0 and loud[first - 1] <= still:
        first -= 1
    return start + ((first + last) / 2 + 0.5) / 100


def talk(lines, wanted, again):
    """Records a whole scene and keeps the lines that are wanted."""
    body = {"inputs": [{"text": text, "voice_id": voice} for _, voice, text in lines], "seed": random.randrange(1 << 31) if again else 7}
    answer = json.loads(ask("text-to-dialogue/with-timestamps", body))
    raw, spans = base64.b64decode(answer["audio_base64"]), {}
    for part in answer["voice_segments"]:
        i = part["dialogue_input_index"]
        first, last = spans.get(i, (1e9, 0))
        spans[i] = (min(first, part["start_time_seconds"]), max(last, part["end_time_seconds"]))
    made, cuts, letters = [], [0.0], answer["alignment"]["character_start_times_seconds"]
    for i in range(1, len(lines)):
        # The times given are often early for the end of a line, and so is the one for the next line's first letter. Its second is right.
        second = next(p["character_start_index"] for p in answer["voice_segments"] if p["dialogue_input_index"] == i)
        said = "".join(answer["alignment"]["characters"])
        while said[second : second + 1] == "[":
            second = said.index("]", second) + 1
            second += len(said[second:]) - len(said[second:].lstrip())
        cuts.append(quiet(raw, spans[i - 1][1] - 0.05, max(spans[i][0] + 0.1, letters[min(second + 1, len(letters) - 1)] - 0.05)))
    cuts.append(len(raw) / 2 / RATE)
    for i, (name, _, text) in enumerate(lines):
        if name in wanted:
            s = tidy(raw[int(cuts[i] * RATE) * 2 : int(cuts[i + 1] * RATE) * 2])
            made.append((name, text, keep(name, louder(s, LOUDEST.get(name, LOUDER)) if text.startswith("[shouting") else s)))
    return made


def mouths(path):
    """How long a recording is, and for each twelfth of a second whether the mouth is open."""
    with wave.open(path) as f:
        s = array.array("h", f.readframes(f.getnframes()))
    if sys.byteorder == "big":
        s.byteswap()
    step = RATE // MOUTHS
    loud = [math.sqrt(sum(v * v for v in s[i : i + step]) / len(s[i : i + step])) for i in range(0, len(s), step)]
    top, shape = max(loud), ""
    for i, v in enumerate(loud):
        near = loud[max(0, i - 2) : i + 3]
        shape += "1" if v > 0.15 * top and v > 0.95 * sum(near) / len(near) else "0"
    return len(s) / RATE, shape


def main():
    args = sys.argv[1:]
    again = args[args.index("--again") + 1 :] if "--again" in args else []
    every, scenes = lines(), talks()
    known = {j[0] for j in every} | {j[0] for t in scenes for j in t}
    if set(again) - known:
        sys.exit("no such line: " + ", ".join(sorted(set(again) - known)))
    missing = set(again) or {n for n in known - WRITTEN if not os.path.exists(os.path.join(OUT, n + ".wav"))}
    jobs = [j for j in every if j[0] in missing]
    told = [t for t in scenes if any(j[0] in missing for j in t)]
    limit = next((int(a) for a in args if a.isdigit()), 0)
    if limit:
        jobs, told = jobs[:: max(1, len(jobs) // limit - 1) | 1][:limit], []
    print(f"{len(known)} recordings in all, {len(missing)} missing, about {sum(len(j[2]) for j in jobs) + sum(len(j[2]) for t in told for j in t)} credits at most, more for a voice that costs double")
    if "--make" not in args:
        return
    if not os.environ.get("ELEVENLABS_API_KEY"):
        sys.exit("ELEVENLABS_API_KEY is not set")
    os.makedirs(OUT, exist_ok=True)
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        work = [(t[0][0], pool.submit(talk, t, missing, bool(again))) for t in told] + [(j[0], pool.submit(make, j, bool(again))) for j in jobs]
        for name, done in work:
            try:
                for name, text, seconds in done.result():
                    print(f"{name:22} {seconds:4.1f} s  {'LONG, listen to it  ' if seconds > 1.5 + 0.11 * len(text.split('] ')[-1]) else ''}{text}", flush=True)
            except Exception as e:
                failed += 1
                print(f"{name:22} FAILED {e}", flush=True)
    os.makedirs(os.path.dirname(SPOKEN), exist_ok=True)
    with open(SPOKEN, "w", newline="\n") as f:
        for name in sorted({j[0] for t in scenes for j in t}):
            if os.path.exists(os.path.join(OUT, name + ".wav")):
                seconds, shape = mouths(os.path.join(OUT, name + ".wav"))
                f.write(f"{name} {seconds:.2f} {shape}\n")
    sys.exit(f"{failed} failed. Run it again for those." if failed else 0)


main()
