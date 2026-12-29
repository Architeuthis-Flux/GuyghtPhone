#!/opt/homebrew/bin/python3
"""Claude's (2026-12-29): frames laid out to be LOOKED AT before a film goes anywhere, each cell with its number.

    look.py samples DAY [FROM_SEGMENT]     every sampled frame of a day (work/sparse), each "HHMMSS@frame"
    look.py film FILE NAME [EVERY [FIRST LAST]]   every EVERYth frame of a film (its own numbers), FIRST to LAST
-> work/sheets/NAME-NNN.jpg, COLS x ROWS cells of W x H
"""
import os, subprocess, sys
import numpy as np
from PIL import Image, ImageDraw

WORK = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "work")
COLS, ROWS, W, H = 8, 6, 240, 135


def sheets(cells, name):
    """cells: an iterator of (words, picture as H x W x 3) -> the sheets' paths."""
    out, sheet, k = [], None, 0
    def done():
        path = os.path.join(WORK, "sheets", "%s-%03d.jpg" % (name, len(out) + 1))
        sheet.save(path, quality=80)
        out.append(path)
    for words, picture in cells:
        if k % (COLS * ROWS) == 0:
            if sheet:
                done()
            sheet = Image.new("RGB", (COLS * W, ROWS * H))
            draw = ImageDraw.Draw(sheet)
        r, c = divmod(k % (COLS * ROWS), COLS)
        sheet.paste(Image.fromarray(picture), (c * W, r * H))
        draw.rectangle((c * W, r * H, c * W + 6 * len(words) + 3, r * H + 11), fill=(0, 0, 0))
        draw.text((c * W + 2, r * H), words, fill=(255, 255, 0))
        k += 1
    if sheet:
        done()
    return out


def decoded(path, more=()):
    p = subprocess.Popen(["ffmpeg", "-v", "fatal", "-nostdin", "-i", path, "-vf", ",".join(list(more) + ["scale=%d:%d" % (W, H)]), "-fps_mode", "passthrough", "-pix_fmt", "rgb24", "-f", "rawvideo", "-"], stdout=subprocess.PIPE)
    while True:
        b = p.stdout.read(W * H * 3)
        if len(b) < W * H * 3:
            return
        yield np.frombuffer(b, np.uint8).reshape(H, W, 3)


def samples(day, first=""):
    folder = os.path.join(WORK, "sparse", day)
    for seg in sorted(n[:-4] for n in os.listdir(folder) if n.endswith(".npz")):
        if seg >= first:
            index = np.load(os.path.join(folder, seg + ".npz"))["index"]
            got = list(decoded(os.path.join(folder, seg + ".mp4")))
            for k, picture in enumerate(got):  # (a short recording's sample film has more frames than its index names: all are shown, by their place)
                yield ("%s@%d" % (seg, index[k]) if len(got) == len(index) else "%s#%d" % (seg, k)), picture


def film(path, every=1, first=0, last=10 ** 9):
    for n, picture in enumerate(decoded(path)):
        if first <= n <= last and (n - first) % every == 0:
            yield str(n), picture


if __name__ == "__main__":
    if sys.argv[1] == "samples":
        made = sheets(samples(*sys.argv[2:4]), "samples-" + sys.argv[2][5:])
    else:
        made = sheets(film(sys.argv[2], *(int(v) for v in sys.argv[4:7])), sys.argv[3])
    print("\n".join(made))
