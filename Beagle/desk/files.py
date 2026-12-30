#!/usr/bin/env python3
"""Files: the board's folders as a list (listapp.py). Under "< Back", which leaves the app in
whatever folder it shows (listapp.py's own, over every list that has none: 2026-12-28), the
first row is the folder being shown: a tap on it goes up. A tap on a folder goes in; a tap on a file opens it in the
Terminal app with `less` (q leaves it). Folders first, then files with their sizes.

    python3 files.py [FOLDER]      begins there instead of the home folder
    python3 files.py --check       the listing, without an X server

ponytail: names that begin with a dot are left out, and a file is only ever read, never
moved or removed. Add those when someone needs them from the panel.
"""
import os, signal, subprocess, sys

import listapp

HERE = os.path.dirname(os.path.abspath(__file__))


def size(n):  # a file's size in a few characters
    for unit in (" B", " K", " M", " G"):  # (bytes say so too: "589" beside "282 K" read as a count)
        if n < 1000:
            return f"{n:.0f}{unit}" if n >= 10 or unit == " B" else f"{n:.1f}{unit}"
        n /= 1024
    return f"{n:.0f} T"


def listing(folder):  # -> [(name, is a folder, its size as text)]: folders first, each in the order of the alphabet
    try:
        names = [n for n in os.listdir(folder) if not n.startswith(".")]
    except OSError:
        return []
    out = []
    for name in names:
        path = os.path.join(folder, name)
        try:
            out.append((name, os.path.isdir(path), "" if os.path.isdir(path) else size(os.path.getsize(path))))
        except OSError:  # (a link to nothing)
            out.append((name, False, ""))
    return sorted(out, key=lambda e: (not e[1], e[0].casefold()))


def main():
    at = [os.path.abspath(next((a for a in sys.argv[1:] if not a.startswith("-") and os.path.isdir(a)), os.path.expanduser("~")))]

    shown = []  # the folder's listing as the rows were last made of it: a tap is on what was shown, not on what the folder has by then

    def rows():
        shown[:] = listing(at[0])
        return [("^ " + (os.path.basename(at[0]) or "/"), "up" if at[0] != "/" else "")] + [(n + "/" if d else n, s) for n, d, s in shown] + [("(empty)", "")] * (not shown)  # (an empty folder says so: a tap on that row is on nothing)

    def tap(row, _):
        if row == 0:
            at[0] = os.path.dirname(at[0])
            return
        if not 0 < row <= len(shown):
            return
        name, folder, _ = shown[row - 1]
        path = os.path.join(at[0], name)
        if folder:
            at[0] = path
        else:
            subprocess.Popen([HERE + "/apps/terminal", "-e", "less", path], start_new_session=True, stdin=subprocess.DEVNULL,
                             preexec_fn=lambda: signal.signal(signal.SIGCHLD, signal.SIG_DFL))  # (the viewer waits for its own children as usual)

    signal.signal(signal.SIGCHLD, signal.SIG_IGN)  # (the viewers it starts are not waited for: none is left a zombie)
    listapp.run("Files", rows, tap, every=2.0)


def check():
    import tempfile
    with tempfile.TemporaryDirectory() as t:
        os.mkdir(t + "/zoo"), os.mkdir(t + "/Apps")
        for name, n in (("b.txt", 5), ("A.txt", 2048), (".hidden", 1)):
            open(os.path.join(t, name), "w").write("x" * n)
        os.symlink(t + "/nothing", t + "/broken")
        assert listing(t) == [("Apps", True, ""), ("zoo", True, ""), ("A.txt", False, "2.0 K"), ("b.txt", False, "5 B"), ("broken", False, "")], listing(t)
    assert listing("/no/such/folder") == []
    assert (size(0), size(999), size(1024), size(15 * 1024), size(3 * 1024**3)) == ("0 B", "999 B", "1.0 K", "15 K", "3.0 G")
    print("files.py: all of it passed")


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
