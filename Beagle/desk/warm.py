#!/usr/bin/env python3
"""The desk's Python apps kept warm: one process that has Python and the X library loaded
already, and starts an app as a copy of itself.

Measured on the board, 2026-12-12: a tap on "Settings" showed its bar at once and the app
0.65 s later. Of that, 0.21 s is Python starting, 0.34 s is `import Xlib`, and the app's own
start is the small rest. All of the first two is the same for every start of every app, so it
is done once, here, when the desktop begins; a start is then a fork (the copy has all of it)
and the app's own file run as `python3 app.py` would run it.

deskd.py starts this and writes an app's name a line to its input (WARM in deskd.py is the
same list as APPS here). Everything else (the terminal, Testolomew, Hubba) starts as before.

A copy runs what was loaded when THIS process began. So that a changed file is never run as
it was: if any .py of this folder is newer than this process, the app is started the slow
way from its file, and this process begins itself again.

    python3 warm.py --check
"""
import glob, os, signal, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
APPS = {"settings": "settings.py", "files": "files.py", "diagnostics": "diag.py", "paint": "paint.py", "bricks": "bricks.py", "tools": "tools.py", "dream": "dream.py", "3body": "dream.py --app", "glow": "glow.py", "motion": "motion.py", "buttons": "buttons.py"}  # the name deskd.py knows the app by (apps/NAME) -> its file here, and the words it is started with, if any


def newest(folder=HERE):
    return max(os.stat(p).st_mtime for p in glob.glob(folder + "/*.py"))


def run(code, path, args=()):
    """A copy of this process becomes the app: its file's code run as the main program."""
    if os.fork():
        return
    try:
        os.setsid()  # (its own session, as deskd.py starts the other apps)
        os.dup2(os.open(os.devnull, os.O_RDONLY), 0)  # (not deskd.py's pipe)
        signal.signal(signal.SIGCHLD, signal.SIG_DFL)  # the app waits for its own children as usual
        sys.argv = [path, *args]
        exec(code, {"__name__": "__main__", "__file__": path})
    except SystemExit:
        pass
    except BaseException as gone_away:
        if type(gone_away).__name__ != "ConnectionClosedError":  # (cut off: how the desk's Light skin closes an app, deskd.py. Not an error, and it was a traceback in the journal each time: Settings and every other list)
            import traceback
            traceback.print_exc()
    finally:
        sys.stdout.flush(), sys.stderr.flush()
        os._exit(0)


def main():
    began = time.time()
    sys.path.insert(0, HERE)
    import Xlib.display, Xlib.error, Xlib.ext, Xlib.X, Xlib.XK  # the third of a second
    for _, module in Xlib.ext.__extensions__:  # ...and the X extensions' modules, which the library loads at every connection for each the server has: another 0.4 s (2026-12-12: a start was still 0.5 s without these)
        __import__("Xlib.ext." + module)
    try:
        import diag, files, listapp, probe, settings  # and what the apps load of this folder (none of them does anything when loaded)
        code = {name: compile(open(HERE + "/" + file).read(), HERE + "/" + file, "exec") for name, file in ((name, words.split()[0]) for name, words in APPS.items()) if os.path.exists(HERE + "/" + file)}  # (one that is not there yet is simply not warm)
    except Exception:  # one of them does not load (a file half copied, a slip in one): each app the slow way, where its own error shows and the others still start
        import traceback
        traceback.print_exc()
        code = None
    signal.signal(signal.SIGCHLD, signal.SIG_IGN)  # the apps are not waited for
    for line in sys.stdin:  # (deskd.py gone: the input ends, and so does this)
        name = line.strip()
        if name not in APPS:
            continue
        if code is None or name not in code or newest() > began:  # a file changed since: the app from its file, and this process afresh
            subprocess.Popen([HERE + "/apps/" + name], start_new_session=True, stdin=subprocess.DEVNULL, preexec_fn=lambda: signal.signal(signal.SIGCHLD, signal.SIG_DFL))
            os.execv(sys.executable, [sys.executable, os.path.abspath(__file__)])
        file, *words = APPS[name].split()
        run(code[name], HERE + "/" + file, words)


def check():
    import tempfile
    with tempfile.TemporaryDirectory() as d:
        out = d + "/said"
        run(compile("import sys\nif __name__ == '__main__': open(%r, 'w').write(' '.join(sys.argv))" % out, d + "/app.py", "exec"), d + "/app.py", ["x"])
        end = time.time() + 2
        while not os.path.exists(out) and time.time() < end:
            time.sleep(0.01)
        time.sleep(0.05)
        assert open(out).read() == d + "/app.py x"  # the copy ran the code as the main program, with its own arguments
        open(d + "/a.py", "w").close()
        was = newest(d)
        assert was <= time.time()
        os.utime(d + "/a.py", (was + 5, was + 5))
        assert newest(d) == was + 5  # a file touched later is seen
    assert all(os.path.exists(HERE + "/" + f.split()[0]) and os.path.exists(HERE + "/apps/" + n) for n, f in APPS.items())  # every app named here is one
    os.wait()
    print("warm.py: all of it passed")


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
