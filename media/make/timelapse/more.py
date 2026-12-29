#!/opt/homebrew/bin/python3
"""Claude's (2026-12-29): more of the timelapse, with nothing that is in the films moved.

Kevin, 2026-12-29: "let's do a 10 minute cut of the timelapse too. and make the day things show for every day."
"and include yesterday".

    more.py remark      the two masters rendered again from the SAME frames (work/cuts.json, work/cuts-add.json),
                        the day mark now on every frame (render.py's shape has why it was not). The masters as
                        they were: work/before-marks/.
    more.py yesterday   the rest of 2026-12-28 (from 02:01, where the films ended) at the films' end, by add_day.py's
                        rules: work/cuts-add2.json, work/master-add2.mp4. finish.py reads them after the others.
    more.py ten         the 10 minutes: 18,000 frames at equal steps of weight along the whole build (cut.py's rule
                        and its weights, days balanced), chosen afresh: work/cuts-10min.json, work/master-10min.mp4.
                        What the 3 minutes had cut by hand is cut here by its place in the recordings (OUT, MEALS).
    more.py --check     the choosing's rules, with made-up picks

cut.py and `add_day.py DAY` are NOT run for any of this: the first writes cuts.json anew (every film re-picked),
the second cuts-add.json (the 81 frames the films have of the 28th re-picked).
"""
import json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
WORK = os.path.join(os.path.dirname(HERE), "work")
FIRST, LAST, FPS, RUN = "2026-12-11", "2026-12-28", 30, 45
# Never in a film, by place in the recordings: (day, segment, frame) to (day, segment, frame), both ends in.
# add_day.py's OUT (the phone with a conversation on it, the pencilled sheet), and the camera off its arm for
# close-ups of the joystick on 12-23 (finish.py's TRIMS has it by the 3-minute master's frames).
OUT = [(("2026-12-27", "175342", 370), ("2026-12-27", "175342", 402)), (("2026-12-27", "185342", 0), ("2026-12-27", "185342", 12)),
       (("2026-12-27", "185342", 33), ("2026-12-27", "185342", 86)), (("2026-12-27", "215450", 125), ("2026-12-27", "215450", 200)),
       (("2026-12-23", "131827", 68), ("2026-12-23", "141005", 321)),
       # 2026-12-28, from the sheets of every sampled frame and then every frame about each (work/sheets/samples-12-28-*,
       # y-*): 10:06, a phone lies beside the panel with its screen lit; 14:07 to 15:10, printed labels and papers lie
       # on the bench.
       (("2026-12-28", "100606", 79), ("2026-12-28", "100606", 115)), (("2026-12-28", "140714", 122), ("2026-12-28", "151057", 52)),
       # 2026-12-29, found in the three films when every frame of them was looked at (finish.py's PRIVATE has them by the
       # master's frames and says what each is). Here from the frame after the last clean one chosen before to the frame
       # before the next clean one: what lies between was never seen.
       (("2026-12-13", "214053", 153), ("2026-12-13", "214053", 293)), (("2026-12-14", "203407", 204), ("2026-12-14", "203407", 265)),
       (("2026-12-15", "232122", 269), ("2026-12-15", "232122", 283)), (("2026-12-20", "000000", 0), ("2026-12-20", "999999", 0)),
       (("2026-12-22", "215837", 373), ("2026-12-22", "215837", 431)), (("2026-12-22", "225906", 92), ("2026-12-23", "000007", 39)),
       (("2026-12-24", "091802", 0), ("2026-12-24", "101411", 19)), (("2026-12-25", "114428", 227), ("2026-12-25", "114428", 269))]
# A meal on the bench: so many frames of it stay, spread over it (Kevin, 2026-12-27: "keep them in, just a few frames").
MEALS = [(("2026-12-13", "222526", 274), ("2026-12-13", "232113", 602), 5), (("2026-12-17", "192737", 28), ("2026-12-17", "192737", 185), 3),
         (("2026-12-22", "195821", 171), ("2026-12-22", "205824", 64), 5), (("2026-12-27", "175342", 353), ("2026-12-27", "175342", 363), 2),
         (("2026-12-28", "010047", 153), ("2026-12-28", "010047", 178), 2), (("2026-12-28", "161748", 8), ("2026-12-28", "171824", 4), 2)]


def weights():
    """cut.py's rows (day, segment, frames, weight per frame) to LAST, with OUT at nothing."""
    import cut
    rows = [r for r in cut.load(FIRST) if r[0] <= LAST]
    for a, b in OUT:
        for day, seg, n, w in rows:
            if a[:2] <= (day, seg) <= b[:2]:
                w[a[2] if (day, seg) == a[:2] else 0:(b[2] if (day, seg) == b[:2] else n) + 1] = 0
    return rows


def few(picks, meals):
    """The picks, but of each meal only so many, spread over it."""
    out = list(picks)
    for a, b, stay in meals:
        inside = [p for p in out if a <= tuple(p) <= b]
        keep = {tuple(inside[int(round(k * (len(inside) - 1) / max(1, stay - 1)))]) for k in range(min(stay, len(inside)))} if inside else set()
        out = [p for p in out if not a <= tuple(p) <= b or tuple(p) in keep]
    return out


def along(rows, w, n):
    """n frames at equal steps of the weight w (one array along all the rows' frames) -> [(day, segment, frame)], and where each is in w."""
    import add_day
    owner, starts = np.concatenate([np.full(r[2], i) for i, r in enumerate(rows)]), np.cumsum([0] + [r[2] for r in rows])
    at = add_day.steps(w, n)
    return [(rows[owner[a]][0], rows[owner[a]][1], int(a - starts[owner[a]])) for a in at], at


def master(picks, out, base):
    """The picks as one film with each day's mark: clips of one day and one shape (render.py), numbered from `base`
    (a clip is reused by its name: each master has numbers of its own), joined, counted."""
    import render
    jobs = []
    for day, seg, frame in picks:
        path = render.source(day, seg)
        if jobs and jobs[-1][1] == day and render.shape(jobs[-1][2][-1][0]) == render.shape(path):
            jobs[-1][2].append((path, frame))
        else:
            jobs.append([base + len(jobs), day, [(path, frame)]])
    print("%s: %d frames in %d clips" % (os.path.basename(out), len(picks), len(jobs)), flush=True)
    with ThreadPoolExecutor(2) as pool:
        clips = []
        for job, clip in zip(jobs, pool.map(render.clip, jobs)):
            clips.append(clip)
            if len(clips) % 20 == 0 or len(clips) == len(jobs):
                print("  clip %d of %d (%s)" % (len(clips), len(jobs), job[1]), flush=True)
    if None in clips:
        sys.exit("a clip failed: nothing joined")
    joined = os.path.join(render.CLIPS, "%05d.ffconcat" % base)
    open(joined, "w").write("ffconcat version 1.0\n" + "".join("file '%s'\n" % c.replace("'", "'\\''") for c in clips))
    subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-f", "concat", "-safe", "0", "-i", joined, "-c", "copy", "-movflags", "+faststart", "-y", out + ".part.mp4"], check=True)
    have = render.count(out + ".part.mp4")
    if have != len(picks):
        sys.exit("%s: %d frames, wanted %d: left as .part.mp4" % (out, have, len(picks)))
    os.replace(out + ".part.mp4", out)
    print("%s: %d frames (%.1f s)" % (out, have, have / FPS), flush=True)


def remark():
    for name, cuts, base in (("master-3min-uncut.mp4", "cuts.json", 0), ("master-add.mp4", "cuts-add.json", 1000)):
        was = os.path.join(WORK, "before-marks", name)
        if not os.path.exists(was):
            os.replace(os.path.join(WORK, name), was)
        master([tuple(p) for p in json.load(open(os.path.join(WORK, cuts)))["180"]], os.path.join(WORK, name), base)


def yesterday():
    import add_day
    day, had = LAST, json.load(open(os.path.join(WORK, "cuts-add.json")))
    old = json.load(open(os.path.join(WORK, "cuts.json")))
    old_days = sorted({p[0] for p in old["180"]})
    rows = weights()
    total = {d: sum(float(r[3].sum()) for r in rows if r[0] == d) for d in old_days + [day]}
    share = {d: total[d] ** 0.55 for d in total}
    n = add_day.allot([share[d] for d in old_days], len(old["180"]), share[day])  # what the WHOLE day would have got
    there = [tuple(p) for p in had["180"] if p[0] == day]  # what the films have of it: its first two hours
    mine = [r for r in rows if r[0] == day and r[1] > max(p[1] for p in there)]
    w = np.concatenate([r[3] for r in mine])
    picks, at = along(mine, w, n - len(there))
    raw = dict(zip(picks, (float(w[a]) for a in at)))
    picks = few(picks, MEALS)
    print("  %s: weight %.1f, the whole day's share %d frames, %d there already -> %d more (%.1f s) from %s on" % (day, total[day], n, len(there), len(picks), len(picks) / FPS, mine[0][1]))
    runs = [list(range(i, min(i + RUN, len(picks)))) for i in range(0, len(picks), RUN)]
    score = [float(np.mean([raw[picks[k]] for k in r])) for r in runs]
    before = -(-(len(old["180"]) + len(had["180"])) // RUN)
    sixty = add_day.liveliest(runs, score, [day] * len(runs), before, 60 * FPS // RUN)
    thirty = add_day.liveliest(runs, score, [day] * len(runs), before, 30 * FPS // RUN, sixty)
    add = {"180": picks, "60": [picks[k] for i in sixty for k in runs[i]], "30": [picks[k] for i in thirty for k in runs[i]]}
    json.dump(add, open(os.path.join(WORK, "cuts-add2.json"), "w"))
    print("added: 3 min %d frames, 1 min %d, 30 s %d" % tuple(len(add[k]) for k in ("180", "60", "30")))
    master(picks, os.path.join(WORK, "master-add2.mp4"), 2000)


def ten(n=600 * FPS):
    chosen = os.path.join(WORK, "cuts-10min.json")
    if os.path.exists(chosen):  # chosen once (2026-12-29 10:21): never again, OUT has grown since and another choice would be other frames under the clips' names
        picks = [tuple(p) for p in json.load(open(chosen))]
        print("the 10 minutes as chosen before: %d frames" % len(picks))
        return master(picks, os.path.join(WORK, "master-10min.mp4"), 10000)
    rows = weights()
    days = sorted({r[0] for r in rows})
    total = {d: sum(float(r[3].sum()) for r in rows if r[0] == d) for d in days}
    scale = {d: total[d] ** 0.55 / total[d] if total[d] > 0 else 0.0 for d in days}  # (cut.py: a long day counts for more, but far less than in proportion)
    picks, _ = along(rows, np.concatenate([r[3] * scale[r[0]] for r in rows]), n)
    picks = few(picks, MEALS)
    assert not any(a <= p <= b for p in picks for a, b in OUT)
    json.dump(picks, open(os.path.join(WORK, "cuts-10min.json"), "w"))
    print("the 10 minutes: %d frames (%.1f s)" % (len(picks), len(picks) / FPS))
    for d in days:
        print("  %s  frames %6d   10 min: %5d (%5.1f s)" % (d, sum(r[2] for r in rows if r[0] == d), sum(p[0] == d for p in picks), sum(p[0] == d for p in picks) / FPS))
    if "--choose" not in sys.argv:
        master(picks, os.path.join(WORK, "master-10min.mp4"), 10000)


def check():
    picks = [("d", "s", n) for n in range(10)] + [("d", "t", n) for n in range(10)]
    kept = few(picks, [(("d", "s", 5), ("d", "t", 4), 3)])  # a meal over two recordings: its first, middle and last frame stay
    assert len(kept) == 13 and [p for p in kept if ("d", "s", 5) <= p <= ("d", "t", 4)] == [("d", "s", 5), ("d", "s", 9), ("d", "t", 4)]  # (round half to even: the middle of 0..9 is place 4)
    assert few(picks, [(("e", "s", 0), ("e", "t", 9), 1)]) == picks
    print("more.py: all of it passed")


if __name__ == "__main__":
    {"remark": remark, "yesterday": yesterday, "ten": ten, "--check": check}[sys.argv[1]]()
