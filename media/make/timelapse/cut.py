#!/opt/homebrew/bin/python3
"""Claude's (2026-12-27): choose the frames of the timelapse cuts from the sparse samples' numbers.

Every source frame gets a weight from the sample nearest it: how much the picture was changing (somebody working),
less where the picture is nearly black or flat (the camera not seeing anything) and where it is mostly a head close
to the lens. Days are balanced so that a long day does not drown a short one. The 3-minute cut takes frames at
equal steps of weight along the whole project; the 1-minute and 30-second cuts are the 3-minute cut's liveliest
stretches, so each shorter film is a part of the longer one.

    cut.py FIRST_DAY            -> work/cuts.json: {"180": [[day, segment, source frame], ...], "60": [...], "30": [...]}
                                   and a line a day of what each cut takes
BOOST (below) is by hand: stretches seen on the day sheets that the numbers undervalue or that must stay out.
"""
import json, os, sys
import numpy as np

WORK = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "work")
FPS, RUN = 30, 45  # the films' frames a second; a stretch of the long cut that the short ones take or leave whole
LENGTHS = {"180": 180, "60": 60, "30": 30}
# (day, from HHMMSS, to HHMMSS, times): by hand, from the day sheets. 0 keeps a stretch out of every cut.
BOOST = []
if os.path.exists(os.path.join(WORK, "boost.json")):
    BOOST = json.load(open(os.path.join(WORK, "boost.json")))


def load(first):
    rows = []  # one a segment: (day, segment, frames, weight per source frame)
    for day in sorted(os.listdir(os.path.join(WORK, "sparse"))):
        if day < first:
            continue
        for name in sorted(os.listdir(os.path.join(WORK, "sparse", day))):
            if not name.endswith(".npz"):
                continue
            s = np.load(os.path.join(WORK, "sparse", day, name))
            n, index = int(s["frames"]), s["index"]
            if n < 2 or len(index) < 1:
                continue
            diff = s["diff"].copy()
            if len(diff) > 1:
                diff[0] = diff[1]
            step = max(1, int(index[1] - index[0])) if len(index) > 1 else n
            moving = np.clip(diff / np.sqrt(step / 20.0), 0.3, 25.0) ** 0.6  # (samples further apart differ more for the same work)
            rgb = s["rgb"]
            # not the desk: nearly black or flat (the camera starting), or the still picture that a virtual camera
            # shows when it has nothing (DeskLapse on the wrong device: mean R G B 33.6 41.0 79.2, spread 28.4)
            nothing = (np.abs(rgb - np.array([33.6, 41.0, 79.2])).max(axis=1) < 3) & (np.abs(s["std"] - 28.4) < 2)
            seeing = (s["mean"] >= 25) & (s["std"] >= 10) & ~nothing
            head = (rgb[:, 0] - rgb[:, 2]) > 14  # brown over the blue mat: a head, or the lens covered
            w = moving * np.where(head, 0.3, 1.0) * seeing
            if len(w) >= 5:
                w = np.convolve(np.pad(w, 2, mode="edge"), np.ones(5) / 5, mode="valid") * seeing  # (smoothed, but never onto a frame that shows nothing)
            for d, a, b, times in BOOST:
                if d == day and a <= name[:6] <= b:
                    w = w * times
            per_frame = np.repeat(w, step)[:n]
            if len(per_frame) < n:
                per_frame = np.concatenate([per_frame, np.full(n - len(per_frame), w[-1])])
            rows.append((day, name[:-4], n, per_frame))
    return rows


def main(first):
    rows = load(first)
    days = sorted({r[0] for r in rows})
    total = {d: sum(float(r[3].sum()) for r in rows if r[0] == d) for d in days}
    share = {d: (total[d] ** 0.55 if total[d] > 0 else 0.0) for d in days}  # a long day counts for more, but far less than in proportion
    scale = {d: (share[d] / total[d] if total[d] > 0 else 0.0) for d in days}
    weights = np.concatenate([r[3] * scale[r[0]] for r in rows])
    owner = np.concatenate([np.full(r[2], i) for i, r in enumerate(rows)])
    starts = np.cumsum([0] + [r[2] for r in rows])
    cum = np.cumsum(weights)
    n = LENGTHS["180"] * FPS
    at = np.searchsorted(cum, (np.arange(n) + 0.5) * cum[-1] / n)
    at = np.unique(np.clip(at, 0, len(cum) - 1))  # (a frame once)
    picks = [(rows[owner[a]][0], rows[owner[a]][1], int(a - starts[owner[a]])) for a in at]
    # the liveliest stretches of it: a stretch's score is how much was going on in its own frames (the weight before
    # the days were balanced), and each day keeps about the share of a short cut that it has of the long one
    raw = np.concatenate([r[3] for r in rows])
    runs = [list(range(i, min(i + RUN, len(at)))) for i in range(0, len(at), RUN)]
    day_of = [picks[r[len(r) // 2]][0] for r in runs]
    score = [float(raw[at[r]].mean()) for r in runs]
    cuts, pool = {"180": picks}, list(range(len(runs)))
    for name in ("60", "30"):
        want = LENGTHS[name] * FPS // RUN
        took = []
        for d in days:  # each day's best, as many as its share comes to (one at the least for a day with two stretches or more)
            mine = sorted((i for i in pool if day_of[i] == d), key=lambda i: -score[i])
            share_d = sum(day_of[i] == d for i in range(len(runs))) / len(runs)
            took += mine[:max(1 if len(mine) >= 2 else 0, int(round(want * share_d)))]
        rest = sorted((i for i in pool if i not in took), key=lambda i: -score[i])
        took = sorted(sorted(took, key=lambda i: -score[i])[:want] + rest[:max(0, want - len(took))])
        cuts[name] = [picks[k] for i in took for k in runs[i]]
        pool = took  # the next, shorter cut is made of this one's stretches
    json.dump(cuts, open(os.path.join(WORK, "cuts.json"), "w"))
    print("source: %d frames in %d segments over %d days; the long cut: %d frames" % (len(weights), len(rows), len(days), len(picks)))
    for d in days:
        print("  %s  frames %6d   3 min: %4d (%4.1f s)   1 min: %4d   30 s: %4d" % (d, sum(r[2] for r in rows if r[0] == d), sum(p[0] == d for p in cuts["180"]), sum(p[0] == d for p in cuts["180"]) / FPS,
                                                                              sum(p[0] == d for p in cuts["60"]), sum(p[0] == d for p in cuts["30"])))


if __name__ == "__main__":
    main(sys.argv[1])
