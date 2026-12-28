# Looks at the clip that clip-check.cpp made: size, colours, and whether each beep still comes with its flash. Needs ffmpeg.
#   clip-look.py <clip.mp4>
import array, json, subprocess, sys

file, bad = sys.argv[1], 0
def check(ok, what):
    global bad
    bad += not ok
    print("pass " if ok else "FAIL ", what)
def run(*words):
    return subprocess.run(words, capture_output=True, check=True).stdout

about = json.loads(run("ffprobe", "-v", "error", "-show_streams", "-of", "json", file))["streams"]
video = next(s for s in about if s["codec_type"] == "video")
sound = next(s for s in about if s["codec_type"] == "audio")
check((video["codec_name"], video["width"], video["height"]) == ("h264", 1600, 900), f"{video['codec_name']} {video.get('profile')} {video['width']}x{video['height']}, {video['avg_frame_rate']} a second, starts at {video['start_time']}")
check(sound["codec_name"] == "aac" and sound["channels"] == 2, f"{sound['codec_name']} {sound['sample_rate']}, starts at {sound['start_time']}")
check(abs(float(video["duration"]) - float(sound["duration"])) < 0.15, f"pictures for {video['duration']} s, sound for {sound['duration']} s")

times = [float(p["pts_time"]) for p in json.loads(run("ffprobe", "-v", "error", "-select_streams", "v", "-show_entries", "frame=pts_time", "-of", "json", file))["frames"]]
small = 160 * 90 * 3
raw = run("ffmpeg", "-v", "error", "-i", file, "-an", "-fps_mode", "passthrough", "-vf", "scale=160:90:flags=neighbor", "-pix_fmt", "rgb24", "-f", "rawvideo", "-")
pictures = [raw[i:i + small] for i in range(0, len(raw), small)]
check(len(pictures) == len(times), f"{len(pictures)} pictures")
def common(picture):  # the ground and the bar
    counts = {}
    for i in range(0, small, 3):
        counts[picture[i:i + 3]] = counts.get(picture[i:i + 3], 0) + 1
    return max(counts, key=counts.get)
grounds = [common(p) for p in pictures]
lit = [g[0] > 200 for g in grounds]
grey = grounds[lit.index(False)]
check(all(abs(c - 128) <= 4 for c in grey), f"grey 128 comes back as {tuple(grey)}")
bar = min((pictures[lit.index(False) + 3][i:i + 3] for i in range(small // 2 // 480 * 480, small // 2 // 480 * 480 + 480, 3)), key=lambda c: abs(c[0] - 200) + abs(c[1] - 100) + abs(c[2] - 30))
check(all(abs(a - b) <= 8 for a, b in zip(bar, (200, 100, 30))), f"orange 200, 100, 30 comes back as {tuple(bar)}")
flashes = [times[i] for i in range(1, len(lit)) if lit[i] and not lit[i - 1]]

heard = array.array("h", run("ffmpeg", "-v", "error", "-i", file, "-vn", "-ac", "1", "-ar", "48000", "-f", "s16le", "-"))
loud = [max(map(abs, heard[i:i + 240])) > 3000 for i in range(0, len(heard) - 240, 240)]
beeps = [i * 0.005 for i in range(1, len(loud)) if loud[i] and not loud[i - 1]]
off = [min((b - f for b in beeps), key=abs) for f in flashes] if beeps else [9]
check(len(flashes) >= 4 and max(map(abs, off)) < 0.08, "beeps after their flashes by " + ", ".join(f"{o * 1000:.0f}" for o in off) + " ms")
sys.exit(bad > 0)
