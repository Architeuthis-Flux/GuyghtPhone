#!/opt/homebrew/bin/python3
"""The landing page's top picture, wide and tall, from one studio photo: the device on its white table, the table's
grey carried on to the edges of a picture of the page's shape (the photo's own edges, with the table's printed scales,
are faded into it).

    python3 media/make/hero.py [FOLDER]     -> media/photos/hero-wide.jpg (2400 x 1350), hero-tall.jpg (1200 x 2000)
    python3 media/make/hero.py --check      the two pictures: their sizes, pixels only, the table's grey at their corners

Needs PIL and a Mac (sips develops the raw file), as real.py's studio pictures.
"""
import os, subprocess, sys
from PIL import Image, ImageChops, ImageStat

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TO = os.path.join(REPO, "media", "photos")
RAW = "1230-photos/0257_1.ARW"  # the device from the front, its wand in its holder; taken upside down
GREY = (217, 215, 217)          # the lit table away from the device
DEVICE = (0.45, 0.50)           # the device's middle in the upright photo, as parts of it
# name: (the picture's size, how tall the photo is drawn in it, where the photo's edges are faded out: (left, right, top, bottom), each (all grey to here, all photo from here) as parts of the photo; None: that edge is outside the picture)
WANT = {"hero-wide": ((2400, 1350), 1500, ((0.06, 0.14), (0.93, 0.86), None, None)),
        "hero-tall": ((1200, 2000), 1300, (None, None, (0.01, 0.065), (0.99, 0.935)))}


def ramp(n, edge):  # 0 where the photo is faded out, 255 where it shows, along n pixels
    if edge is None:
        return [255] * n
    out, shows = edge
    return [round(255 * max(0.0, min(1.0, (i / n - out) / (shows - out)))) for i in range(n)]


def make(folder):
    tif = os.path.join(TO, "hero.raw.tif")
    subprocess.run(["sips", "-s", "format", "tiff", os.path.join(folder, RAW), "--out", tif], check=True, capture_output=True)
    photo = Image.open(tif).convert("RGB").rotate(180)
    os.remove(tif)
    for name, ((W, H), tall, (left, right, top, bottom)) in WANT.items():
        wide = round(tall * photo.width / photo.height)
        across, down = Image.new("L", (wide, 1)), Image.new("L", (1, tall))
        across.putdata([min(a, b) for a, b in zip(ramp(wide, left), ramp(wide, right))])
        down.putdata([min(a, b) for a, b in zip(ramp(tall, top), ramp(tall, bottom))])
        fade = ImageChops.darker(across.resize((wide, tall)), down.resize((wide, tall)))  # (shown only where both ways show it)
        small = photo.resize((wide, tall), Image.LANCZOS)
        mean = lambda box: tuple(round(v) for v in ImageStat.Stat(small.crop(tuple(round(f * s) for f, s in zip(box, (wide, tall, wide, tall))))).mean)
        out = Image.new("RGB", (W, H), GREY)  # ...and beyond a faded edge, the table as the photo has it just inside that edge (it is lit unevenly: one grey for all would show as a band)
        if left:
            out.paste(mean((left[1], 0.3, left[1] + 0.03, 0.7)), (0, 0, W // 2, H)), out.paste(mean((right[1] - 0.03, 0.3, right[1], 0.7)), (W // 2, 0, W, H))
        if top:
            out.paste(mean((0.3, top[1], 0.7, top[1] + 0.012)), (0, 0, W, H // 2)), out.paste(mean((0.3, bottom[1] - 0.012, 0.7, bottom[1])), (0, H // 2, W, H))
        out.paste(small, (round(W / 2 - DEVICE[0] * wide), round(H / 2 - DEVICE[1] * tall)), fade)
        Image.frombytes("RGB", out.size, out.tobytes()).save(os.path.join(TO, name + ".jpg"), quality=88, optimize=True, progressive=True)
        print(name, out.size)


def check():
    assert ramp(10, None) == [255] * 10 and ramp(100, (0.1, 0.2))[5] == 0 and ramp(100, (0.1, 0.2))[15] in (127, 128) and ramp(100, (0.1, 0.2))[50] == 255
    assert ramp(100, (0.9, 0.8))[95] == 0 and ramp(100, (0.9, 0.8))[85] in (127, 128) and ramp(100, (0.9, 0.8))[10] == 255  # (a fade toward the right edge)
    for name, ((W, H), _, _) in WANT.items():
        im = Image.open(os.path.join(TO, name + ".jpg"))
        assert im.size == (W, H) and not im.getexif() and "icc_profile" not in im.info, name
        for x, y in ((2, 2), (W - 3, 2), (2, H - 3), (W - 3, H - 3)):
            assert all(abs(a - b) <= 30 for a, b in zip(im.getpixel((x, y)), GREY)), (name, x, y, im.getpixel((x, y)))
    print("hero.py: two pictures, pixels only, the table's grey to their corners")


if __name__ == "__main__":
    check() if "--check" in sys.argv else make(sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith("-") else os.path.join(REPO, "media", "GuyghtphoneImages"))
