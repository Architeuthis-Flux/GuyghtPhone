#!/opt/homebrew/bin/python3
"""Claude's (2026-12-27): make the timelapse films from work/cuts.json.

The 3-minute cut's frames are read from the DeskLapse segments themselves (each frame sought, so only the chosen
ones are read from the slow drive), a day at a time with that day's mark in the corner, at 1920x1080 (a segment
of another shape is scaled to fill and cropped). The 1-minute and 30-second films are then taken out of the
3-minute film's own frames. Web copies at 1280x720 are made beside the full-size ones.

    render.py            -> out/guyghtphone-timelapse-{3min,1min,30s}.mp4 and -720p copies
"""
import json, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK, OUT = os.path.join(HERE, "work"), os.path.join(HERE, "out")
SOURCES = ["/Volumes/Faster Data Slab/DeskLapse", os.path.expanduser("~/Pictures/desklapse")]
FPS = 30


def source(day, seg):
    for root in SOURCES:
        path = os.path.join(root, day, seg + ".mov")
        if os.path.exists(path):
            return path
    raise FileNotFoundError(day + "/" + seg)


def shape(path, known={}):
    """What the frames of one clip must share: the size, and the pixel format and COLOUR TAGS. The camera's
    recordings change their tags from one to the next (smpte170m/bt709/smpte170m, then bt709/unknown/unknown); at
    such a change ffmpeg builds its filters anew, and the day mark, a single picture read once, is not there for
    the new ones: the mark was missing from that recording to the end of the clip (1405 of the 3-minute film's
    5474 frames, found 2026-12-29 when Kevin asked to "make the day things show for every day")."""
    if path not in known:
        known[path] = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=width,height,pix_fmt,color_range,color_space,color_transfer,color_primaries", "-of", "csv=p=0", path], capture_output=True, text=True).stdout.strip()
    return known[path]


CLIPS = os.path.join(WORK, "render-marked")  # (the clips of before 2026-12-29, grouped by size alone, are in work/render: a clip is reused by its name, and those have other frames under the same names)


def clip(job):
    n, day, picks = job  # picks: [(path, frame)], all of one shape
    os.makedirs(CLIPS, exist_ok=True)
    out = os.path.join(CLIPS, "%04d-%s.mp4" % (n, day))
    if os.path.exists(out):
        return out
    listing = out + ".ffconcat"
    lines = ["ffconcat version 1.0"]
    for path, frame in picks:
        lines += ["file '%s'" % path.replace("'", "'\\''"), "inpoint %.5f" % (frame / 30.0), "outpoint %.5f" % ((frame + 0.5) / 30.0)]
    open(listing, "w").write("\n".join(lines) + "\n")
    r = subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-f", "concat", "-safe", "0", "-i", listing, "-i", os.path.join(WORK, "labels", day + ".png"), "-filter_complex",
                        "[0:v]scale=1920:1080:force_original_aspect_ratio=increase,crop=1920:1080,setsar=1,setpts=N/%d/TB[v];[v][1:v]overlay=44:H-h-40:format=auto,format=yuv420p" % FPS,
                        "-fps_mode", "passthrough", "-c:v", "libx264", "-preset", "veryfast", "-crf", "15", "-g", "30", "-video_track_timescale", "30000", "-an", "-y", out + ".part.mp4"], capture_output=True, text=True)  # (passthrough: "-r 30" with cfr dropped four frames in ten of these one-frame pieces, whatever setpts said)
    os.remove(listing)
    if r.returncode:
        print("FAILED %s: %s" % (out, r.stderr.strip()[-300:]), flush=True)
        return None
    if count(out + ".part.mp4") != len(picks):
        print("SHORT %s: %d of %d frames" % (out, count(out + ".part.mp4"), len(picks)), flush=True)
        return None
    os.replace(out + ".part.mp4", out)
    return out


def count(path):
    return int(subprocess.run(["ffprobe", "-v", "error", "-count_frames", "-select_streams", "v:0", "-show_entries", "stream=nb_read_frames", "-of", "csv=p=0", path], capture_output=True, text=True).stdout.strip().strip(",") or 0)


def main():
    cuts = json.load(open(os.path.join(WORK, "cuts.json")))
    long = [tuple(p) for p in cuts["180"]]
    os.makedirs(os.path.join(WORK, "render"), exist_ok=True)
    os.makedirs(OUT, exist_ok=True)
    jobs = []
    for day, seg, frame in long:  # a job: one day's frames in a row from segments of one shape
        path = source(day, seg)
        if jobs and jobs[-1][1] == day and shape(jobs[-1][2][-1][0]) == shape(path):
            jobs[-1][2].append((path, frame))
        else:
            jobs.append([len(jobs), day, [(path, frame)]])
    print("%d frames in %d clips" % (len(long), len(jobs)), flush=True)
    with ThreadPoolExecutor(2) as pool:
        clips = []
        for job, out in zip(jobs, pool.map(clip, jobs)):
            clips.append(out)
            print("clip %d of %d: %s, %d frames" % (job[0] + 1, len(jobs), job[1], len(job[2])), flush=True)
    if None in clips:
        sys.exit("a clip failed: nothing joined")
    joined = os.path.join(WORK, "render", "all.ffconcat")
    open(joined, "w").write("ffconcat version 1.0\n" + "".join("file '%s'\n" % c.replace("'", "'\\''") for c in clips))
    three = os.path.join(WORK, "master-3min-uncut.mp4")
    subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-f", "concat", "-safe", "0", "-i", joined, "-c", "copy", "-movflags", "+faststart", "-y", three], check=True)
    have = count(three)
    print("3 minutes: %d frames (%.1f s) %s" % (have, have / FPS, three), flush=True)
    place = {p: i for i, p in enumerate(long)}
    made = {"3min": three}
    for key, name in (("60", "1min"), ("30", "30s")):
        at = sorted(place[tuple(p)] for p in cuts[key])
        spans, a = [], at[0]
        for prev, cur in zip(at, at[1:] + [None]):
            if cur != prev + 1:
                spans.append((a, prev))
                a = cur
        select = "+".join("between(n\\,%d\\,%d)" % s for s in spans)
        out = os.path.join(OUT, "guyghtphone-timelapse-%s.mp4" % name)
        subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-i", three, "-vf", "select='%s',setpts=N/%d/TB" % (select, FPS), "-fps_mode", "passthrough", "-c:v", "libx264", "-preset", "medium", "-crf", "17",
                        "-pix_fmt", "yuv420p", "-movflags", "+faststart", "-an", "-y", out], check=True)
        made[name] = out
        print("%s: %d frames (%.1f s) in %d stretches %s" % (name, count(out), count(out) / FPS, len(spans), out), flush=True)
    for name, path in made.items():  # the web's copies
        web = path[:-4] + "-720p.mp4"
        subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-i", path, "-vf", "scale=1280:720", "-c:v", "libx264", "-preset", "slow", "-crf", "27", "-pix_fmt", "yuv420p", "-movflags", "+faststart", "-an", "-y", web], check=True)
        print("%s for the web: %.1f MB (full size: %.1f MB)" % (name, os.path.getsize(web) / 1e6, os.path.getsize(path) / 1e6), flush=True)
    print("DONE", flush=True)


if __name__ == "__main__":
    main()
