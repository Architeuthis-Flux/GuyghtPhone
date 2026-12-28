#!/usr/bin/env python3
"""scenes.py: the films in the docs, each made from its scene: where the wand goes, and what it does on the way.

    python3 scenes.py --list
    python3 scenes.py NAME ...        make those (OUT=folder: where the films go; default ./films)
    python3 scenes.py --check

A scene is a few lines of Python at the foot of this file: the wand comes in, goes somewhere, taps, draws, leaves.
Making one:

  1. the wand's way is written as a path (path.txt: its tip's place and height sixty times a second, with the
     little sway of a hand)
  2. wandsim plays the path to the device's own fit and light, on sensors made of software (wandsim.cpp):
     track.txt, what the fit made of it, and glow.rgba, the light
  3. a scene that shows the desktop: the track is played, on the device, to a second desktop that nobody sees, and
     that desktop's screen is filmed (desk.sh, record.py). Only while nobody is at the real one (desk.sh away).
     If that desktop changed the light on the way (it dims it while some apps show), wandsim plays once more
     with those changes at their times, for the light
  4. film.py lays the light over the screen as Hubba does, shows it as LEDs, and draws the wand: NAME.mp4,
     NAME.gif, NAME.png

The device is reached through ../first-run/bbn (BBN_HOST: its address). A scene with no desktop (the light alone on
a dark screen) needs no device at all.
"""
import math, os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "desk"))
GLASS, HOVER = 10.0, 32.0  # the glass over the sensors, mm, and how high the wand is carried
PRESS = GLASS - 0.6  # ...and where it is when it touches (the fit's height just under 0)
BBN = os.path.join(HERE, "..", "first-run", "bbn")
THERE = "/tmp/sim"  # on the device


class Wand:
    """The wand's way: its tip over pixel x, y of the picture, z mm over the sensors, at each moment."""

    def __init__(self, lean=(0.35, 0.35)):
        self.t, self.rows, self.at, self.lean = 0.0, [], None, lean

    def _row(self, x, y, z):
        if z >= 0:  # a hand is never still: a slow sway of a third of a pixel, more in the air than on the glass
            air = min(1.0, max(0.0, (z - GLASS) / 10))
            x += (0.35 * math.sin(2.1 * self.t + 1) + 0.2 * math.sin(5.3 * self.t)) * (0.4 + 0.6 * air)
            y += (0.35 * math.sin(1.7 * self.t) + 0.2 * math.sin(4.6 * self.t + 2)) * (0.4 + 0.6 * air)
            z += 0.5 * math.sin(1.3 * self.t + 0.5) * air
        self.rows.append("%.4f %.2f %.2f %.2f %.3f %.3f" % (self.t, x, y, z, *self.lean))

    def away(self, seconds=0.4):
        """Lifted off and out of reach, for so long."""
        if self.at:
            x, y, z = self.at
            self.to(x + 18, y + 18, 75, 0.35)
        self._row(0, 0, -1)
        self.t += seconds
        self._row(0, 0, -1)
        self.at = None
        return self

    def to(self, x, y, z=HOVER, seconds=None):
        """Glide there: slow away, quick between, slow in. From nowhere: in from the lower right, high up."""
        if self.at is None:
            self.at = (min(x + 45, 150), min(y + 55, 185), 70)
            self._row(*self.at)
        x0, y0, z0 = self.at
        if seconds is None:  # by how far it is: a hand crosses the panel in about a second
            seconds = max(0.18, min(1.3, math.dist((x0, y0, z0), (x, y, z)) / 95))
        n = max(1, round(seconds * 60))
        for i in range(1, n + 1):
            k = i / n
            k = k * k * (3 - 2 * k)
            self.t += seconds / n
            self._row(x0 + (x - x0) * k, y0 + (y - y0) * k, z0 + (z - z0) * k)
        self.at = (x, y, z)
        return self

    def hold(self, seconds):
        for _ in range(max(1, round(seconds * 60))):
            self.t += 1 / 60
            self._row(*self.at)
        return self

    def tap(self, x, y, wait=0.5):
        """Over it, down onto the glass, up again; then a moment to see what came of it."""
        self.to(x, y, HOVER * 0.75).to(x, y, PRESS, 0.2).hold(0.14).to(x, y, HOVER * 0.6, 0.22)
        return self.hold(wait)

    def stroke(self, points, speed=70.0):
        """Down at the first point, along the others on the glass at so many pixels a second, and up."""
        (x, y), rest = points[0], points[1:]
        self.to(x, y, HOVER * 0.6).to(x, y, PRESS, 0.2).hold(0.08)
        for nx, ny in rest:
            self.to(nx, ny, PRESS, max(0.03, math.dist(self.at[:2], (nx, ny)) / speed))
        x, y = self.at[:2]
        return self.to(x, y, HOVER * 0.6, 0.22)

    def text(self, says=()):
        return "".join(row + "\n" for row in self.rows) + "".join("say %.4f %s\n" % one for one in says)


def lever_lines():
    """The fit's and the light's levers for wandsim: light.txt's settings as the desktop would hand them to Hubba."""
    import probe
    settings = {"probe_flip": "none", "probe_touch": "12"}
    for line in open(os.path.join(HERE, "light.txt")):
        if "=" in line and not line.startswith("#"):
            name, value = line.strip().split("=", 1)
            settings[name] = value
    return probe.levers(settings).splitlines()


def changes(fit_text, first):
    """What the desktop changed of the levers on its way (record.py's fit.txt, "T line"), against what the run
    began with: [(T, line)] for wandsim's "say" lines. The light's alone: the map and the glass are the scene's."""
    was = {line.split("=")[0]: line for line in first}
    out = []
    for row in fit_text.splitlines():
        t, _, line = row.partition(" ")
        name = line.split("=")[0]
        if name.startswith("glow ") and was.get(name) != line:
            was[name] = line
            out.append((max(0.0, float(t)), line))
    return out


def sh(*words, **more):
    return subprocess.run(words, check=True, **more)


def there(command, **more):  # a command on the device
    return subprocess.run([BBN, command], **more)


def make(name, out):
    scene = SCENES[name]
    run = os.path.join(out, "runs", name)
    os.makedirs(run, exist_ok=True)
    wand = Wand()
    scene["way"](wand)
    levers = lever_lines() + scene.get("levers", [])
    path = os.path.join(run, "path.txt")
    desktop = scene.get("desktop", True)
    if desktop and there("sh ~/Hubba/Beagle/sim/desk.sh away").returncode:
        print("%s: somebody is at the device (or it is not there): not filmed" % name)
        return False
    open(path, "w").write(wand.text())
    sh("nice", "-n", "15", os.path.join(HERE, "wandsim.out"), path, run, *levers)
    if desktop:
        settings = " ".join("'%s'" % line for line in scene.get("settings", []))
        if there("sh ~/Hubba/Beagle/sim/desk.sh start %s && mkdir -p %s/out && cat > %s/track.txt" % (settings, THERE, THERE), stdin=open(os.path.join(run, "track.txt"))).returncode:
            sys.exit("%s: the hidden desktop did not start" % name)
        try:
            there("cd ~/Hubba/Beagle/sim && rm -f %s/out/* && HUBBA_RUN=%s/run python3 record.py %s/track.txt %s/out" % (THERE, THERE, THERE, THERE), check=True)
            for file in ("screen.bgrx", "screen.txt", "fit.txt"):
                with open(os.path.join(run, file), "wb") as to:
                    there("cat %s/out/%s" % (THERE, file), stdout=to, check=True)
        finally:
            there("sh ~/Hubba/Beagle/sim/desk.sh stop")
        says = changes(open(os.path.join(run, "fit.txt")).read(), levers)
        if says:  # the light once more, with what the desktop did to it on the way (the track stays the first run's: the screen was filmed to it)
            again = os.path.join(run, "again")
            os.makedirs(again, exist_ok=True)
            open(os.path.join(again, "path.txt"), "w").write(wand.text(says))
            sh("nice", "-n", "15", os.path.join(HERE, "wandsim.out"), os.path.join(again, "path.txt"), again, *levers)
            for file in ("glow.rgba", "glow.txt"):
                os.replace(os.path.join(again, file), os.path.join(run, file))
            print("%s: the light again, with %d changes the desktop made (%s)" % (name, len(says), "; ".join(line for _, line in says[:4])))
    if not scene.get("film", True):  # (a look round: the run is kept, no film is made of it)
        return True
    words = [sys.executable, os.path.join(HERE, "film.py"), run, os.path.join(out, name)]
    for key in ("from", "to", "still", "gif-width"):
        if key in scene:
            words += ["--" + key, str(scene[key])]
    sh("nice", "-n", "15", *words)
    return True


# The scenes. The first list's rows, as its picture has them: Games 27, Apps 45, System 64, Tools 83, Settings 102,
# Help 121 down the picture, their words from 8 across.
def light_alone(w):  # nothing on the screen: the wand's light and nothing else (what the Glow app is)
    w.to(96, 118, 38).to(67, 80, 30, 0.9)
    for i in range(1, 49):  # a loop and a half, coming down as it goes
        a = i / 48 * 3 * math.pi
        w.to(67 + 38 * math.sin(a), 80 - 44 * math.sin(a / 2) * math.cos(a) * 0.9, 30 - 14 * i / 48, 0.045)
    w.to(40, 46, 16, 0.4).tap(40, 46, 0.3).tap(92, 60, 0.3)
    w.stroke([(30, 110), (50, 128), (75, 112), (100, 130)], 80).away(0.5)


ROWS = dict(games=27, apps=45, system=64, tools=83, settings=102, help=121)  # the first list's rows, down the picture


def look(*taps):  # a look round: tap each place in turn and wait, no film (the run's last picture says what is there)
    def way(w):
        w.to(100, 140).hold(0.3)
        for x, y in taps:
            w.tap(x, y, 1.2)
        w.hold(0.8).away(0.2)
    return dict(way=way, film=False)


SCENES = {
    "light": dict(way=light_alone, desktop=False, still=2.6),
    **{"x-" + name: look((30, y)) for name, y in ROWS.items()},
}


def check():
    w = Wand().to(67, 80).tap(20, 30).stroke([(10, 10), (40, 10)]).away()
    rows = [[float(v) for v in row.split()] for row in w.rows]
    times = [r[0] for r in rows]
    assert times == sorted(times) and abs(rows[0][3] - 70) < 1 and rows[-1][3] == -1 and min(r[3] for r in rows if r[3] >= 0) < GLASS  # it comes in high, touches the glass, and is gone at the end
    on = [r for r in rows if 0 <= r[3] < GLASS]
    assert any(abs(r[1] - 20) < 1 and abs(r[2] - 30) < 1 for r in on) and any(abs(r[1] - 40) < 1 and abs(r[2] - 10) < 1 for r in on)
    assert "say 1.5000 glow bright=0.1" in w.text([(1.5, "glow bright=0.1")])
    first = ["present=0.03", "glow bright=1", "glow on=on"]
    assert changes("0.0000 glow bright=1\n0.0000 map=1 2 3\n3.2000 glow bright=0.15\n3.3 plane=9 0 0\n8.1 glow bright=1\n", first) == [(3.2, "glow bright=0.15"), (8.1, "glow bright=1")]
    lines = lever_lines()
    assert "map=0 0.8 67 0.8 0 79.5" in lines and "plane=10 0 0" in lines and any(line.startswith("glow ") for line in lines)  # the picture's pixels as wandsim.cpp places the magnet, the glass at GLASS
    print("scenes.py: all of it passed")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a == ["--check"]:
        check()
    elif a == ["--list"] or not a:
        print(__doc__ if not a else "\n".join(SCENES))
    else:
        out = os.path.abspath(os.environ.get("OUT", "films"))
        for name in a:
            print("%s: %s" % (name, "made" if make(name, out) else "NOT made"), flush=True)
