#!/opt/homebrew/bin/python3
"""Claude's (2026-12-27): the films to keep, out of the 3-minute master that render.py joined.

The master is decoded once into plain frames, and each frame is handed to the films it belongs to: the 3 minutes
again (smaller files than the master), the 1 minute and the 30 seconds (the frames cuts.json names: counted, so
that each is exactly as long as it says). ffmpeg's own select filter gave 3011 frames where 1799 were asked.

    finish.py             -> out/guyghtphone-timelapse-{3min,1min,30s}-1080p.mp4, and for the web out/web/{3min,1min,30s}.mp4
    finish.py 3min        -> that film alone (its two files); the others are not written
    finish.py 1min 30s    -> those two
    finish.py 10min       -> the 10 minutes (Kevin, 2026-12-29: "let's do a 10 minute cut of the timelapse too"): a master
                             of its own, work/master-10min.mp4 (more.py ten), less TEN_OUT; never made unless named
"""
import json, os, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK, OUT = os.path.join(HERE, "work"), os.path.join(HERE, "out")
W, H, FPS = 1920, 1080, 30
SIZE = W * H * 3 // 2

cuts = json.load(open(os.path.join(WORK, "cuts.json")))
# Days added at the films' end after he had watched them (Kevin, 2026-12-28: "add today's desklapse to the videos";
# add_day.py: work/cuts-add.json, and their frames in work/master-add.mp4). They follow the master's own frames, so
# nothing that was there moves: the master is read first, then the addition, and a frame's number goes on counting.
# 2026-12-29, "and include yesterday": the rest of the 28th likewise (more.py yesterday: cuts-add2.json, master-add2.mp4).
masters = [os.path.join(WORK, "master-3min-uncut.mp4")]
for more in ("", "2"):
    if os.path.exists(os.path.join(WORK, "cuts-add%s.json" % more)):
        added = json.load(open(os.path.join(WORK, "cuts-add%s.json" % more)))
        for key in ("180", "60", "30"):
            cuts[key] = cuts[key] + added[key]
        masters.append(os.path.join(WORK, "master-add%s.mp4" % more))
long = [tuple(p) for p in cuts["180"]]
place = {p: i for i, p in enumerate(long)}
# Left out after the master was looked through: stretches that boost.json now has at 0 but that were still in the
# master's choice (2026-12-16 22:45 to 2026-12-17 01:18: the bench was used for something else).
# The master file itself still has them; these films do not. cut.py leaves them out by itself at its next run.
OUT_AFTER = [("2026-12-16", "224504", "235959"), ("2026-12-17", "000000", "010014")]
skip = {i for i, (day, seg, frame) in enumerate(long) if any(day == d and a <= seg <= b for d, a, b in OUT_AFTER)}
# Kevin, 2026-12-27, having watched the 3 minutes: "let's shorten the part where I'm eating food (keep them in, just a
# few frames) in the 3 minute one, and take out the part where I'm filming the joystick closeups". Asked whether the
# two shorter films should have the same: "yes, same trims on the 1 minute and 30 second ones". So the trims are of
# all three; a shorter film has only some of KEPT (of the meal of 12-17 two frames each, of 12-22 five and three;
# the meal of 12-13 was in neither). Each line: the master's frames FIRST to LAST go, but for those in KEPT; then
# what FIRST and LAST are in the recordings. A master made anew has other frames at
# these places: the assert fails then, and nothing is cut.
TRIMS = [
    (1931, 1955, [1932, 1941, 1945, 1947, 1950], ("2026-12-13", "222526", 274), ("2026-12-13", "232113", 602)),  # a meal
    (3012, 3021, [3014, 3018, 3019], ("2026-12-17", "192737", 28), ("2026-12-17", "192737", 185)),  # a meal
    (4072, 4108, [4074, 4083, 4091, 4099, 4106], ("2026-12-22", "195821", 171), ("2026-12-22", "205824", 64)),  # a meal
    (4310, 4420, [], ("2026-12-23", "131827", 68), ("2026-12-23", "141005", 321)),  # the camera taken down for close-ups of the joystick
]
# 2026-12-29: EVERY frame of the three films was looked at for the first time (look.py's sheets of all 5165, six
# helpers and then each frame they named at full size), because one fully looked-at day (12-28) had two private
# stretches in it. Until then the 3 minutes had been looked at one frame in ten. These were in the films as published
# 12-27 and 12-28, and are out now; the lines are as TRIMS' (nothing kept).
PRIVATE = [
    (1888, 1888, [], ('2026-12-13', '214053', 235), ('2026-12-13', '214053', 235)),  # a phone lies by the panel with its screen lit
    (2361, 2361, [], ('2026-12-14', '203407', 235), ('2026-12-14', '203407', 235)),  # a handwritten note
    (2411, 2412, [], ('2026-12-15', '232122', 273), ('2026-12-15', '232122', 279)),  # a phone at the edge with its screen lit
    (3828, 3828, [], ('2026-12-20', '180932', 0), ('2026-12-20', '180932', 0)),  # the camera in another room, not on the bench: all the film had of 12-20
    (4194, 4196, [], ('2026-12-22', '215837', 384), ('2026-12-22', '215837', 414)),  # a head close under the lens, part of the face seen
    (4217, 4222, [], ('2026-12-22', '225906', 105), ('2026-12-22', '225906', 181)),  # a monitor on the bench shows a computer's screen
    (4621, 4652, [], ('2026-12-24', '091802', 31), ('2026-12-24', '091802', 482)),  # the camera turned off the bench
    (4989, 4989, [], ('2026-12-25', '114428', 249), ('2026-12-25', '114428', 249)),  # a phone held up with its screen lit
]
trim = set()
for a, b, kept, first, last in TRIMS + PRIVATE:
    assert long[a] == first and long[b] == last and all(a <= k <= b for k in kept), "the master is not the one these trims were made for"
    trim |= set(range(a, b + 1)) - set(kept)
want = {"3min": set(range(len(long))) - skip - trim, "1min": {place[tuple(p)] for p in cuts["60"]} - skip - trim, "30s": {place[tuple(p)] for p in cuts["30"]} - skip - trim}
want = {name: frames for name, frames in want.items() if not sys.argv[1:] or name in sys.argv[1:]}
# The 10 minutes: frames of its own master to leave out, found by looking at every one of them before it went anywhere
# (look.py: work/sheets/ten-*.jpg). (first, last, what first and last are in the recordings): as TRIMS, a master made
# anew fails the assert.
TEN_OUT = []
WEB = {"3min": ("960:540", "29"), "1min": ("1280:720", "27"), "30s": ("1280:720", "27"), "10min": ("854:480", "32")}  # (the 10 minutes at the 3 minutes' size and rate would be some 150 MB: GitHub takes no file over 100)
os.makedirs(os.path.join(OUT, "web"), exist_ok=True)


def encoder(path, more):
    return subprocess.Popen(["ffmpeg", "-v", "error", "-nostdin", "-f", "rawvideo", "-pix_fmt", "yuv420p", "-s", "%dx%d" % (W, H), "-r", str(FPS), "-i", "-"] + more + ["-pix_fmt", "yuv420p", "-movflags", "+faststart", "-an", "-y", path], stdin=subprocess.PIPE)


def make(masters, total, want):
    """The masters decoded one after another, each frame (numbered through them) handed to the films that want it;
    each film counted after. -> whether all of it is right."""
    files = lambda name: (os.path.join(OUT, "guyghtphone-timelapse-%s-1080p.mp4" % name), os.path.join(OUT, "web", name + ".mp4"))
    outs = {}
    for name in want:
        outs[name, "1080p"] = encoder(files(name)[0], ["-c:v", "libx264", "-preset", "medium", "-crf", "20"])
        outs[name, "web"] = encoder(files(name)[1], ["-vf", "scale=" + WEB[name][0], "-c:v", "libx264", "-preset", "slow", "-crf", WEB[name][1]])
    n, sent = 0, {name: 0 for name in want}
    for path in masters:
        master = subprocess.Popen(["ffmpeg", "-v", "error", "-nostdin", "-i", path, "-fps_mode", "passthrough", "-pix_fmt", "yuv420p", "-f", "rawvideo", "-"], stdout=subprocess.PIPE)
        while True:
            frame = master.stdout.read(SIZE)
            if len(frame) < SIZE:
                break
            for name in want:
                if n in want[name]:
                    outs[name, "1080p"].stdin.write(frame), outs[name, "web"].stdin.write(frame)
                    sent[name] += 1
            n += 1
        master.wait()
    for p in outs.values():
        p.stdin.close()
    bad = [k for k, p in outs.items() if p.wait()]
    print("the master%s: %d frames; sent: %s; encoders that failed: %s" % ("s" if len(masters) > 1 else "", n, sent, bad), flush=True)
    wrong = bool(bad) or n != total
    for name in want:
        for path in files(name):
            got = int(subprocess.run(["ffprobe", "-v", "error", "-count_frames", "-select_streams", "v:0", "-show_entries", "stream=nb_read_frames", "-of", "csv=p=0", path], capture_output=True, text=True).stdout.strip().strip(",") or 0)
            wrong = wrong or got != len(want[name])
            print("%-52s %5d frames (%5.1f s) %7.1f MB %s" % (os.path.basename(os.path.dirname(path)) + "/" + os.path.basename(path), got, got / FPS, os.path.getsize(path) / 1e6, "" if got == len(want[name]) else "<-- WRONG, wanted %d" % len(want[name])), flush=True)
    return not wrong


right = True
if want:
    print("left out of the master's %d frames: %d (%s); trimmed by hand, %d more" % (len(long), len(skip), "%d to %d" % (min(skip), max(skip)) if skip else "none", len(trim)), flush=True)
    print("making: %s" % ", ".join("%s %d frames" % (name, len(frames)) for name, frames in want.items()), flush=True)
    right = make(masters, len(long), want)
if "10min" in sys.argv[1:]:
    ten = [tuple(p) for p in json.load(open(os.path.join(WORK, "cuts-10min.json")))]
    import more  # (its OUT: what is never in a film, by its place in the recordings; the master was chosen before some of it was known)
    gone = {i for i, p in enumerate(ten) if any(a <= p <= b for a, b in more.OUT)}
    for a, b, first, last in TEN_OUT:
        assert ten[a] == first and ten[b] == last, "the 10-minute master is not the one TEN_OUT was made for"
        gone |= set(range(a, b + 1))
    print("making: 10min %d frames (%d of its master's %d left out)" % (len(ten) - len(gone), len(gone), len(ten)), flush=True)
    right = make([os.path.join(WORK, "master-10min.mp4")], len(ten), {"10min": set(range(len(ten))) - gone}) and right
sys.exit(0 if right else 1)
