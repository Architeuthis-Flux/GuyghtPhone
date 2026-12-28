#!/usr/bin/env python3
"""film.py: a simulated run as a film of the panel, with the wand drawn over it.

    python3 film.py RUN OUT/NAME [--from S] [--to S] [--no-wand] [--gif-width N] [--still S]

RUN is a folder with what one run left (sim/README.md says how each is made):

    track.txt     wandsim's: the fit's line sixty times a second, and where the wand really was
    glow.rgba     wandsim's: the wand's light, thirty pictures a second, 135 x 160 x 4 (glow.txt: their times)
    screen.bgrx   optional, record.py's: the desktop's screen as its X server had it, 135 x 160 x 4 a picture
    screen.txt    ...each picture's time on the track's clock

and what comes out is OUT/NAME.mp4 (for a web page), OUT/NAME.gif (for a page on GitHub) and OUT/NAME.png (a
still: the film's frame at --still seconds, or its middle).

How a frame is made, in the order Hubba itself does it (../desk.h: show()): the screen's picture, the light laid
over it by as much as the light says (its fourth byte), then every pixel as an LED: a round dot with a little of
its light spilling on its neighbours. The wand is then drawn where the PATH has it (where the magnet really was,
not where the fit found it: what the light does under it is the device's own answer). It is drawn withdrawn along
its own length by its height over the glass, so the gap between its tip and its light is how high it is held:
tip on the light is a touch.

Needs numpy, PIL and ffmpeg (a film is piped to it).   python3 film.py --check
"""
import math, os, subprocess, sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

W, H, PITCH = 135, 160, 1.25  # the picture, and a pixel in mm
S, EDGE = 4, 22  # a pixel of the picture is S x S of the film; the case's face round the panel
FPS = 30
GLASS_MM = 10.0  # the glass over the sensors as the fit has it with no calibration (the plane's first number): a wand at z is z - this above it
DOT = np.array([[0.30, 0.78, 0.78, 0.30], [0.78, 1.0, 1.0, 0.78], [0.78, 1.0, 1.0, 0.78], [0.30, 0.78, 0.78, 0.30]])  # one LED in its S x S: round, dark between
FACE, UNLIT = (14, 14, 16), 0.035  # the case's face; how much an LED that is off still shows
SCREEN, LIGHT = 0.82, 1.0  # the screen's white and the light's, of the film's white: the light is the brighter (his boost)


def lay(screen, glow):
    """The panel's picture: the screen (H x W x 3, 0..1) with the light (H x W x 4 bytes) over it, as ../desk.h's show()."""
    lit, a = glow[..., :3].astype(np.float32) / 255 * LIGHT, glow[..., 3:4].astype(np.float32) / 255
    return screen * SCREEN * (1 - a) + lit * a


def leds(picture):
    """The picture as LEDs: (H x W x 3, 0..1) -> a PIL image S times the size, dots and their bloom."""
    big = np.repeat(np.repeat(picture, S, 0), S, 1)
    dots = big * np.tile(DOT, (H, W))[..., None] + UNLIT * np.tile(DOT, (H, W))[..., None] * 0.5
    soft = Image.fromarray((np.clip(big, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(S * 1.4))
    out = dots + np.asarray(soft, dtype=np.float32) / 255 * 0.55
    return Image.fromarray((np.clip(out, 0, 1) ** 0.9 * 255).astype(np.uint8))


def wand_shape(px, py, z, lx, ly):
    """Where the stick is drawn, in the film's pixels: (its tip, a point far along it, its width), or None with no
    wand. The tip is over its own place on the glass, drawn back along the stick by its height (the docstring)."""
    if z < 0:
        return None
    n = math.hypot(lx, ly) or 1.0
    dx, dy = (lx / n, ly / n) if math.hypot(lx, ly) > 1e-6 else (0.7071, 0.7071)
    height = max(0.0, z - GLASS_MM)
    back = height / PITCH * S * 0.55
    tip = (EDGE + (px + 0.5) * S + dx * back, EDGE + (py + 0.5) * S + dy * back)
    return tip, (tip[0] + dx * 1400, tip[1] + dy * 1400), S * (3.3 + 0.04 * height)


def draw_wand(frame, shape):
    """The stick over the frame: a pale rod with a steel magnet at its tip, a soft shadow under it."""
    if shape is None:
        return frame
    (tx, ty), (ex, ey), wide = shape
    k = 2  # drawn twice the size and shrunk: smooth edges
    over = Image.new("RGBA", (frame.width * k, frame.height * k), (0, 0, 0, 0))
    d = ImageDraw.Draw(over)
    ux, uy = (ex - tx) / 1400, (ey - ty) / 1400
    line = lambda a, b, colour, w: d.line([(tx + ux * a) * k, (ty + uy * a) * k, (tx + ux * b) * k, (ty + uy * b) * k], fill=colour, width=max(1, round(w * k)))
    dot = lambda a, colour, w: d.ellipse([(tx + ux * a - w / 2) * k, (ty + uy * a - w / 2) * k, (tx + ux * a + w / 2) * k, (ty + uy * a + w / 2) * k], fill=colour)
    magnet = wide * 2.2  # the magnet's length along the stick
    line(magnet, 1400, (58, 60, 66, 255), wide + 2.5), line(magnet, 1400, (206, 209, 216, 255), wide)  # the rod, with its edge
    line(magnet + wide * 0.4, 1400, (236, 238, 243, 255), wide * 0.28)  # ...and the light along it
    dot(0, (40, 42, 48, 255), wide * 0.92 + 2.5), line(0, magnet, (40, 42, 48, 255), wide * 0.92 + 2.5)
    dot(0, (128, 134, 146, 255), wide * 0.92), line(0, magnet, (128, 134, 146, 255), wide * 0.92)  # the magnet: darker, round-ended
    line(wide * 0.2, magnet, (186, 192, 204, 255), wide * 0.22)
    over = over.resize(frame.size, Image.LANCZOS)
    shadow = Image.new("RGBA", frame.size, (0, 0, 0, 0))
    shadow.paste((0, 0, 0, 150), (int(wide * 0.5), int(wide * 0.7)), over.getchannel("A"))
    out = Image.alpha_composite(frame.convert("RGBA"), shadow.filter(ImageFilter.GaussianBlur(wide * 0.5)))
    return Image.alpha_composite(out, over).convert("RGB")


def face(panel):
    """The panel in the case's face: a dark tile with round corners."""
    size = (panel.width + 2 * EDGE, panel.height + 2 * EDGE)
    out = Image.new("RGB", size, FACE)
    ImageDraw.Draw(out).rounded_rectangle([EDGE - 3, EDGE - 3, size[0] - EDGE + 2, size[1] - EDGE + 2], radius=5, fill=(0, 0, 0))
    out.paste(panel, (EDGE, EDGE))
    return out


def read_run(run):
    track = np.loadtxt(os.path.join(run, "track.txt"), ndmin=2)
    glow = np.fromfile(os.path.join(run, "glow.rgba"), dtype=np.uint8).reshape(-1, H, W, 4)
    glow_t = np.array([float(line.split()[0]) for line in open(os.path.join(run, "glow.txt"))])[: len(glow)]
    screen = screen_t = None
    if os.path.exists(os.path.join(run, "screen.bgrx")):
        screen = np.fromfile(os.path.join(run, "screen.bgrx"), dtype=np.uint8).reshape(-1, H, W, 4)
        screen_t = np.array([float(line.split()[0]) for line in open(os.path.join(run, "screen.txt"))])[: len(screen)]
    return track, glow, glow_t, screen, screen_t


def latest(times, t):  # the last of `times` that is not after t (the first, before them all)
    return max(0, int(np.searchsorted(times, t, side="right")) - 1)


def frames(run, start=None, end=None, wand=True):
    """Every frame of the film, as PIL images, FPS a second of the track's clock."""
    track, glow, glow_t, screen, screen_t = read_run(run)
    t0, t1 = track[0, 0] if start is None else start, track[-1, 0] if end is None else end
    black = np.zeros((H, W, 3), np.float32)
    for n in range(int((t1 - t0) * FPS) + 1):
        t = t0 + n / FPS
        picture = black if screen is None else screen[latest(screen_t, t)][..., 2::-1].astype(np.float32) / 255
        frame = face(leds(lay(picture, glow[latest(glow_t, t)])))
        row = track[latest(track[:, 0], t)]
        yield t, draw_wand(frame, wand_shape(*row[9:14])) if wand else frame


def encode(run, out, start=None, end=None, wand=True, gif_width=372, still=None):
    """The film as OUT.mp4, OUT.gif and OUT.png. The frames go once to ffmpeg, losslessly; the gif is made of that."""
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    whole = out + ".tmp.mkv"
    quiet = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y"]
    pipe, shown, kept = None, 0, None
    for t, frame in frames(run, start, end, wand):
        if pipe is None:
            size = "%dx%d" % frame.size
            pipe = subprocess.Popen(quiet + ["-f", "rawvideo", "-pix_fmt", "rgb24", "-s", size, "-r", str(FPS), "-i", "-", "-c:v", "libx264rgb", "-qp", "0", "-preset", "ultrafast", whole], stdin=subprocess.PIPE)
            first = t
        pipe.stdin.write(frame.tobytes())
        shown += 1
        if kept is None and still is not None and t >= still:
            kept = frame
    pipe.stdin.close()
    if pipe.wait():
        sys.exit("ffmpeg did not take the frames")
    if kept is None:  # the middle of it
        kept = next(f for t, f in frames(run, first + shown / FPS / 2, first + shown / FPS / 2, wand))
    kept.save(out + ".png", optimize=True)
    subprocess.run(quiet + ["-i", whole, "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "21", "-preset", "slow", "-movflags", "+faststart", "-an", out + ".mp4"], check=True)
    look = "fps=15,scale=%d:-1:flags=lanczos" % gif_width
    subprocess.run(quiet + ["-i", whole, "-vf", look + ",split[a][b];[a]palettegen=max_colors=96:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle", "-loop", "0", out + ".gif"], check=True)
    os.remove(whole)
    return shown, {kind: os.path.getsize(out + "." + kind) for kind in ("mp4", "gif", "png")}


def check():
    # the light over the screen, as Hubba lays it: none where its fourth byte is 0, all of it where that is 255
    screen = np.full((H, W, 3), 0.5, np.float32)
    glow = np.zeros((H, W, 4), np.uint8)
    glow[0, 0] = (255, 0, 0, 255)
    glow[0, 1] = (255, 0, 0, 0)
    laid = lay(screen, glow)
    assert np.allclose(laid[0, 0], (LIGHT, 0, 0)) and np.allclose(laid[0, 1], 0.5 * SCREEN) and leds(laid).size == (W * S, H * S)
    # the wand: none when it is away; on the glass its tip is on its own place; higher, drawn back along itself and wider
    assert wand_shape(10, 20, -1, 0.3, 0.3) is None
    on, up = wand_shape(10, 20, GLASS_MM, 1, 0), wand_shape(10, 20, GLASS_MM + 25, 1, 0)
    assert on[0] == (EDGE + 10.5 * S, EDGE + 20.5 * S) and up[0][0] > on[0][0] + 20 and up[0][1] == on[0][1] and up[2] > on[2]
    assert latest(np.array([0.0, 1.0, 2.0]), 1.5) == 1 and latest(np.array([0.0, 1.0]), -3) == 0 and latest(np.array([0.0, 1.0]), 9) == 1
    assert draw_wand(face(leds(laid)), on).size == (W * S + 2 * EDGE, H * S + 2 * EDGE)
    print("film.py: all of it passed")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["--check"]:
        check()
    elif len(a) < 2:
        print(__doc__)
    else:
        number = lambda name: float(a[a.index(name) + 1]) if name in a else None
        shown, sizes = encode(a[0], a[1], number("--from"), number("--to"), "--no-wand" not in a, int(number("--gif-width") or 372), number("--still"))
        print("%s: %d frames, %.1f s; " % (a[1], shown, shown / FPS) + ", ".join("%s %.0f KB" % (k, v / 1024) for k, v in sizes.items()))
