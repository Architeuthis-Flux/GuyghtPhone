#!/opt/homebrew/bin/python3
"""The photos and short films of the real device (media/photos, media/filmed), cut from a folder of camera
originals. The originals stay out of the repo: every one of them carries where it was taken, and the videos carry
sound. What this writes carries neither: pixels only.

    python3 media/make/real.py [FOLDER]     make them all (FOLDER: the originals, default media/GuyghtphoneImages)
    python3 media/make/real.py --check      everything in media/photos and media/filmed: no place, no camera data, no sound

A photo: turned upright, its colours brought from the phone's Display P3 to sRGB, what is not for publishing
blurred, cropped, made 1800 across at most, saved with nothing but its pixels.
A film: the phone films in HDR (HLG), so macOS's own avconvert makes the plain copy first (ffmpeg here has no zscale
to do it), then ffmpeg crops, cuts and scales it: NAME.mp4 for the web pages, NAME.gif for a page on GitHub, NAME.png
its still. EVERY frame of a film is looked at before it goes anywhere (media/make/timelapse/look.py film FILE NAME).

Needs PIL, ffmpeg, and for the films a Mac (avconvert).
"""
import io, json, math, os, shutil, subprocess, sys, tempfile
from PIL import Image, ImageCms, ImageDraw, ImageFilter, ImageOps

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PHOTOS_TO, FILMS_TO = os.path.join(REPO, "media", "photos"), os.path.join(REPO, "media", "filmed")

# name: (the original, the part kept as (left, top, right, bottom), the shapes blurred), all as parts of the UPRIGHT
# picture. What is cropped or blurred away is what is not for publishing.
PHOTOS = {
    # the finished device, 2026-12-29
    "front": ("IMG_5462 copy.jpg", (0, 0, 1, 1), [[(0.665, 0.66), (0.78, 0.645), (0.955, 1.0), (0.78, 1.0), (0.72, 0.83), (0.665, 0.83)]]),
    "front-stand": ("IMG_5524.jpg", (0.27, 0.13, 0.99, 0.93), [[(0.815, 0.755), (0.96, 0.755), (0.96, 0.87), (0.815, 0.87)]]),
    "side-wand": ("IMG_5501.jpg", (0.22, 0.05, 0.80, 0.90), []),
    "stand": ("IMG_5521.jpg", (0.0, 0.0, 0.86, 0.80), [[(0.71, 0.0), (0.87, 0.0), (0.87, 0.21), (0.71, 0.21)], [(0.59, 0.32), (0.88, 0.32), (0.88, 0.42), (0.59, 0.42)]]),
    "back": ("IMG_5510.jpg", (0.20, 0.13, 0.735, 0.90), []),
    "inside-open": ("IMG_5485.jpg", (0.225, 0.19, 0.745, 0.905), [[(0.722, 0.30), (0.75, 0.30), (0.75, 0.62), (0.722, 0.62)], [(0.690, 0.355), (0.75, 0.355), (0.75, 0.435), (0.690, 0.435)]]),
    # the screen in use, 2026-12-29
    "apps-list": ("IMG_5430.jpg", (0.20, 0.17, 0.99, 0.80), [[(0.595, 0.592), (0.706, 0.592), (0.832, 0.80), (0.611, 0.80)]]),
    "diagnostics-magnets": ("IMG_5441.jpg", (0.13, 0.08, 0.99, 0.80), [[(0.550, 0.511), (0.710, 0.503), (0.710, 0.589), (0.613, 0.595), (0.613, 0.634), (0.550, 0.634)]]),
    "semi": ("IMG_5444.jpg", (0.12, 0.14, 0.99, 0.82), [[(0.555, 0.606), (0.692, 0.596), (0.692, 0.661), (0.599, 0.668), (0.599, 0.706), (0.555, 0.706)]]),
    "circuit": ("IMG_5457.jpg", (0.08, 0.05, 0.99, 0.78), [[(0.535, 0.507), (0.693, 0.493), (0.693, 0.596), (0.668, 0.78), (0.611, 0.78), (0.535, 0.634)]]),
    "testolomew": ("IMG_5459.jpg", (0.14, 0.02, 0.99, 0.745), [[(0.565, 0.567), (0.713, 0.548), (0.799, 0.745), (0.636, 0.745), (0.565, 0.669)]]),
    # the build, 2026-12-25 and 12-26
    "build-back": ("IMG_5402-1.jpg", (0.06, 0.20, 0.925, 0.86), [[(0.886, 0.315), (0.94, 0.315), (0.94, 0.39), (0.886, 0.39)]]),
    "build-shell": ("IMG_5404-1.jpg", (0.03, 0.15, 0.97, 0.94), []),
    "build-computer": ("IMG_5411-1.jpg", (0.10, 0.22, 0.93, 0.87), [[(0.829, 0.445), (0.875, 0.445), (0.875, 0.595), (0.829, 0.595)]]),
    "build-controls": ("IMG_5413-1.jpg", (0.178, 0.17, 0.93, 0.85), []),
    # three cut 4 wide to 3 high, the shape the landing page's cards show a picture in
    "controls": ("IMG_5524.jpg", (0.18, 0.385, 0.9445, 0.815), [[(0.815, 0.755), (0.96, 0.755), (0.96, 0.87), (0.815, 0.87)]]),
    "relays": ("IMG_5419-1.jpg", (0, 0.194, 1, 0.7565), []),
    "inside": ("IMG_5493.jpg", (0.122, 0.175, 0.710, 0.763), []),
}
# The studio set of 2026-12-30 (a camera's raw files, on a white lit table; copies of the chosen ones lie in the
# originals' folder under 1230-photos/): every one was taken with the camera hanging upside down, so each is turned
# half round first; the box is of the picture as it then stands, and keeps the table's printed scales out.
WHOLE, WITH_HAND = (0.13, 0.03, 0.77, 0.965), (0.13, 0.03, 0.945, 0.965)
STUDIO = {
    "studio-front": ("1230-photos/0257_1.ARW", WHOLE, []),
    "studio-wand": ("1230-photos/0299.ARW", WITH_HAND, []),
    "studio-3body": ("1230-photos/0362.ARW", WITH_HAND, []),
    "studio-hubba": ("1230-photos/0367.ARW", (0.11, 0.04, 0.75, 0.965), []),
    "studio-sand": ("1230-photos/0340.ARW", WITH_HAND, []),
    "studio-htop": ("1230-photos/0393.ARW", (0.15, 0.03, 0.77, 0.965), []),
    "studio-close": ("1230-photos/0286_2.ARW", (0, 0, 1, 1), []),
    "studio-inside": ("1230-photos/0264_2.ARW", (0, 0, 1, 1), []),
}
# Photos the owner has since edited by hand and committed himself (2026-12-29, "fix some images": his own crop of the
# inside, the relays' arrows in pink): never made again here, and theirs may carry a colour profile.
BY_HAND = {"inside", "relays"}
# name: the arrows drawn on that photo, each (from, to) as parts of the upright picture
ARROWS = {
    "relays": [((0.13, 0.5372), (0.285, 0.4809)), ((0.80, 0.4303), (0.612, 0.5045))],
}

# name: (the original, from this second, for so many, the part kept, the still's second within the cut)
FILMS = {
    "glow-close": ("IMG_5549.MOV", 2.0, 6.0, (0, 0, 1, 1), 3.0),
    "glow": ("IMG_5551.MOV", 5.5, 6.0, (0.18, 0, 0.93, 1), 1.5),
    "sand": ("IMG_5530.MOV", 34.0, 7.0, (0.05, 0, 0.85, 1), 5.0),
    "sand-tilt": ("IMG_5531.MOV", 0.2, 6.0, (0.12, 0, 1.0, 1), 3.3),
    "hubba": ("IMG_5529.MOV", 79.55, 5.0, (0.19, 0, 0.81, 1), 3.6),  # (the pattern the panel itself names in its menu: RPS turf war)
    "paint": ("IMG_5529.MOV", 87.0, 7.0, (0.0, 0, 0.92, 1), 5.0),
    "motion": ("IMG_5553.mov", 0.5, 7.0, (0.08, 0, 0.83, 1), 2.5),
    "knob": ("IMG_5527.MOV", 2.5, 7.0, (0.0, 0, 0.80, 1), 5.5),
    "pointing": ("IMG_5536.MOV", 5.0, 7.0, (0, 0.05, 1, 0.80), 3.5),
}
# name: (the clip under the originals' folder, the stretches kept [(from, to) in seconds], the part of the picture kept,
# the still's second in the film as made): from the studio video of 2026-12-30, whose clips are upright and plain already
STUDIO_FILMS = {
    "knob-close": ("1230-video/all/02-home-knob.mp4", [(0.4, 3.4), (9.45, 11.5), (14.5, 20.2)], (0.24, 0.0, 0.93, 0.62), 2.7),  # pushed and out; turned down; turned up, pushed and in
}
# name: (the original film, the second, the part kept, [what is blurred]): one frame of a film as a photo, at the film's own size
STILLS = {
    "hubba": ("IMG_5529.MOV", 83.15, (0.19, 0, 0.81, 1), [[(0.742, 0.61), (0.83, 0.61), (0.83, 0.82), (0.742, 0.82)]]),
}
LONG, GIF_LONG, FPS, GIF_FPS = 640, 288, 24, 10  # a film's longer side and frames a second, for the web and for GitHub


def veiled(im, shapes):
    """The picture with each shape (a polygon, as parts of the picture) blurred past reading, softly edged."""
    if not shapes:
        return im
    w, h = im.size
    mask = Image.new("L", im.size, 0)
    for points in shapes:
        ImageDraw.Draw(mask).polygon([(x * w, y * h) for x, y in points], fill=255)
    r = max(w, h) / 90
    return Image.composite(im.filter(ImageFilter.GaussianBlur(r)), im, mask.filter(ImageFilter.GaussianBlur(r / 3)))


def pointed(im, arrows):
    """The picture with each arrow drawn on it, white with a dark edge."""
    w, h = im.size
    t = max(w, h) / 200  # the shaft's width
    d = ImageDraw.Draw(im)
    for colour, more in (("black", t * 0.45), ("white", 0)):
        for (x0, y0), (x1, y1) in arrows:
            a, b = (x0 * w, y0 * h), (x1 * w, y1 * h)
            turn = math.atan2(b[1] - a[1], b[0] - a[0])
            back = lambda far, side: (b[0] - far * math.cos(turn) - side * math.sin(turn), b[1] - far * math.sin(turn) + side * math.cos(turn))
            d.line([a, back(4 * t, 0)], fill=colour, width=round(t + 2 * more))
            d.ellipse((a[0] - t / 2 - more, a[1] - t / 2 - more, a[0] + t / 2 + more, a[1] + t / 2 + more), fill=colour)
            d.polygon([back(-1.6 * more, 0), back(5 * t + more, 2.6 * t + 1.6 * more), back(5 * t + more, -2.6 * t - 1.6 * more)], fill=colour)
    return im


def photo(source, box, shapes, out, arrows=(), turned=False):
    raw = None
    if source.lower().endswith(".arw"):  # a camera's raw file: macOS's sips develops it (PIL cannot read one)
        raw = out + ".raw.tif"
        run("sips", "-s", "format", "tiff", source, "--out", raw)
        source = raw
    im = ImageOps.exif_transpose(Image.open(source))
    if turned:
        im = im.rotate(180)
    icc = im.info.get("icc_profile")
    im = im.convert("RGB")
    if icc:  # (an iPhone's is Display P3: read as sRGB the LEDs' colours go dull)
        im = ImageCms.profileToProfile(im, ImageCms.ImageCmsProfile(io.BytesIO(icc)), ImageCms.createProfile("sRGB"), outputMode="RGB")
    im = pointed(veiled(im, shapes), arrows)
    w, h = im.size
    im = im.crop((round(box[0] * w), round(box[1] * h), round(box[2] * w), round(box[3] * h)))
    im.thumbnail((1800, 1800), Image.LANCZOS)
    Image.frombytes("RGB", im.size, im.tobytes()).save(out, quality=86, optimize=True, progressive=True)  # (a new picture of the pixels: nothing else of the original comes along)
    if raw:
        os.remove(raw)


def run(*words):
    subprocess.run(words, check=True, capture_output=True)


def film(plain, start, length, box, still, out, parts=None):
    """plain: the film as avconvert left it (SDR, upright when ffmpeg reads it). out: the path without its ending.
    parts: the stretches of it kept, one after another [(from, to)], in place of start and length."""
    l, t, r, b = box
    cut = ["-ss", str(start), "-t", str(length)] if parts is None else []
    pick = "" if parts is None else "select='%s',setpts=N/FRAME_RATE/TB," % "+".join("between(t,%g,%g)" % part for part in parts)
    crop = "crop=iw*%.4f:ih*%.4f:iw*%.4f:ih*%.4f" % (r - l, b - t, l, t)
    fit = lambda long: "scale='if(gte(iw,ih),%d,-2)':'if(gte(iw,ih),-2,%d)':flags=lanczos" % (long, long)
    run("ffmpeg", "-v", "error", "-y", *cut, "-i", plain, "-an", "-sn", "-dn", "-map_metadata", "-1", "-map_chapters", "-1",
        "-vf", "%s%s,fps=%d,%s" % (pick, crop, FPS, fit(LONG)), "-c:v", "libx264", "-preset", "slow", "-crf", "27", "-pix_fmt", "yuv420p", "-movflags", "+faststart", out + ".mp4")
    run("ffmpeg", "-v", "error", "-y", "-i", out + ".mp4", "-map_metadata", "-1",
        "-vf", "fps=%d,%s,split[a][b];[a]palettegen=stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle" % (GIF_FPS, fit(GIF_LONG)), out + ".gif")
    run("ffmpeg", "-v", "error", "-y", "-ss", str(still), "-i", out + ".mp4", "-map_metadata", "-1", "-frames:v", "1", out + ".png")


def still_of(plain, second, box, shapes, out):
    frame = out + ".frame.png"
    run("ffmpeg", "-v", "error", "-y", "-ss", str(second), "-i", plain, "-map_metadata", "-1", "-frames:v", "1", frame)
    try:
        photo(frame, box, shapes, out)
    finally:
        os.remove(frame)


def make(folder):
    os.makedirs(PHOTOS_TO, exist_ok=True)
    os.makedirs(FILMS_TO, exist_ok=True)
    for name, (original, box, shapes) in PHOTOS.items():
        if name in BY_HAND:
            continue
        photo(os.path.join(folder, original), box, shapes, os.path.join(PHOTOS_TO, name + ".jpg"), ARROWS.get(name, ()))
        print("photo", name)
    for name, (original, box, shapes) in STUDIO.items():
        photo(os.path.join(folder, original), box, shapes, os.path.join(PHOTOS_TO, name + ".jpg"), turned=True)
        print("studio", name)
    work = tempfile.mkdtemp()
    try:
        for name, (original, start, length, box, still) in FILMS.items():
            plain = os.path.join(work, os.path.splitext(original)[0] + ".mov")
            if not os.path.exists(plain):
                run("avconvert", "--preset", "Preset1920x1080", "--source", os.path.join(folder, original), "--output", plain)
            film(plain, start, length, box, still, os.path.join(FILMS_TO, name))
            print("film", name)
        for name, (original, parts, box, still) in STUDIO_FILMS.items():
            film(os.path.join(folder, original), 0, 0, box, still, os.path.join(FILMS_TO, name), parts)
            print("studio film", name)
        for name, (original, second, box, shapes) in STILLS.items():
            plain = os.path.join(work, os.path.splitext(original)[0] + ".mov")
            if not os.path.exists(plain):
                run("avconvert", "--preset", "Preset1920x1080", "--source", os.path.join(folder, original), "--output", plain)
            still_of(plain, second, box, shapes, os.path.join(PHOTOS_TO, name + ".jpg"))
            print("still", name)
    finally:
        shutil.rmtree(work)


def check():
    """What is to be published carries no place, no camera data and no sound, and is of a size to publish."""
    seen = 0
    for folder in (PHOTOS_TO, FILMS_TO):
        for name in sorted(os.listdir(folder)):
            path = os.path.join(folder, name)
            if name.startswith("."):
                continue
            assert os.path.getsize(path) < 8e6, "%s is %d bytes" % (name, os.path.getsize(path))
            if name.endswith(".mp4"):
                said = json.loads(subprocess.run(["ffprobe", "-v", "error", "-show_streams", "-show_format", "-of", "json", path], capture_output=True, text=True, check=True).stdout)
                assert [s["codec_type"] for s in said["streams"]] == ["video"], "%s: more than a picture" % name
                tags = dict(said["format"].get("tags", {}), **said["streams"][0].get("tags", {}))
                assert set(tags) <= {"major_brand", "minor_version", "compatible_brands", "encoder", "language", "handler_name", "vendor_id"}, "%s says %s" % (name, sorted(tags))
            else:
                im = Image.open(path)
                if folder == PHOTOS_TO and name[:-4] in BY_HAND:  # his own: a colour profile and a size may be in it; no place, no camera, no date
                    e = im.getexif()
                    assert not e.get_ifd(0x8825) and not {271, 272, 306, 36867, 42033} & (set(e) | set(e.get_ifd(0x8769))), "%s says where, when or with what it was taken" % name
                else:
                    assert not im.getexif() and "icc_profile" not in im.info and "comment" not in im.info, "%s carries more than pixels" % name
            seen += 1
    assert seen == len(PHOTOS) + len(STUDIO) + len(STILLS) + 3 * len(FILMS) + 3 * len(STUDIO_FILMS) + 2, "%d files for %d photos, %d of the studio's, %d stills, %d films and hero.py's two" % (seen, len(PHOTOS), len(STUDIO), len(STILLS), len(FILMS))  # (hero-wide and hero-tall are hero.py's, made from studio-front)
    w = veiled(Image.new("RGB", (90, 90), "white"), [[(0, 0), (1, 0), (1, 0.5), (0, 0.5)]])
    assert w.size == (90, 90) and veiled(w, []) is w
    a = pointed(Image.new("RGB", (220, 220), "red"), [((0.1, 0.5), (0.9, 0.5))])
    assert a.getpixel((110, 110)) == (255, 255, 255) and a.getpixel((194, 110)) == (255, 255, 255) and a.getpixel((110, 60)) == (255, 0, 0) and a.getpixel((205, 110)) == (255, 0, 0)
    print("real.py: %d files, pixels only" % seen)


if __name__ == "__main__":
    if "--check" in sys.argv:
        check()
    else:
        make(sys.argv[1] if len(sys.argv) > 1 else os.path.join(REPO, "media", "GuyghtphoneImages"))
