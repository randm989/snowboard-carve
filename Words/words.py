# Finds the words players read or hear, has Gemini reword them, and puts the chosen ones back into the code.
#   python Words/words.py list            writes Words/now.json
#   python Words/words.py ask             sends them to Gemini and writes Words/gemini.json (key in GEMINI_API_KEY)
#   python Words/words.py put new.json    puts {"file|old words": "new words"} into the code
# Only "ask" needs a key, and nothing but Python.
import glob, json, os, re, sys, time, urllib.error, urllib.request

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
CORE = "BoardSim/core/"
TOKEN = re.compile(r'//[^\n]*|/\*.*?\*/|\'(?:\\.|[^\'\\\n])\'|"((?:\\.|[^"\\\n])*)"', re.S)
FILES = {
    "voices": ["VoiceLines.h"],
    "lessons": ["Lessons.h"],
    "levels": ["Courses.h"] + sorted("levels/" + os.path.basename(f) for f in glob.glob(os.path.join(ROOT, CORE, "levels", "*.h"))),
    "missions": ["missions/List.h", "Missions.h"],
    "menus": ["GameUi.h", "Coach.h", "SavedSpot.h", "RideCamera.h", "Trials.h", "Together.h", "../../Source/SnowboardCarve/RideTogether.cpp"],
}
# Never changed: they are looked up, saved with the player's stars and times, or painted into pictures.
KEYS = set("Up Down Left Right Enter SpaceBar Escape BackSpace Tab LeftMouseButton RightMouseButton One Two Three Four Five Six Seven Eight Nine Zero LeftShift RightShift LeftControl RightControl Comma Period Semicolon Slash Apostrophe LeftBracket RightBracket Space Esc Backspace Shift Ctrl Cross Square Triangle Circle Options Heelside Goofy Regular Lessons Levels Missions Friends Settings Map star. key. time. mission. Juno Pip Sam Rook Isa Bram Joey".split()) | {"Right shift", "Right ctrl", "left stick", "right stick", "[left stick]", "[right stick]", "D-pad up"}


def strings(path):
    text = open(os.path.join(ROOT, path), encoding="utf-8").read()
    names = set()
    if path.endswith("Lessons.h"):
        names = set(re.findall(r'^            \{"([^"]+)", "[^"]+", "[^"]+",\s*$', text, re.M))
    if path.endswith("Courses.h"):
        names = set(re.findall(r'\{CourseId::\w+, "[^"]+", "([^"]+)"', text))
    for m in TOKEN.finditer(text):
        s = m.group(1)
        start = text.rfind("\n", 0, m.start()) + 1
        if s is None or text[start:].lstrip().startswith("#") or s in KEYS or s in names or s.startswith("Riding together: "):
            continue
        if not (re.search(r"[a-z] [A-Za-z\[{]", s) or re.match(r"[A-Z][a-z]", s) or re.search(r"[a-z] ?[.!?]$", s) or re.search(r"^ [a-z]+", s)):
            continue
        yield m.start(1), m.end(1), s, text


def listed():
    out = {}
    for group, files in FILES.items():
        for f in files:
            seen, path = set(), os.path.normpath(CORE + f).replace("\\", "/")
            for a, b, s, text in strings(path):
                if s in seen or (group == "voices" and (text[a - 2] != " " or text[b + 1] != "}")):
                    continue
                seen.add(s)
                left, right = text.rfind("\n", 0, a) + 1, text.find("\n", b)
                code = text[max(left, a - (60 if group == "voices" else 170)) : min(right, b + (2 if group == "voices" else 90))].strip()
                out.setdefault(group, []).append({"id": f"{path}|{s}", "code": code})
    return out


BRIEF = """You are a game writer who has snowboarded for twenty years. The game is "Heelside", a quiet, physical snowboarding game about edge control and balance, for people who love riding. No tricks or scores to speak of: the pleasure is learning a carve and then feeling it. The look is ink on warm paper; the mood is a mellow day on the hill.

The owner's complaint: "some of the language feels very robotic or artificial compared to the kind of language that you'd expect to see in snowboarding or video game type communities". Reword it so it sounds like a real person who rides: the friend who taught you, a good instructor, a rider on the chair next to you, a well-loved indie game's menus.

HOW IT SHOULD SOUND
- Plain, warm, short, spoken. Contractions. Real rider words where a rider would really use them: heelside, toeside, wash out, catch an edge, scrub speed, sketchy, flat base, linked turns, side-slip, switch, corduroy, pow, last chair, lap, drop in, bail, slam, send it, steezy (sparingly).
- Not a parody. No "shred the gnar", "dude" or "bro" in every line, no hype, no exclamation marks in instructions, no emoji. Quiet dry humour is welcome, corny jokes are not.
- Avoid what gives machine writing away: neat paired sentences ("X does this. Y does that."), poetic abstractions ("asks nothing of you"), aphorisms at the end, "not X but Y", lists of three, stiff full forms, words nobody says out loud ("somebody has gone home" for a player who left).
- Common menu words should be the ones players know from other games (Resume, Restart, Quit, Controls and so on).
- If a line is already good, return it unchanged. Do not change for the sake of it.

HARD RULES
1. Everything in {braces}, every %d %s %.1f %% and every \\" or [Button] stays exactly as it is, and in the same order. {Lean}, {Turn} with a capital start a sentence.
2. Riding instructions must stay physically the same: same edge, same direction, same amount (lightly, harder, a touch), same order of steps. When the original says "then", keep "then". Do not add advice that isn't there. "Heels"/"toes" must never be swapped, and "uphill"/"downhill" neither.
3. About the same length as the original or shorter. Text has to be read while moving, and must fit its place. Never more than 15% longer, except that very short labels may grow by a few letters.
4. Printable ASCII only: straight quotes, no dashes other than a hyphen, no ellipsis character. No em-dash substitutes such as " - ".
5. Some items are pieces that code glues together, seen in "code". Keep their leading and trailing spaces, and make sure the glued sentence still reads right in every combination.
6. Don't rename places, people, levels or lessons. Don't use "Heelside" as a pun.
"""
ABOUT = {
    "voices": """These are SPOKEN lines, shouted or muttered by other riders on the hill and recorded by voice actors. "code" gives who (Manner), when (Say), the mood it needs (Feel) and the direction to the actor. Manners: Keen = reckless, straightlines everything, stoked. Mellow = older, experienced, calm carver. Worrier = careful, anxious. Learner = first days on a board. Showy = show-off park rider, mostly about themselves, likeable. Teacher = instructor with a class.
Moments: Fell = the player just crashed nearby; Up = the player got back up; Spin = player landed a spin; Half = player landed a 180; Air = player got air; Startled = player passed too close; Bumped = player crashed into them; Tumble = they fell themselves; OnLeft/OnRight = about to pass on that side (must keep left or right); Hello = passing or stopped nearby; Waiting = waiting for a friend up the hill; Arrived = the friend caught up; Reply = the friend's answer to that; SetOff = starting down again; Landed = they landed a jump; Lesson = teacher calling back to the class.
These lines are heard over and over, so understated beats wacky. At most about 9 words. They must work for any player (no "man", "girl", "bro") and read naturally out loud. Family friendly: no swearing beyond "hell" or "damn", and those rarely. Within a manner no two lines should start the same way or lean on the same word. Give each manner a distinct way of talking.""",
    "lessons": """These are the riding lessons. A plan has a title (not shown to you, fixed), a few words on what it is about, a closing line shown when it is passed, then steps: a short prompt and a longer first instruction. The rest are corrections shown while riding, and what went wrong after a fall. What the braces become: {edge} -> "heels [L2]" or "toes [R2]", {other} the opposite, {hill} the one on the uphill side; so "your {edge}" reads "your heels [L2]", and "Light {edge}." reads "Light heels [L2].". {lean}/{away} -> "lean left [left stick]"; {turn}/{far}/{back}/{wind} -> "twist right [right stick]"; {sit}/{rise}/{front}/{rear} -> only a control such as "[right stick] up"; {jump}/{up} -> a button such as "[Cross]". So {lean} and {turn} are verbs, and {edge} is a noun for the feet: you press it, weight it, ease off it. Use the same words for the same action all through, so a beginner isn't guessing: a correction is read in under a second.""",
    "levels": """Level blurbs for the menu (what it teaches in a few words, then one line about it), then for each stretch of each level its name and a one-line hint shown while riding it.""",
    "missions": """Short missions. who = who is speaking, before = what they say to you first, goal = the plain objective, after = what is said when you make it, lost = shown when you don't. These are the only story in the game, so the people should sound like people. Then the status and warning lines from the code that runs them.""",
    "menus": """Menus, settings, the cards after a fall or a finish, first-time explanations, camera names, switches for new features, and notes when riding with friends online. Coach.h glues together advice after a fall such as "A little less lean over your toes [left stick] and more weight on your heels [L2] would have held it."; keep its pieces glueable.""",
}


def call(url, body=None):
    for wait in (3, 10, 30, None):
        r = urllib.request.Request("https://generativelanguage.googleapis.com/v1beta/" + url, json.dumps(body).encode() if body else None,
                                   {"x-goog-api-key": os.environ["GEMINI_API_KEY"], "Content-Type": "application/json"})
        try:
            return json.load(urllib.request.urlopen(r, timeout=600))
        except urllib.error.HTTPError as e:
            if wait is None or e.code not in (429, 500, 503):
                sys.exit(f"{e.code}: {e.read()[:500]}")
        time.sleep(wait)


def newest():
    names = [m["name"] for m in call("models?pageSize=1000")["models"] if "generateContent" in m.get("supportedGenerationMethods", [])]
    pro = [(float(v[1]), "preview" not in n, n) for n in names if (v := re.fullmatch(r"models/gemini-(\d+(?:\.\d+)?)-pro(-preview)?", n))]
    print("Pro models:", sorted(pro))
    return max(pro)[2]


def ask(only):
    every = json.load(open(os.path.join(ROOT, "Words", "now.json"), encoding="utf-8"))
    path = os.path.join(ROOT, "Words", "gemini.json")
    done = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
    model = os.environ.get("GEMINI_MODEL") or newest()
    print("using", model)
    shape = {"type": "ARRAY", "items": {"type": "OBJECT", "properties": {"n": {"type": "INTEGER"}, "new": {"type": "STRING"}, "other": {"type": "STRING"}}, "required": ["n", "new", "other"]}}
    for group, items in every.items():
        if only and group not in only:
            continue
        for start in range(0, len(items), 150):
            part = items[start : start + 150]
            table = [{"n": i, "words": it["id"].split("|", 1)[1], "code": it["code"]} for i, it in enumerate(part)]
            text = BRIEF + "\nTHIS PART\n" + ABOUT[group] + '\n\nFor every item return n, "new" (your best version, or the original if it is good) and "other" (a second, clearly different version that obeys the same rules). Return every n once.\n\n' + json.dumps(table, ensure_ascii=False)
            answer = call(f"{model}:generateContent", {"contents": [{"parts": [{"text": text}]}], "generationConfig": {"responseMimeType": "application/json", "responseSchema": shape, "maxOutputTokens": 65000}})
            rows = json.loads("".join(p.get("text", "") for p in answer["candidates"][0]["content"]["parts"] if not p.get("thought")))
            for r in rows:
                if 0 <= r["n"] < len(part):
                    done[part[r["n"]]["id"]] = [r["new"], r["other"]]
            json.dump(done, open(path, "w", encoding="utf-8"), indent=0, ensure_ascii=False)
            print(group, start, "sent", len(part), "back", len(rows), answer.get("usageMetadata", {}).get("totalTokenCount"), "tokens", flush=True)


def put(chosen):
    new = json.load(open(chosen, encoding="utf-8"))
    files, bad = {}, 0
    marks = lambda s: re.findall(r"\{[^}]*\}|%[\d.]*[a-z%]|\[[^\]]*\]", s)
    for key, words in new.items():
        path, old = key.split("|", 1)
        if words == old:
            continue
        if not words.isascii() or marks(words) != marks(old) or re.search(r'(?<!\\)"', words):
            print("BREAKS THE RULES", key, "->", words); bad += 1
        files.setdefault(path, {})[old] = words
    if bad:
        sys.exit(1)
    for path, change in files.items():
        full, used = os.path.join(ROOT, path), set()
        text = open(full, encoding="utf-8", newline="").read()
        def swap(m):
            s = m.group(1)
            if s not in change:
                return m.group(0)
            used.add(s)
            return '"' + change[s] + '"'
        out = TOKEN.sub(swap, text)
        for s in set(change) - used:
            print("NOT FOUND", path, s)
        open(full, "w", encoding="utf-8", newline="").write(out)
        print(path, len(used))


if __name__ == "__main__":
    what = sys.argv[1] if len(sys.argv) > 1 else ""
    if what == "list":
        every = listed()
        json.dump(every, open(os.path.join(ROOT, "Words", "now.json"), "w", encoding="utf-8"), indent=0, ensure_ascii=False)
        print({g: len(v) for g, v in every.items()})
    elif what == "ask":
        ask(sys.argv[2:])
    elif what == "put":
        put(sys.argv[2])
    else:
        sys.exit("list, ask or put")
