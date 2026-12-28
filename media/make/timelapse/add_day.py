#!/opt/homebrew/bin/python3
"""Claude's (2026-12-28): more days at the films' end, with nothing of what is already in them changed.

Kevin, 2026-12-28: "add today's desklapse to the videos". The films he has watched are work/cuts.json's frames,
out of work/master-3min-uncut.mp4: cut.py is not run again (it balances all the days against one another: a new
day would move every frame of the old ones). So a new day is chosen here BY CUT.PY'S OWN RULES, as if it had
been there, and only added:

  how many frames   the day's share as cut.py weighs a day (the sum of its frames' weights, to the power 0.55)
                    against the shares of the days the films have, times the frames those days got (5399)
  which             at equal steps of weight along the day, as cut.py takes them
  1 min, 30 s       the new part in stretches of 45 frames, the liveliest of them: as many as the day's share of
                    all the stretches comes to (cut.py's rule; a day of two stretches or more keeps one at the least)

and then rendered as render.py renders a day (its mark in the corner), into work/master-add.mp4, which finish.py
reads after the master. What is chosen is in work/cuts-add.json, as cuts.json is.

    add_day.py DAY [DAY ...]      e.g. add_day.py 2026-12-27 2026-12-28   (sparse.py and labels.py first)
    add_day.py --check            the choosing's rules, with made-up weights

OUT and MEALS are by hand, from the sheets of every sampled frame (work/sheets/add-1227-*.jpg): what must not be
in a film, and what is to be there with a frame or two only.
"""
import json, os, subprocess, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
WORK = os.path.join(os.path.dirname(HERE), "work")
FIRST, FPS, RUN = "2026-12-11", 30, 45
# (day, segment, first frame, last frame): never in a film. 2026-12-27, 18:44 to 18:57: his phone lies on the desk
# with a conversation on its screen, readable at full size.
# 21:54: a board lies on a white sheet with a number pencilled on it and a star: handwriting, and left out for that.
OUT = [("2026-12-27", "175342", 370, 402), ("2026-12-27", "185342", 0, 12), ("2026-12-27", "185342", 33, 86), ("2026-12-27", "215450", 125, 200)]
# (day, segment, first frame, last frame, how many stay): a meal on the bench. Kevin, 2026-12-27, of the others:
# "shorten the part where I'm eating food (keep them in, just a few frames)".
MEALS = [("2026-12-27", "175342", 353, 363, 2), ("2026-12-28", "010047", 153, 178, 2)]


def allot(shares_old, n_old, share_new):
    """How many frames a new day gets: what its share would have got it among the old days, they keeping theirs."""
    return int(round(n_old * share_new / sum(shares_old)))


def steps(weights, n):
    """n places along the weights at equal steps of weight (cut.py's own two lines), each once."""
    cum = np.cumsum(weights)
    at = np.searchsorted(cum, (np.arange(n) + 0.5) * cum[-1] / n)
    return np.unique(np.clip(at, 0, len(cum) - 1))


def few(picks, meals):
    """A meal's frames but for so many of them, spread over it."""
    out = list(picks)
    for day, seg, a, b, stay in meals:
        inside = [p for p in out if p[0] == day and p[1] == seg and a <= p[2] <= b]
        keep = {tuple(inside[int(round(k * (len(inside) - 1) / max(1, stay - 1)))]) for k in range(min(stay, len(inside)))} if inside else set()
        out = [p for p in out if p not in inside or tuple(p) in keep]
    return out


def liveliest(runs, score, day_of, runs_before, want, pool=None):
    """Which of the new stretches a shorter film takes: for each day its best, as many as its share of all the
    stretches (the old films' and these) comes to; a day with two or more to choose from keeps one at the least."""
    took, pool = [], list(range(len(runs))) if pool is None else pool
    for d in sorted(set(day_of)):
        mine = sorted((i for i in pool if day_of[i] == d), key=lambda i: -score[i])
        share = sum(x == d for x in day_of) / (runs_before + len(runs))
        took += mine[:max(1 if len(mine) >= 2 else 0, int(round(want * share)))]
    return sorted(took)


def main(days):
    import cut, render
    rows = cut.load(FIRST)
    for day, seg, a, b in OUT:
        for r in rows:
            if r[0] == day and r[1] == seg:
                r[3][a:b + 1] = 0
    old = json.load(open(os.path.join(WORK, "cuts.json")))
    old_days = sorted({p[0] for p in old["180"]})
    assert not set(days) & set(old_days), "a day the films already have"
    total = {d: sum(float(r[3].sum()) for r in rows if r[0] == d) for d in old_days + days}
    share = {d: total[d] ** 0.55 if total[d] > 0 else 0.0 for d in total}
    picks, raw = [], []
    for d in days:
        mine = [r for r in rows if r[0] == d]
        n = allot([share[x] for x in old_days], len(old["180"]), share[d])
        weights = np.concatenate([r[3] for r in mine])
        owner, starts = np.concatenate([np.full(r[2], i) for i, r in enumerate(mine)]), np.cumsum([0] + [r[2] for r in mine])
        at = steps(weights, n)
        day_picks = few([(mine[owner[a]][0], mine[owner[a]][1], int(a - starts[owner[a]])) for a in at], MEALS)
        where = {(mine[owner[a]][1], int(a - starts[owner[a]])): float(weights[a]) for a in at}
        picks += day_picks
        raw += [where[p[1], p[2]] for p in day_picks]
        print("  %s  frames %6d  weight %8.1f  share %.3f of the old days' %.3f  -> %4d frames (%4.1f s), %d after the meals" % (d, sum(r[2] for r in mine), total[d], share[d], sum(share[x] for x in old_days), n, n / FPS, len(day_picks)))
    assert all(not (p[0] == day and p[1] == seg and a <= p[2] <= b) for p in picks for day, seg, a, b in OUT)
    runs = [list(range(i, min(i + RUN, len(picks)))) for i in range(0, len(picks), RUN)]
    day_of = [picks[r[len(r) // 2]][0] for r in runs]
    score = [float(np.mean([raw[k] for k in r])) for r in runs]
    before = -(-len(old["180"]) // RUN)
    sixty = liveliest(runs, score, day_of, before, 60 * FPS // RUN)
    thirty = liveliest(runs, score, day_of, before, 30 * FPS // RUN, sixty)
    add = {"180": picks, "60": [picks[k] for i in sixty for k in runs[i]], "30": [picks[k] for i in thirty for k in runs[i]]}
    json.dump(add, open(os.path.join(WORK, "cuts-add.json"), "w"))
    print("added: 3 min %d frames (%.1f s), 1 min %d (%.1f s), 30 s %d (%.1f s), in %d stretches" % (len(picks), len(picks) / FPS, len(add["60"]), len(add["60"]) / FPS, len(add["30"]), len(add["30"]) / FPS, len(runs)))
    # rendered as render.py renders a day
    os.makedirs(os.path.join(WORK, "render"), exist_ok=True)
    jobs = []
    for day, seg, frame in picks:
        path = render.source(day, seg)
        if jobs and jobs[-1][1] == day and render.shape(jobs[-1][2][-1][0]) == render.shape(path):
            jobs[-1][2].append((path, frame))
        else:
            jobs.append([1000 + len(jobs), day, [(path, frame)]])  # (1000 on: the master's own clips are 0000 to 0045)
    clips = [render.clip(job) for job in jobs]
    if None in clips:
        sys.exit("a clip failed: nothing joined")
    joined = os.path.join(WORK, "render", "add.ffconcat")
    open(joined, "w").write("ffconcat version 1.0\n" + "".join("file '%s'\n" % c.replace("'", "'\\''") for c in clips))
    out = os.path.join(WORK, "master-add.mp4")
    subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-f", "concat", "-safe", "0", "-i", joined, "-c", "copy", "-movflags", "+faststart", "-y", out], check=True)
    have = render.count(out)
    print("%s: %d frames (%.1f s)%s" % (out, have, have / FPS, "" if have == len(picks) else "  <-- WRONG, wanted %d" % len(picks)))
    sys.exit(0 if have == len(picks) else 1)


def check():
    assert allot([1.0, 3.0], 400, 1.0) == 100 and allot([2.0], 10, 0.0) == 0
    at = steps(np.array([0, 0, 1, 1, 1, 1, 0, 4]), 4)
    assert list(at) == [2, 4, 7] and 0 not in at and 6 not in at  # (none where the weight is nothing; a heavy frame is taken once)
    picks = [("d", "s", n) for n in range(20)]
    kept = few(picks, [("d", "s", 5, 14, 2)])
    assert len(kept) == 12 and ("d", "s", 5) in kept and ("d", "s", 14) in kept and ("d", "s", 9) not in kept and few(picks, [("d", "x", 0, 99, 1)]) == picks
    runs, day_of, score = [[0], [1], [2], [3], [4]], ["a", "a", "a", "a", "b"], [1.0, 5.0, 3.0, 4.0, 2.0]
    assert liveliest(runs, score, day_of, 115, 40) == [1]  # (four of 120 stretches at a film of 40: one, its best; a day with one stretch and a share under a half: none)
    assert liveliest(runs, score, day_of, 5, 10) == [0, 1, 2, 3, 4] and liveliest(runs, score, day_of, 115, 20, [1, 3]) == [1]
    print("add_day.py: all of it passed")


if __name__ == "__main__":
    check() if sys.argv[1:] == ["--check"] else main(sys.argv[1:])
