#!/usr/bin/env python3
"""Help: a page of words for every app and game (help/NAME.md beside this file), read on the panel as a list
(listapp.py). Kevin, 2026-12-27: "make an explainer page for every app and game and allow the user to read it as a
help menu from within the game and in the docs/github". The same files are the docs' pages (the repo's docs/apps/,
made from them), so there is one text an app.

    python3 help.py            the list of pages (its "< Back" is listapp.py's, and leaves); a tap opens one, its "< Back" is the list again
    python3 help.py NAME       that app's page at once (deskd.py: A and B together in an app, with the name of the
                               window in front); "< Back", or B, leaves. A name no page has: the list
    python3 help.py --check    the reading, the finding and the wrapping, without an X server

A page is a little Markdown and nothing else: "# Name" first, then words, "## Heading" lines, and "- " bullets.
On the panel a heading is a line in capitals with a gap above it, a bullet hangs under its dash, and lines are cut
where the words stop fitting (measured in the list's own face). The drum moves down the lines, a page at its end;
Next is the next page.

ponytail: an app goes on under its help (a game's ball keeps flying). Stop the app (SIGSTOP by its window's process)
while the help has the screen if that ever costs somebody a game.
"""
import glob, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FIRST = "desktop"  # the page that is the list's first row: the desktop itself


def parse(text):
    """A page's text -> (its name, [(heading, [paragraph or "- bullet", ...]), ...]); the words before the first
    heading are under the heading ""."""
    name, parts = "", [("", [])]
    for line in text.splitlines():
        line = line.strip()
        if line.startswith("# ") and not name:
            name = line[2:].strip()
        elif line.startswith("## "):
            parts.append((line[3:].strip(), []))
        elif line.startswith("- "):
            parts[-1][1].append("- " + line[2:].strip())
        elif line and parts[-1][1] and not parts[-1][1][-1].startswith("- ") and not parts[-1][1][-1].endswith("\n"):
            parts[-1][1][-1] += " " + line  # (a paragraph written over several lines)
        elif line:
            parts[-1][1].append(line)
        elif parts[-1][1] and not parts[-1][1][-1].endswith("\n"):
            parts[-1][1][-1] += "\n"  # (a blank line ends a paragraph: the next line begins another)
    return name, [(heading, [p.rstrip("\n") for p in words]) for heading, words in parts if heading or words]


def wrap(words, fits, hang=""):
    """Words -> lines that fit (fits(line) says so), the lines after the first begun with `hang`. A word too long
    for a line stands alone on one."""
    lines = []
    for word in words.split():
        if lines and fits(lines[-1] + " " + word):
            lines[-1] += " " + word
        else:
            lines.append((hang if lines else "") + word)
    return lines


def lines_of(page, fits):
    """A parsed page -> the lines the panel shows under its "< Back": the words, a gap and the heading in capitals
    before each part, a bullet's later lines hung under its first word."""
    out = []
    for heading, words in page[1]:
        if heading:
            out += [""] * bool(out) + [heading.upper()]
        for n, para in enumerate(words):
            out += [""] * bool(n and not para.startswith("- ") and out and out[-1]) + wrap(para, fits, "  " if para.startswith("- ") else "")
    return out


def key(name):  # a name as it is looked up: "3 Body", "3body" and "3BODY.md" are one
    return re.sub(r"[^a-z0-9]", "", name.lower().removesuffix(".md"))


def find(name, pages):
    """The page for a name (a file's, or a window's as the desktop has it) -> its file's name, or None: by the
    file's name first, then by the page's own."""
    want = key(name)
    return next((stem for stem in pages if want and key(stem) == want), None) or next((stem for stem, page in pages.items() if want and key(page[0]) == want), None)


def read(folder=HERE + "/help"):  # -> {the file's name without .md: its parsed page}
    pages = {}
    for path in sorted(glob.glob(folder + "/*.md")):
        try:
            pages[os.path.basename(path)[:-3]] = parse(open(path, encoding="utf-8", errors="replace").read())
        except OSError:
            pass
    return {stem: page if page[0] else (stem.capitalize(), page[1]) for stem, page in pages.items()}


def order(pages):  # the list's: the desktop's page first, then by name
    return sorted(pages, key=lambda stem: (stem != FIRST, pages[stem][0].casefold()))


def main():
    import listapp
    from Xlib import display

    pages = read()
    asked = next((a for a in sys.argv[1:] if not a.startswith("-")), "")
    at = [find(asked, pages)]  # the page that shows; None: the list
    direct = at[0] is not None  # begun for one app: its "< Back" leaves
    d = display.Display()
    face = d.open_font(next(name for name in listapp.FONTS if d.list_fonts(name, 1)))
    light = os.environ.get("DESK_SKIN") == "light"
    room = (135 if light else 125) - 2 * listapp.EDGE - listapp.GUTTER * light  # (the Light skin's window is the screen's width, less the pages' marks; the Mac skin's is listapp's own)
    widths = {}

    def fits(line):
        if line not in widths:
            widths[line] = face.query_text_extents(line.encode("latin-1", "replace")).overall_width
        return widths[line] <= room

    shown = {}  # a page's lines, made once

    def rows():
        if at[0] is None:
            return [(pages[stem][0], "") for stem in order(pages)] or [("No help pages", "")]
        if at[0] not in shown:
            shown[at[0]] = lines_of(pages[at[0]], fits)
        return [("< Back", pages[at[0]][0])] + [(line, "") for line in shown[at[0]]]

    def tap(row, _):
        if at[0] is None:
            if row < len(pages):
                at[0] = order(pages)[row]
        elif row == 0:
            if direct:
                sys.exit(0)
            at[0] = None

    listapp.run("Help", rows, tap, every=30.0)


def check():
    page = parse("# Paint\nA drawing app on\nthe whole screen.\n\nSecond paragraph.\n\n## Controls\n- Wand: touch the glass to draw, and lift.\n- Drum: the mark.\n\n## Leaving\nTap the top line.\n")
    assert page == ("Paint", [("", ["A drawing app on the whole screen.", "Second paragraph."]), ("Controls", ["- Wand: touch the glass to draw, and lift.", "- Drum: the mark."]), ("Leaving", ["Tap the top line."])]), page
    fits = lambda line: len(line) <= 16
    assert wrap("touch the glass to draw, and lift", fits) == ["touch the glass", "to draw, and", "lift"] and wrap("- a bb ccc dddd eeeee ffffff", fits, "  ") == ["- a bb ccc dddd", "  eeeee ffffff"]
    assert wrap("supercalifragilisticexpialidocious is long", fits) == ["supercalifragilisticexpialidocious", "is long"] and wrap("", fits) == []
    lines = lines_of(page, fits)
    assert lines == ["A drawing app on", "the whole", "screen.", "", "Second", "paragraph.", "", "CONTROLS", "- Wand: touch", "  the glass to", "  draw, and", "  lift.", "- Drum: the", "  mark.", "", "LEAVING", "Tap the top", "line."], lines
    assert all(fits(line) for line in lines)
    pages = {"3body": ("3 Body", []), "paint": page, "desktop": ("guyghtOS", []), "diagnostics": ("Diagnostics", [])}
    assert find("Paint", pages) == "paint" and find("3 Body", pages) == "3body" and find("3body.md", pages) == "3body" and find("GuyghtOS", pages) == "desktop" and find("Nothing", pages) is None and find("", pages) is None
    assert order(pages) == ["desktop", "3body", "diagnostics", "paint"]
    assert parse("no title\n## A\nb") == ("", [("", ["no title"]), ("A", ["b"])])
    # the pages that are there: each has a name, words, and nothing the panel's face cannot show; every app in apps/ has one
    there = read()
    for stem, (name, parts) in there.items():
        assert name and parts and all(ord(c) < 128 for _, words in parts for para in words for c in para), stem
    apps = {os.path.basename(p) for p in glob.glob(HERE + "/apps/*") if "." not in os.path.basename(p)}
    missing = sorted(a for a in apps if find(a, there) is None) if there else []
    assert not missing, "apps with no help page: %s" % missing
    print("help.py: all of it passed (%d pages)" % len(there))


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
