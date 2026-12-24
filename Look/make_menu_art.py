# Has the menu pictures painted by Recraft: one for each level, and the name of the game in ink. They may be used in
# the game but stay out of this public repository, so they go to SourceArt/menu, which git ignores.
# The style comes from six frames of the opening film, so the menus look like the film.
# Needs Python, the key in RECRAFT_API_KEY, and ffmpeg (or `pip install imageio-ffmpeg`):
#   python Look/make_menu_art.py                        says what is missing and what it would cost, and makes nothing
#   python Look/make_menu_art.py --make powder gully    makes these
#   python Look/make_menu_art.py --make                 makes all that are missing
#   python Look/make_menu_art.py --make --again gully   makes these afresh, beside the ones there are
import base64
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
FILM = os.environ.get("FILM", os.path.join(HERE, "..", "Content", "Movies", "Opening.mp4"))
OUT = os.path.join(HERE, "..", "SourceArt", "menu")
API = "https://external.api.recraft.ai/v1"
FRAMES = (4.5, 24, 44, 60, 65, 72)  # s into the film
TAKES = 2  # of each, to pick from
PRICE = 0.035  # dollars a picture, 2026-10

RIDER = "one snowboarder in black clothes with a knitted bobble hat and a long rust red scarf, standing sideways on one black snowboard with both boots strapped to it"
ALWAYS = ("Loose sumi-e ink wash painting on warm beige paper: wet blots, dry brush, ragged edges, deep black against pale grey. "
          "The snow is bare paper. The scarf is the only colour. Calm and sparse. Everything that matters lies in the middle third of the height, "
          "and all four edges fade out to empty paper. No text, no lettering, no signature, no seal, no frame.")
LEVELS = {
    "bunny-hill": f"A wide, gentle beginners' slope with a slow chairlift along one side and a few far pines. Small in the middle, {RIDER}, gliding straight and a little unsure.",
    "falling-leaf": f"A snowy slope seen from the front, with a zigzag trail drifting left and right down it like a falling leaf. At its end {RIDER}, sliding sideways with the board across the hill. A single dry leaf in the air.",
    "long-carve": f"A broad smooth slope with one long, thin S-shaped track of linked turns winding down it. At its end {RIDER}, leaning far into a carved turn, seen from the side.",
    "frost": f"A frozen slope early in the morning, with dark, glassy patches of ice in the snow and pines white with frost. {RIDER}, standing very still and upright as the board crosses the ice.",
    "cat-track": f"A narrow snow road cut along a steep mountainside, a dark drop into the valley on one side and rock on the other. {RIDER}, small, riding along the road away from us.",
    "gully": f"A deep natural gully between two high curved walls of snow, like a half pipe. {RIDER}, high up on one wall in a sweeping turn, the track running from wall to wall.",
    "boarder-cross": f"A snowboard cross course: high banked turns of snow, one after another, with round rollers between them and small marker flags. {RIDER}, crouched low in a banked turn.",
    "tree-run": f"A dense forest of tall black pines heavy with snow, and one narrow carved track winding between the trunks. {RIDER}, small, weaving through.",
    "powder": f"Bottomless powder snow. {RIDER}, waist deep and leaning back, the nose of the board rising out of a great wave of snow that breaks around them.",
    "park": f"A snowboard park: long low metal boxes on the left and a snow jump on the right. {RIDER}, sliding along a box on a flat board, arms calm.",
    "wall": f"A very steep, high wall of snow between black cliffs, seen from below so that it towers. {RIDER}, tiny, scraping sideways down it with a plume of snow.",
    "big-park": f"A huge snow jump with a steep lip and a long sloped landing, and a halfpipe further down the hill. {RIDER}, high in the air above the jump, knees bent and board level.",
    "top-to-bottom": f"A whole mountain from its sharp summit to a small lodge with a smoking chimney at the foot, and one long track winding all the way down. {RIDER}, very small, near the top.",
    "mountain": f"A vast mountain range with a valley, an open bowl and a forest of giant pines, in mist. {RIDER}, tiny on a ridge with their back to us, looking out over it.",
    "impossible": f"An impossible, dreamlike place: ribbons of snow hanging in the empty air, twisting and looping over themselves, and diving through a hole in a floating hill. {RIDER}, riding upside down through the top of a loop.",
}
TITLE = ('The single word "Heelside" hand lettered in very wet black sumi ink with one big worn brush: a fast, slanted, connected script, thick and thin, '
         "with dry bristle streaks and a few small splashes. Under it one long curved stroke of rust red ink, thinning to a dry tail, like the track of a snowboard "
         "in a heelside turn. Centred on plain warm beige paper with wide empty margins. No other words, no picture, no seal, no frame.")


def ask(path, body=None, kind="application/json"):
    for wait in (3, 10, 30, None):
        request = urllib.request.Request(API + path, body, {"Authorization": "Bearer " + os.environ["RECRAFT_API_KEY"], "Content-Type": kind, "User-Agent": "Mozilla/5.0"})
        try:
            with urllib.request.urlopen(request, timeout=240) as answer:
                return json.load(answer)
        except urllib.error.HTTPError as e:
            if wait is None or e.code not in (429, 502, 503):  # these were turned away before any work was done
                raise RuntimeError(f"{e.code}: {e.read()[:400]}")
        time.sleep(wait)


def frames(folder):
    tool = shutil.which("ffmpeg")
    if not tool:
        import imageio_ffmpeg
        tool = imageio_ffmpeg.get_ffmpeg_exe()
    for i, at in enumerate(FRAMES):
        path = os.path.join(folder, f"{i}.png")
        subprocess.run([tool, "-v", "error", "-y", "-ss", str(at), "-i", FILM, "-frames:v", "1", path], check=True)
        yield path


def style():
    """Made once and then remembered."""
    kept = os.path.join(OUT, "style.txt")
    if os.path.exists(kept):
        return open(kept).read().strip()
    mark, body = uuid.uuid4().hex, b""
    with tempfile.TemporaryDirectory() as folder:
        for name, value in (("model", "recraftv4_styles"), ("match", "precise")):
            body += f'--{mark}\r\nContent-Disposition: form-data; name="{name}"\r\n\r\n{value}\r\n'.encode()
        for i, path in enumerate(frames(folder)):
            body += f'--{mark}\r\nContent-Disposition: form-data; name="file{i + 1}"; filename="{i}.png"\r\nContent-Type: image/png\r\n\r\n'.encode() + open(path, "rb").read() + b"\r\n"
    made = ask("/styles", body + f"--{mark}--\r\n".encode(), f"multipart/form-data; boundary={mark}")["id"]
    with open(kept, "w") as f:
        f.write(made)
    return made


def takes(name):
    return [p for p in glob.glob(os.path.join(OUT, name + "-*.png")) if re.fullmatch(re.escape(name) + r"-\d+\.png", os.path.basename(p))]


def make(name):
    if name == "title":
        wish = {"prompt": TITLE, "model": "recraftv4_1", "size": "2:1", "n": 2 * TAKES}
    else:
        wish = {"prompt": LEVELS[name] + " " + ALWAYS, "model": "recraftv4_styles", "style_id": style(), "style_match": "precise", "size": "16:9", "n": TAKES}
    answer = ask("/images/generations", json.dumps({**wish, "response_format": "b64_json", "image_format": "png"}).encode())
    first = 1 + max((int(re.search(r"-(\d+)\.png$", p)[1]) for p in takes(name)), default=0)
    for i, picture in enumerate(answer["data"]):
        with open(os.path.join(OUT, f"{name}-{first + i}.png"), "wb") as f:
            f.write(base64.b64decode(picture["b64_json"]))
    print("made ", name, len(answer["data"]), "credits", answer.get("credits"))


def main():
    names = [a for a in sys.argv[1:] if not a.startswith("--")]
    everything = ["title", *LEVELS]
    wrong = [n for n in names if n not in everything]
    if wrong:
        sys.exit(f"No such picture: {' '.join(wrong)}. There are {' '.join(everything)}.")
    os.makedirs(OUT, exist_ok=True)
    wanted = [n for n in names or everything if "--again" in sys.argv or not takes(n)]
    count = sum(2 * TAKES if n == "title" else TAKES for n in wanted)
    print(f"{len(wanted)} to make, {count} pictures, about ${count * PRICE + 0.005:.2f}: {' '.join(wanted)}")
    if "--make" not in sys.argv:
        return
    print("credits before", ask("/users/me").get("credits"))
    failed = 0
    for name in wanted:
        try:
            make(name)
        except Exception as e:
            failed += 1
            print("FAIL ", name, e)
    print("credits after", ask("/users/me").get("credits"))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
