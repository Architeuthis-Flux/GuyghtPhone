#!/usr/bin/env python3
"""The desktop's pictures, made on the Mac (it needs PIL; the board has none):

    python3 art.py            in Beagle/desk: writes the files below
    python3 art.py sheet.png  and a sheet of every boot frame, to look at

From art/mark.png (the round Jumperless mark's shape) and art/wordmark.png (the JUMPERLESS logo):
    pixmap/jumperless.xpm      the mark for the menu bar, in place of the apple
    pixmap/jumperless-24.xpm   the mark for the foot of the Light skin's list
    boot.bin                   the mark as Hubba shows it over the log while the board starts
                               (../desk.h): the zoom's frames

boot.bin: "JLBOOT2\\n", then three 16-bit numbers, low byte first (width, height, how many
zoom frames), then for each frame how wide the mark is in it, in eighths of a pixel (16 bits,
65535 at the most), then the frames, each width x height x 3 bytes (red, green, blue), rows
top first, in the order shown. Hubba shows the last frame whose mark is no wider than the
share of the start that is done, and the frames past the screen's width as the flight
through the mark at the end.

The zoom is JumperlOS's start-up animation (its src/eyecandy/Images.h: 45 frames of 32 x 21,
the mark growing from a dot until the view passes through it), drawn again here from the
full-size mark at the panel's size. Measured off those frames: the mark is as wide as the
screen at the nineteenth frame, and its growth is slow at first and ever faster.
"""
import math, os, struct, sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
W, H, FRAMES = 135, 160, 45
CENTRE = (0.512, 0.5)  # the circle's middle, as a share of the mark's width and height (its arm and leg reach past the circle)
FONT = os.path.expanduser("~/Library/Fonts/DejaVuSans-Bold.ttf")


def premultiplied(im):  # so that shrinking does not bleed the see-through pixels' colour in
    return im.convert("RGBA").convert("RGBa")


def xpm(im, name, path, behind):
    """An RGBA picture as an XPM: nearly see-through is None, the rest is mixed over `behind`."""
    px = im.convert("RGBA").load()
    colours, rows = {}, []
    for y in range(im.height):
        row = []
        for x in range(im.width):
            r, g, b, a = px[x, y]
            c = None if a < 48 else tuple((v * a + k * (255 - a)) // 255 for v, k in zip((r, g, b), behind))
            row.append(colours.setdefault(c, len(colours)))
        rows.append(row)
    code = lambda n: chr(48 + n // 64) + chr(48 + n % 64 if 48 + n % 64 not in (34, 92) else 126 - (n % 64 == 44))  # two characters, never a quote or a backslash
    assert len({code(n) for n in range(len(colours))}) == len(colours)
    with open(path, "w") as f:
        f.write(f'/* XPM */\nstatic char *{name}[] = {{\n"{im.width} {im.height} {len(colours)} 2",\n')
        for c, n in colours.items():
            f.write(f'"{code(n)} c {"None" if c is None else "#%02X%02X%02X" % c}",\n')
        f.write(",\n".join('"' + "".join(code(n) for n in row) + '"' for row in rows) + "\n};\n")


# The mark's stripes, top to bottom, and where each ends as a share of its height: taken off
# the logo Kevin gave on 2026-12-11 (seven strong colours; art/mark.png, from the docs' site,
# has the same shape in nine paler ones, so only its shape is used).
STRIPES = [(0.186, 0xB41E8E), (0.322, 0x662D91), (0.442, 0x0079C1), (0.557, 0x00A776), (0.668, 0xC1D82F), (0.810, 0xF26522), (1.0, 0xED1C5B)]


def the_mark():  # premultiplied RGBA
    shape = Image.open(HERE + "/art/mark.png").convert("RGBA").split()[3]
    stripes = Image.new("RGB", shape.size)
    top = 0
    for end, colour in STRIPES:
        stripes.paste((colour >> 16, colour >> 8 & 255, colour & 255), (0, top, shape.width, round(end * shape.height)))
        top = round(end * shape.height)
    stripes.putalpha(shape)
    return premultiplied(stripes)


def small_mark(height):
    mark = the_mark()
    return mark.resize((round(height * mark.width / mark.height), height), Image.LANCZOS).convert("RGBA")


def zoom_frames():  # -> the frames, and how wide the mark is in each (pixels)
    mark = the_mark()
    cx, cy = CENTRE[0] * mark.width, CENTRE[1] * mark.height
    frames, widths = [], []
    for k in range(1, FRAMES + 1):
        wide = 0.147 * (math.exp(0.114 * k) - 1) * W  # the mark's width on the screen: 2 pixels, the screen's width at k = 18, 22 of them at the end
        s = mark.width / wide  # source pixels to one of the screen's
        if s > 1:  # smaller than life: shrink it whole first (a transform alone would skip pixels)
            w, h = max(1, round(mark.width / s)), max(1, round(mark.height / s))
            shrunk = mark.resize((w, h), Image.LANCZOS)
            frame = Image.new("RGBa", (W, H))
            frame.paste(shrunk, (round(W / 2 - cx / s), round(H / 2 - cy / s)))
        else:
            frame = mark.transform((W, H), Image.AFFINE, (s, 0, cx - s * W / 2, 0, s, cy - s * H / 2), Image.BICUBIC)
        black = Image.new("RGB", (W, H))
        black.paste(frame.convert("RGBA"), (0, 0), frame.convert("RGBA"))
        frames.append(black)
        widths.append(wide)
    return frames, widths


def main():
    xpm(small_mark(16), "jumperless", HERE + "/pixmap/jumperless.xpm", (0xDD, 0xDD, 0xDD))  # over the menu bar's grey
    xpm(small_mark(24), "jumperless24", HERE + "/pixmap/jumperless-24.xpm", (0, 0, 0))
    frames, widths = zoom_frames()
    with open(HERE + "/boot.bin", "wb") as f:
        f.write(b"JLBOOT2\n" + struct.pack("<3H", W, H, len(frames)) + b"".join(struct.pack("<H", min(65535, round(8 * w))) for w in widths))
        for im in frames:
            f.write(im.tobytes())
    if len(sys.argv) > 1:
        every = frames
        sheet = Image.new("RGB", (10 * (W + 2), -(-len(every) // 10) * (H + 2)), (60, 60, 60))
        for n, im in enumerate(every):
            sheet.paste(im, (n % 10 * (W + 2), n // 10 * (H + 2)))
        sheet.save(sys.argv[1])
    print(f"boot.bin: {len(frames)} zoom frames, the mark as wide as the screen in number {sum(w <= W for w in widths)}, {os.path.getsize(HERE + '/boot.bin')} bytes")


if __name__ == "__main__":
    main()
