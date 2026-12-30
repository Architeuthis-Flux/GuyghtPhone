#!/usr/bin/env python3
"""Make the web pages from this repo's docs: one flat folder of pages for slopswap.org (files there live one
folder deep, pages link the site's own theme with a relative path).

    python3 site/build_site.py [OUT]      OUT: the folder to write (default ../slopswap/guyghtphone)
    python3 site/build_site.py --check    the link rewriting, without pandoc

What it makes:
    index.html           site/landing.html as it is (the writeup), with its placeholders filled
    docs.html            docs/README.md
    NAME.html            every other docs/NAME.md
    apps.html            the list of app pages, each with a small still where it has one
    app-NAME.html        every docs/apps/NAME.md, with its picture above the words: its film from media/screens
                         (as video), else its still there, else the older photo media/apps/NAME.jpg (shot_of())
    the wiring pages     copied from Beagle/ as they are (they carry their own look)
    pictures and films   those of media/ and docs/pictures/ that are in git (published()), beside the pages, their
                         folders flattened into the name.
                         A film in a doc is its GIF (which a page on GitHub plays); the web page shows the same
                         film as video where its .mp4 lies beside the GIF (as_video())

Needs pandoc. Nothing is published by this: it writes a folder.
"""
import html, os, re, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
GITHUB = "https://github.com/Architeuthis-Flux/GuyghtPhone"
WIRING = ["wiring-guide.html", "wiring.html", "tmag-wiring.html", "controls-wiring.html", "usb-guide.html", "mosfet-switch.html", "power-guide.html"]
NAV = [("index.html", "Guyght Phone"), ("tour.html", "Tour"), ("user-guide.html", "Use"), ("apps.html", "Apps"), ("build-hardware.html", "Build"), ("how-it-works.html", "How it works"), ("developing.html", "Add to it"), ("docs.html", "All pages")]  # one row: short. The rest (the case, the roadmap, what is not known, the film of the build) are on "All pages"
FILM = {"desktop": "home", "glow": "light"}  # an app whose film goes by another name: the first list's, and the light alone (which is all Glow shows)
SIMULATED = ("This is a simulation. The device's own tracking and light code ran on a made-up magnet, its desktop was captured off-screen, "
             "and the result is drawn as LEDs with the wand added. The gap between the stick's tip and its light is how high it's held. "
             '<a href="how-it-works.html#how-the-films-on-these-pages-are-made">How the films are made.</a>')
FIRST = ["desktop", "help", "settings"]  # the app pages' order: these, then by name

PAGE = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title} | Guyght Phone</title>
<meta name="short-title" content="{short}">
<meta name="description" content="{description}">
<link rel="stylesheet" href="../styles/jumperless.css">
<style>
.gp-nav{{display:flex;gap:.4rem 1rem;flex-wrap:wrap;margin:0 0 2rem;padding:0 0 .8rem;border-bottom:1px solid var(--line);font-size:.9rem}}
.gp-nav a{{color:var(--c,var(--fg));text-decoration:none;white-space:nowrap}}
.gp-nav a:hover,.gp-nav a[aria-current]{{text-decoration:underline;text-underline-offset:.3em}}
.gp-shot{{margin:0 0 1.5rem}}
.gp-shot img{{max-width:min(100%,22rem);height:auto;border:1px solid var(--line);border-radius:4px;display:block}}
.gp-shot figcaption{{max-width:24rem;margin-top:.5rem;color:var(--muted);font-size:.85rem}}
.gp-apps{{list-style:none;padding:0;display:grid;grid-template-columns:repeat(auto-fill,minmax(15rem,1fr));gap:.6rem}}
.gp-apps img{{width:3.4rem;height:auto;border-radius:3px;flex:none}}
.gp-apps a{{display:flex;gap:.8rem;align-items:center;padding:.7rem .9rem;background:var(--surface);border-left:4px solid var(--c,var(--accent));border-radius:4px;text-decoration:none;color:var(--fg)}}
.gp-apps a:hover{{background:var(--surface-2)}}
.gp-apps small{{display:block;color:var(--muted);margin-top:.2rem}}
.gp-apps li{{display:flex}}
.gp-apps a{{flex:1}}
main img{{max-width:100%;height:auto}}
main.wide img{{max-width:min(100%,46rem)}}
main.wide p,main.wide li{{max-width:52rem}}
main td img[width]{{max-width:none}}
main td img:not([width]){{min-width:min(13rem,42vw)}}
.gp-film{{max-width:min(100%,372px);height:auto;border-radius:6px;display:block;background:#0e0e10}}
pre{{overflow-x:auto}}
main :not(pre)>code{{overflow-wrap:break-word}}
.gp-nav a[aria-current="true"]{{text-decoration:underline;text-decoration-style:dotted;text-underline-offset:.3em}}
.gp-grid{{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:1.2rem 1rem;margin:1rem 0 1.6rem;align-items:start}}
.gp-grid.cols-3{{grid-template-columns:repeat(3,minmax(0,1fr))}}
.gp-grid.cols-4{{grid-template-columns:repeat(4,minmax(0,1fr))}}
.gp-grid figure{{margin:0}}
.gp-grid img,.gp-grid video,.gp-grid .gp-film{{width:100%;max-width:none;height:auto;display:block;border-radius:4px}}
.gp-grid figcaption{{margin-top:.45rem;color:var(--muted);font-size:.9rem}}
.table-wrap{{overflow-x:auto}}
@media (max-width:700px){{
.gp-grid.cols-3,.gp-grid.cols-4{{grid-template-columns:repeat(2,minmax(0,1fr))}}
.table-wrap th,.table-wrap td{{min-width:6.5rem}}
.table-wrap{{background:linear-gradient(to right,var(--bg,#1b1b1f) 30%,rgba(27,27,31,0)),linear-gradient(to left,var(--bg,#1b1b1f) 30%,rgba(27,27,31,0)) 100% 0,linear-gradient(to right,rgba(255,255,255,.22),rgba(255,255,255,0)),linear-gradient(to left,rgba(255,255,255,.22),rgba(255,255,255,0)) 100% 0;background-repeat:no-repeat;background-size:2.2rem 100%,2.2rem 100%,.7rem 100%,.7rem 100%;background-attachment:local,local,scroll,scroll}}
}}
</style>
</head>
<body>
<main class="page{wide}">
<p class="eyebrow"><a href="../">slopswap</a> / <a href="./">guyght phone</a></p>
<nav class="gp-nav cycle">{nav}</nav>
{body}
<hr>
<p class="muted">Guyght Phone: a phone that does none of the necessary parts. A <a href="https://jumperless.org">Jumperless</a> side project, not affiliated with Light. These pages are made from the <a href="{github}">repo's docs</a>.</p>
</main>
</body>
</html>
"""


def flat(path):  # a picture's or a film's name in the one flat folder: media/apps/paint.jpg -> apps-paint.jpg, docs/pictures/menu.png -> pictures-menu.png
    parts = [p for p in path.replace("\\", "/").split("/") if p not in ("", ".", "..", "media", "docs")]
    return "-".join(parts)


def link(href, source):
    """A link as a doc has it -> as the flat web folder has it. source: the doc's path in the repo (docs/x.md,
    docs/apps/x.md)."""
    if re.match(r"^(https?:|mailto:|#)", href):
        return href
    target, _, anchor = href.partition("#")
    anchor = "#" + anchor if anchor else ""
    path = os.path.normpath(os.path.join(os.path.dirname(source), target)).replace("\\", "/")  # in the repo
    if path == "docs" or path == "docs/README.md":
        return "docs.html" + anchor
    if path in ("docs/apps", "docs/apps/README.md"):
        return "apps.html" + anchor
    if m := re.fullmatch(r"docs/apps/([^/]+)\.md", path):
        return "app-%s.html" % m.group(1) + anchor
    if m := re.fullmatch(r"docs/([^/]+)\.md", path):
        return m.group(1) + ".html" + anchor
    if m := re.fullmatch(r"docs/([^/]+\.html)", path):
        return m.group(1) + anchor
    if m := re.fullmatch(r"Beagle/([^/]+\.html)", path):
        if m.group(1) in WIRING:
            return m.group(1) + anchor
    if re.fullmatch(r"(media|docs/pictures)/.+\.(jpg|jpeg|png|gif|webp|mp4|webm)", path, re.I):
        return flat(path)
    if path == "media/models/viewer.html":  # the case to turn round: the page is copied beside the others, its meshes with it (build())
        return "models-viewer.html" + anchor
    if path == "README.md":
        return "index.html"
    kind = "tree" if not os.path.splitext(path)[1] and os.path.isdir(os.path.join(REPO, path)) else "blob"
    return "%s/%s/main/%s%s" % (GITHUB, kind, path.rstrip("/"), anchor)


def as_video(body, source):
    """A doc's films are GIFs, which GitHub plays where the doc is read there. Here each one that has an .mp4 beside
    it is that instead: a tenth the size and sharp, playing by itself, silent, round and round (the GIF stays inside
    for a browser with no video)."""
    def one(m):
        src, alt = html.unescape(m.group(1)), m.group(2)
        if not os.path.exists(os.path.normpath(os.path.join(REPO, os.path.dirname(source), src[:-4] + ".mp4"))):
            return m.group(0)
        base = html.escape(src[:-4], quote=True)
        return ('<video class="gp-film" autoplay loop muted playsinline poster="%s.png" aria-label="%s"><source src="%s.mp4" type="video/mp4">'
                '<img src="%s.gif" alt="%s"></video>' % (base, alt, base, base, alt))
    return re.sub(r'<img src="([^"]+\.gif)" alt="([^"]*)"\s*/?>', one, body)


def shot_of(stem):
    """An app's picture -> (where it is in the repo, whether it is one of the simulations), or None with none. Its film
    first (the GIF in media/screens: as_video() makes video of it), then its still there, then the photo of before the
    films (media/apps/NAME.jpg), then what the camera took of the real one (media/filmed/NAME.gif, media/photos/NAME.jpg)."""
    name = FILM.get(stem, stem)
    for path, simulated in (("media/screens/%s.gif" % name, True), ("media/screens/%s.png" % name, True), ("media/apps/%s.jpg" % stem, False),
                            ("media/filmed/%s.gif" % stem, False), ("media/photos/%s.jpg" % stem, False)):
        if os.path.exists(os.path.join(REPO, path)):
            return path, simulated
    return None


def only_what_is_there(body, source, missing):
    """A doc may name a picture that has not been made yet (a film waiting for the device to be free). On the web
    page it is left out, with the paragraph that held nothing else, and its name goes on `missing` to be said."""
    def one(m):
        src = html.unescape(m.group("src"))
        if re.match(r"^(https?:|data:)", src) or os.path.exists(os.path.normpath(os.path.join(REPO, os.path.dirname(source), src))):
            return m.group(0)
        missing.append("%s (in %s)" % (src, source))
        return "" if m.group("open") and m.group("close") else (m.group("open") or "") + (m.group("close") or "")
    return re.sub(r'(?P<open><p>\s*)?<img src="(?P<src>[^"]+)"[^>]*>(?P<close>\s*</p>)?', one, body)


def relink(body, source):
    return re.sub(r'(href|src|poster)="([^"]+)"', lambda m: '%s="%s"' % (m.group(1), html.escape(link(html.unescape(m.group(2)), source), quote=True)), body)


def pandoc(path):
    out = subprocess.run(["pandoc", "-f", "gfm", "-t", "html5", "--no-highlight", "--wrap=none", path], capture_output=True, text=True, check=True).stdout
    return re.sub(r"(<table>.*?</table>)", r'<div class="table-wrap">\1</div>', out, flags=re.S)


def grids(body):
    """A table with an empty heading is how a doc lays pictures side by side (GitHub shows it so). On the web such
    a table squeezed its pictures by the captions' length, to nothing on a phone, and drew rules between a picture
    and its caption. Here it is a grid of figures: a row of pictures and the row of words under it are paired, a
    cell that has both is a figure by itself. A headless table that is not pictures (a picture beside words, or
    words alone) stays a table, without its empty heading."""
    def one(m):
        table = m.group(1)
        head = re.search(r"<thead>(.*?)</thead>", table, re.S)  # (pandoc leaves an empty heading out altogether)
        if head and re.sub(r"<[^>]+>|\s", "", head.group(1)):
            return m.group(0)
        rows = [[re.sub(r"^<td[^>]*>|</td>$", "", c.strip(), flags=re.S).strip() for c in re.findall(r"<td[^>]*>.*?</td>", r, re.S)] for r in re.findall(r"<tr[^>]*>(.*?)</tr>", table.split("</thead>", 1)[-1], re.S)]
        media = lambda c: bool(re.search(r"<(img|video)\b", c))
        bare = lambda c: not re.sub(r"<video\b.*?</video>|<img\b[^>]*>|\s", "", c, flags=re.S)  # a picture and nothing else (or nothing at all)
        if not rows or not all(all(bare(c) for c in r) and any(media(c) for c in r) or not any(media(c) for c in r) for r in rows) or not any(media(c) for r in rows for c in r):
            return m.group(0).replace(head.group(0), "") if head else m.group(0)
        figures, n = [], 0
        while n < len(rows):
            pictures, under = rows[n], rows[n + 1] if n + 1 < len(rows) and not any(media(c) for c in rows[n + 1]) else None
            if not any(media(c) for c in pictures):  # (words with no pictures over them: a line across the grid)
                figures.append('<p style="grid-column:1/-1;margin:0">%s</p>' % " ".join(c for c in pictures if c))
                n += 1
                continue
            for k, picture in enumerate(pictures):
                if picture:
                    figures.append("<figure>%s%s</figure>" % (picture, "<figcaption>%s</figcaption>" % under[k] if under and k < len(under) and under[k] else ""))
            n += 2 if under else 1
        return '<div class="gp-grid cols-%d">%s</div>' % (min(max(len(r) for r in rows), 4), "".join(figures))
    return re.sub(r'<div class="table-wrap">(<table>.*?</table>)</div>', one, body, flags=re.S)


SECTION = {"build-software.html": "build-hardware.html", "case.html": "build-hardware.html", "rp2350-build.html": "build-hardware.html", "open-questions.html": "build-hardware.html", "roadmap.html": "build-hardware.html",
           "photos.html": "tour.html", "timelapse.html": "tour.html", "try-it.html": "user-guide.html"}  # a page that is not in the row of links: the link whose part of the site it belongs to (an app's page: Apps)


def words(body, most=150):  # a page's first paragraph that has words (not one that is only a picture) as its description
    text = ""
    for m in re.finditer(r"<p[^>]*>(.*?)</p>", body, re.S):
        text = re.sub(r"\s+", " ", html.unescape(re.sub(r"<[^>]+>", "", m.group(1)))).strip()
        if text:
            break
    if len(text) <= most:
        return text
    whole = [m.end() for m in re.finditer(r"[.!?](?=\s)", text) if m.end() <= most]  # the sentences that fit, whole: a card that ended "with the wand as..." read as cut off
    return text[:whole[-1]] if whole else text[:most].rsplit(" ", 1)[0] + "..."


def page(out, name, title, body, description, wide=False):
    part = SECTION.get(name, "apps.html" if name.startswith("app-") else None)
    nav = "".join('<a href="%s"%s>%s</a>' % (href, ' aria-current="page"' if href == name else ' aria-current="true"' if href == part else "", html.escape(label)) for href, label in NAV)
    short = title if len(title) <= 24 else title[:24]
    with open(os.path.join(out, name), "w") as f:
        f.write(PAGE.format(title=html.escape(title), short=html.escape(short), description=html.escape(description, quote=True), wide=" wide" if wide else "", nav=nav, body=body, github=GITHUB))


def title_of(body, otherwise):
    m = re.search(r"<h1[^>]*>(.*?)</h1>", body, re.S)
    return html.unescape(re.sub(r"<[^>]+>", "", m.group(1))).strip() if m else otherwise


def app_order(stems):
    return sorted(stems, key=lambda s: (FIRST.index(s) if s in FIRST else len(FIRST), s))


WEB_HEAD = """<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
/* added by site/build_site.py: on a phone a table scrolls in its own place, and the way back to the guides */
.gp-back{font:14px/1.4 system-ui,sans-serif;margin:0 0 1rem}
td{white-space:normal !important}
@media (max-width:700px){table{display:block;max-width:100%;overflow-x:auto}td{min-width:5.5rem}}
</style>"""


def on_the_web(text):
    """A wiring page as the web has it. The pages are made for a desk's screen by the scripts beside them and carry
    their own look; here each gets what a phone needs to lay it out at its own width (two of them said nothing of
    it), its tables scrolling where they stand, a line that leads back to the guides (they had no way back), and
    the link two of them make to the folder above (../wiring.html, the RP2350's page there) as it is called here."""
    text = text.replace('href="../wiring.html"', 'href="rp2350-wiring.html"').replace(">../wiring.html<", ">rp2350-wiring.html<")
    if not text.lstrip().lower().startswith("<!doctype"):
        text = "<!doctype html>\n" + text.lstrip()
    back = '\n<p class="gp-back"><a href="./">Guyght Phone</a> / <a href="docs.html">all the guides</a></p>'
    if re.search(r"<body[^>]*>", text, re.I):
        text = re.sub(r"(<body[^>]*>)", lambda m: m.group(1) + back, text, count=1, flags=re.I)
    elif "</style>" in text:  # (most of them have no <body> written out: what shows begins after their style)
        text = text.replace("</style>", "</style>" + back, 1)
    head = WEB_HEAD if "name=\"viewport\"" not in text and "name=viewport" not in text else WEB_HEAD.split("\n", 1)[1]
    if re.search(r"</head>", text, re.I):
        return re.sub(r"</head>", lambda m: head + "\n</head>", text, count=1, flags=re.I)
    if "<style" in text:  # (...and no <head> either: before their own style, so that theirs still has the last word)
        return text.replace("<style", head + "\n<style", 1)
    return re.sub(r"(<!doctype[^>]*>)", lambda m: m.group(1) + "\n" + head, text, count=1, flags=re.I)


def published(names=None):
    """The pictures and films that go to the web: those the REPO holds (git's list, staged ones too), never
    whatever lies in media/. A folder of camera originals dropped there carries where each was taken, and it was
    one build from being published (2026-12-29); what is to be published is added to git first."""
    if names is None:
        names = subprocess.run(["git", "-C", REPO, "ls-files", "-z", "--", "media", "docs/pictures"], capture_output=True, text=True, check=True).stdout.split("\0")
    return [n for n in names if re.search(r"\.(jpg|jpeg|png|gif|webp|mp4|webm|bin)$", n, re.I) and "-full" not in n and "every-frame" not in n and "1080" not in n
            and " copy" not in n  # (a working copy beside its picture, "device copy.jpg": in git since 2026-12-29 by the owner's own commit, on no page, not for the web)
            and os.path.exists(os.path.join(REPO, n))]  # (bin: the 3D viewer's meshes, media/models/web/NAME.bin, which it looks for under this flat name too)


def build(out):
    os.makedirs(out, exist_ok=True)
    made, missing = [], []
    # the guides
    for name in sorted(os.listdir(os.path.join(REPO, "docs"))):
        if not name.endswith(".md"):
            continue
        source = "docs/" + name
        body = relink(grids(as_video(only_what_is_there(pandoc(os.path.join(REPO, source)), source, missing), source)), source)
        target = "docs.html" if name == "README.md" else name[:-3] + ".html"
        page(out, target, title_of(body, name[:-3]), body, words(body), wide=name in ("rp2350-build.md", "build-hardware.md"))
        made.append(target)
    # the apps
    folder = os.path.join(REPO, "docs", "apps")
    stems = app_order([n[:-3] for n in os.listdir(folder) if n.endswith(".md") and n != "README.md"])
    cards = []
    for n, stem in enumerate(stems):
        source = "docs/apps/%s.md" % stem
        body = pandoc(os.path.join(REPO, source))
        title = title_of(body, stem)
        shot, thumb = shot_of(stem), ""
        if shot:  # (written as the doc's own folder would link it, so that as_video() and relink() treat it as any doc's picture)
            figure = '<figure class="gp-shot"><img src="../../%s" alt="%s on the panel" />%s</figure>' % (shot[0], html.escape(title), "<figcaption>%s</figcaption>" % SIMULATED if shot[1] else "")
            body = body.replace("</h1>", "</h1>\n" + figure, 1)
            small = shot[0][:-4] + ".png" if shot[0].endswith(".gif") else shot[0]  # (a film's still lies beside it)
            thumb = '<img src="%s" alt="" loading="lazy">' % flat(small) if os.path.exists(os.path.join(REPO, small)) else ""
        body = relink(as_video(body, source), source)
        before, after = stems[n - 1], stems[(n + 1) % len(stems)]
        body += '\n<p class="muted"><a href="app-%s.html">&larr; %s</a> &middot; <a href="apps.html">all apps</a> &middot; <a href="app-%s.html">%s &rarr;</a></p>' % (before, before, after, after)
        page(out, "app-%s.html" % stem, title, body, words(body))
        cards.append('<li><a href="app-%s.html">%s<span>%s<small>%s</small></span></a></li>' % (stem, thumb, html.escape(title), html.escape(words(body, 125))))
        made.append("app-%s.html" % stem)
    body = ("<h1>Apps and games</h1>\n<p>There's a page for each one. The same words are on the device, under Help on the first list, or press A and B "
            "together for half a second in any app.</p>\n<ul class=\"gp-apps cycle\">%s</ul>" % "".join(cards))
    page(out, "apps.html", "Apps and games", body, "A page for every app and game on the Guyght Phone.")
    made.append("apps.html")
    # the wiring pages, as they are
    for name in WIRING + ["rp2350-wiring.html"]:
        source = os.path.join(REPO, "docs" if name.startswith("rp2350") else "Beagle", name)
        if os.path.exists(source):
            text = open(source, encoding="utf-8", errors="replace").read()  # (their links to the archive's pages: to the repo, which has them)
            open(os.path.join(out, name), "w", encoding="utf-8").write(on_the_web(text.replace('href="../archive/', 'href="%s/blob/main/archive/' % GITHUB)))
            made.append(name)
    # pictures and films
    for rel in published():
        shutil.copyfile(os.path.join(REPO, rel), os.path.join(out, flat(rel)))
    viewer = os.path.join(REPO, "media", "models", "viewer.html")  # the case in 3D: a page of its own, as it is
    if os.path.exists(viewer):
        shutil.copyfile(viewer, os.path.join(out, "models-viewer.html"))
        made.append("models-viewer.html")
    # the landing page
    landing = os.path.join(HERE, "landing.html")
    if os.path.exists(landing):
        names = "".join('<li><a href="app-%s.html">%s</a></li>' % (s, html.escape(title_of(pandoc(os.path.join(REPO, "docs", "apps", s + ".md")), s))) for s in stems)
        open(os.path.join(out, "index.html"), "w").write(open(landing).read().replace("{{apps}}", names))
        made.append("index.html")
    if missing:
        print("left out of the pages, not made yet: " + "; ".join(missing))
    return made


def check():
    assert link("build-software.md", "docs/build-hardware.md") == "build-software.html"
    assert link("apps/", "docs/user-guide.md") == "apps.html" and link("apps/paint.md", "docs/README.md") == "app-paint.html" and link("../user-guide.md#power", "docs/apps/paint.md") == "user-guide.html#power"
    assert link("../Beagle/wiring-guide.html", "docs/build-hardware.md") == "wiring-guide.html" and link("rp2350-wiring.html", "docs/rp2350-build.md") == "rp2350-wiring.html"
    assert link("../Beagle/tmag_pins.h", "docs/build-hardware.md") == GITHUB + "/blob/main/Beagle/tmag_pins.h" and link("../mech/", "docs/build-hardware.md") == GITHUB + "/tree/main/mech"
    assert link("../Beagle/desk/README.md", "docs/README.md") == GITHUB + "/blob/main/Beagle/desk/README.md" and link("README.md", "docs/README.md") == "docs.html"
    assert link("pictures/menu.png", "docs/rp2350-build.md") == "pictures-menu.png" and link("../media/apps/paint.jpg", "docs/user-guide.md") == "apps-paint.jpg"
    assert link("../media/models/viewer.html", "docs/case.md") == "models-viewer.html" and flat("media/models/web/shell.bin") == "models-web-shell.bin"
    assert link("../LICENSE", "docs/open-questions.md") == GITHUB + "/blob/main/LICENSE"  # (a file with no ending is still a file)
    assert link("https://jumperless.org", "docs/x.md") == "https://jumperless.org" and link("#power", "docs/x.md") == "#power"
    assert shot_of("hubba") == ("media/filmed/hubba.gif", False) and shot_of("testolomew") == ("media/photos/testolomew.jpg", False) and shot_of("paint") == ("media/screens/paint.gif", True) and shot_of("calibrate") is None
    assert flat("media/timelapse/guyghtphone-60s.mp4") == "timelapse-guyghtphone-60s.mp4" and flat("docs/pictures/menu.png") == "pictures-menu.png"
    assert relink('<a href="roadmap.md">x</a><img src="pictures/a.png">', "docs/README.md") == '<a href="roadmap.html">x</a><img src="pictures-a.png">'
    gone = []
    assert only_what_is_there('<p><img src="../media/no-such-film.gif" alt="x" /></p><p>a <img src="no.png" alt="y"> b</p><p><img src="https://x/y.png" alt="z"></p>', "docs/x.md", gone) == '<p>a  b</p><p><img src="https://x/y.png" alt="z"></p>' and len(gone) == 2
    assert as_video('<p><img src="../media/no-such-film.gif" alt="x" /></p>', "docs/x.md") == '<p><img src="../media/no-such-film.gif" alt="x" /></p>'
    assert relink('<video poster="../media/screens/a.png"><source src="../media/screens/a.mp4">', "docs/x.md") == '<video poster="screens-a.png"><source src="screens-a.mp4">'
    assert app_order(["paint", "help", "3body", "desktop"]) == ["desktop", "help", "3body", "paint"]
    assert words("<h1>T</h1><p>One <b>two</b>\nthree.</p>") == "One two three." and words('<p><img src="a.png" alt="x" /></p><p>Then words.</p>') == "Then words." and words("<h1>T</h1>") == ""
    assert shot_of("no-such-app") is None and shot_of("glow") == ("media/screens/light.gif", True)  # (Glow shows the light alone: that film is its picture)
    assert as_video('<figure><img src="../../media/screens/light.gif" alt="Glow on the panel" /></figure>', "docs/apps/glow.md").count("<video") == 1
    assert published(["media/device.jpg", "media/no-such.jpg", "media/timelapse/x-1080p.mp4", "media/notes.txt"]) == ["media/device.jpg"]
    assert published() and not [n for n in published() if "GuyghtphoneImages" in n or " copy" in n], "camera originals or stray copies would go to the web"
    assert published(["media/device.jpg", "media/device copy.jpg"]) == ["media/device.jpg"]
    bare, whole = on_the_web('<html><head><title>x</title></head><body class="a"><a href="../wiring.html">../wiring.html</a></body></html>'), on_the_web('<!doctype html><html><head><meta name="viewport" content="width=device-width"></head><body><p>x</p></body></html>')
    plain = on_the_web('<meta charset="utf-8">\n<title>t</title>\n<style>\nbody{margin:0}\n</style>\n<header><h1>W</h1></header>')  # (as most of them are written: no <head>, no <body>)
    assert plain.startswith("<!doctype html>\n<meta charset") and plain.count("viewport") == 1 and plain.index("added by site/build_site.py") < plain.index("body{margin:0}") < plain.index('<p class="gp-back">') < plain.index("<header>")
    assert bare.startswith("<!doctype html>") and bare.count("viewport") == 1 and 'href="rp2350-wiring.html">rp2350-wiring.html<' in bare and bare.index("gp-back\"><a") > bare.index('<body class="a">') and whole.count("<!doctype") == 1 and whole.count("viewport") == 1 and whole.count("gp-back") == 2
    assert words("<p>One sentence here. And a second one that runs on and on past the end.</p>", 40) == "One sentence here." and words("<p>No stop anywhere in this long line of words at all</p>", 20) == "No stop anywhere in..."
    wrap = lambda head, rows: '<div class="table-wrap"><table><thead><tr>%s</tr></thead><tbody>%s</tbody></table></div>' % ("".join("<th>%s</th>" % h for h in head), "".join("<tr>%s</tr>" % "".join('<td style="text-align: center;">%s</td>' % c for c in r) for r in rows))
    film = '<video class="gp-film" poster="b.png"><source src="b.mp4"><img src="b.gif" alt="B"></video>'
    assert grids(wrap(["", ""], [['<img src="a.jpg" width="330" alt="A" />', film], ["Cap <strong>A</strong>.", "Cap B."], ['<img src="c.jpg" alt="C" />', ""], ["Cap C.", ""]])) == (
        '<div class="gp-grid cols-2"><figure><img src="a.jpg" width="330" alt="A" /><figcaption>Cap <strong>A</strong>.</figcaption></figure><figure>' + film + '<figcaption>Cap B.</figcaption></figure>'
        '<figure><img src="c.jpg" alt="C" /><figcaption>Cap C.</figcaption></figure></div>')  # pictures over their words, an empty cell left out
    assert "gp-grid" in grids(wrap(["", ""], [['<img src="a.jpg" />', '<img src="b.jpg" />']]).replace("<thead><tr><th></th><th></th></tr></thead>", ""))  # (as pandoc writes it: no heading at all)
    assert grids(wrap(["", "", "", ""], [['<img src="a.jpg" />'] * 4])).count("<figure>") == 4 and 'cols-4' in grids(wrap(["", "", "", ""], [['<img src="a.jpg" />'] * 4]))
    beside = wrap(["", ""], [['<img src="a.jpg" width="96" alt="" />', '<a href="tour.md">Tour</a> words']])
    assert grids(beside) == beside.replace("<thead><tr><th></th><th></th></tr></thead>", "") and grids(wrap(["File", "What"], [['<img src="a.jpg" />', "x"]])) == wrap(["File", "What"], [['<img src="a.jpg" />', "x"]])  # a picture beside words stays a table, without its empty heading; a table with a heading is left alone
    print("build_site.py: all of it passed")


if __name__ == "__main__":
    if "--check" in sys.argv:
        check()
    else:
        out = next((a for a in sys.argv[1:] if not a.startswith("-")), os.path.join(os.path.dirname(REPO), "slopswap", "guyghtphone"))
        made = build(out)
        print("%d pages in %s" % (len(made), out))
