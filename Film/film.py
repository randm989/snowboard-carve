"""Runs the game over a film script and makes a video of the pictures. Film.bat finds the engine and calls this:

    film.py ENGINE SCRIPT.film [--look] [--window] [--keep]

--look    a quick contact sheet, one picture in 20, instead of the video
--window  films in a window, if a machine can't draw without one
--keep    leaves the single pictures in Saved/Films/<clip>
"""
import math
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FILMS = ROOT / "Saved" / "Films"


def settings(text):
    """The words of the film lines. The game itself says what is wrong with a script."""
    found = {"clip": "clip", "size": "1080x1920", "fps": "60"}
    for line in text.splitlines():
        words = line.split("#")[0].split()
        if words and words[0] == "film":
            found.update(w.split("=", 1) for w in words[1:] if "=" in w)
    return found


def find_ffmpeg():
    here = [shutil.which("ffmpeg"), *map(str, (ROOT / "Saved" / "ffmpeg").rglob("ffmpeg.exe"))]
    here += map(str, Path(os.environ.get("LOCALAPPDATA", ROOT / "none")).glob("Microsoft/WinGet/Packages/*FFmpeg*/**/ffmpeg.exe"))
    return next((f for f in here if f), None)


def commit():
    said = subprocess.run(["git", "-C", str(ROOT), "rev-parse", "--short", "HEAD"], capture_output=True, text=True)
    return said.stdout.strip() or "unknown"


def main():
    options = {a for a in sys.argv[3:] if a.startswith("--")}
    if len(sys.argv) < 3 or options - {"--look", "--window", "--keep"}:
        sys.exit(__doc__)
    engine, script = Path(sys.argv[1]), Path(sys.argv[2]).resolve()
    text = script.read_text(encoding="utf-8")
    look = "--look" in options
    said = settings(text)
    clip = said["clip"] + ("-look" if look else "")
    if not re.fullmatch(r"[\w-]+", clip) or not re.fullmatch(r"\d+x\d+", said["size"]) or not said["fps"].isdigit():
        sys.exit("Check clip=, size= and fps= in the script.")
    ffmpeg = find_ffmpeg()
    if not ffmpeg:
        print("No ffmpeg found, so only pictures will come out. To get it: winget install Gyan.FFmpeg")

    # The later word wins, so a quick look is the same script with a line more. It stays beside the script, where the ride is looked for.
    run = script.with_name(f".{clip}.run.film")
    run.write_text(text + f"\nfilm clip={clip}" + (" every=20 sharp=100" if look else "") + "\n", encoding="utf-8")
    width, height = said["size"].split("x")
    log = FILMS / f"{clip}.log"
    FILMS.mkdir(parents=True, exist_ok=True)
    command = [str(engine / "Engine/Binaries/Win64/UnrealEditor.exe"), str(ROOT / "SnowboardCarve.uproject"), "-game",
               "-windowed" if "--window" in options else "-RenderOffscreen", f"-ResX={width}", f"-ResY={height}", "-ForceRes",
               "-nosound", "-nofilm", "-nosplash", "-unattended", f"-film={run}", f"-abslog={log}"]
    began = time.time()
    try:
        subprocess.run(command, env={k: v for k, v in os.environ.items() if k != "HEELSIDE_PICTURE"}, timeout=6 * 3600)
    finally:
        run.unlink(missing_ok=True)
    lines = log.read_text(encoding="utf-8", errors="replace").splitlines() if log.exists() and log.stat().st_mtime >= began - 2 else []
    for line in lines:
        if "Film: " in line and "Film: picture " not in line:
            print(line[line.index("Film: "):])
    if not any("Film: done" in line for line in lines):
        sys.exit(f"No film. The game's log: {log}")

    pictures = FILMS / clip
    if not ffmpeg:
        print(f"The pictures are in {pictures}")
        return
    count = len(list(pictures.glob("*.png")))
    read = [ffmpeg, "-y", "-v", "error", "-framerate", said["fps"], "-i", str(pictures / "%06d.png")]
    if look:
        out = FILMS / f"{clip}.jpg"
        across = 8 if int(height) > int(width) else 4
        subprocess.run(read + ["-vf", f"scale={2400 // across}:-2,tile={across}x{math.ceil(count / across)}", "-frames:v", "1", "-q:v", "3", str(out)], check=True)
    else:
        level = next((m.group(1) for line in lines if (m := re.search(r"Film: level (\S+)", line))), "ride")
        out = FILMS / f"{clip}_{level}_{commit()}.mp4"
        subprocess.run(read + ["-vf", "scale=out_color_matrix=bt709:out_range=tv:flags=accurate_rnd+full_chroma_int,format=yuv420p",
                               "-c:v", "libx264", "-preset", "slow", "-crf", "13", "-maxrate", "50M", "-bufsize", "100M",
                               "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-color_range", "tv",
                               "-movflags", "+faststart", str(out)], check=True)
        shutil.copy(pictures / "times.csv", out.with_suffix(".times.csv"))
        for ride in pictures.glob("part*.ride"):  # what was played, for the sound
            shutil.copy(ride, out.with_name(f"{out.stem}.{ride.name}"))
    if "--keep" not in options:
        shutil.rmtree(pictures)
    print(f"{out} from {count} pictures, {time.time() - began:.0f} s")


if __name__ == "__main__":
    main()
