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
a dark screen) needs no device at all, and neither does one of Sand, Circuit or Semi alone (`app=`): those three
are C++ with their pictures made apart from their windows, so appsim.cpp runs them here, with the taps the
desktop's own rule (desk/probe.py) makes of the fit's lines. The desktop's arrow in the corner is not in those.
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
        self.begins = None  # where the film begins, if not at the path's start (cut())
        self.other = []  # the other hand's controls on the way: (time, the line Hubba would say to the desktop)

    def drum(self, way, clicks=1):
        """The drum turned so many clicks (way 1: the way that takes a thing right or down; -1 the other)."""
        for _ in range(clicks):
            self.other += [(self.t, "b %d 1" % (5 if way > 0 else 4)), (self.t + 0.03, "b %d 0" % (5 if way > 0 else 4))]
            self.hold(0.12)
        return self

    def push(self):
        """The drum pushed in and let go."""
        self.other += [(self.t, "k KP_Enter 1"), (self.t + 0.08, "k KP_Enter 0")]
        return self.hold(0.15)

    def cut(self):
        """The film begins here: what went before (the way to the app through the list) is played, not shown."""
        self.begins = self.t
        return self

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
        if z is None:  # (as high as it is)
            z = self.at[2] if self.at else HOVER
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


def events(track_text):
    """The fit's lines as the desktop's pointer: moves and the touch, by desk/probe.py's own rule (the height that is
    a touch, the tip that slides as it lands) -> appsim's lines, "T m X Y" and "T b 1|0", the last one the end."""
    import probe
    pointer, out, t = probe.Probe({"probe_flip": "none", "probe_touch": "12"}), [], 0.0
    for line in track_text.splitlines():
        t, x, y, z, ok, error, px, py, height = (float(v) for v in line.split()[:9])
        for e in pointer.feed(x, y, z, bool(ok), t, error, px, py, height) + pointer.tick(t):
            if e[0] in "mb":
                out.append("%.4f %s %s" % (t, e[0], " ".join(str(int(v)) for v in e[1:])))
    return "".join(line + "\n" for line in out + ["%.4f m %d %d" % (t, *pointer.px)])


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
    desktop = scene.get("desktop", True) and "app" not in scene
    if desktop and there("sh ~/Hubba/Beagle/sim/desk.sh away").returncode:
        print("%s: somebody is at the device (or it is not there): not filmed" % name)
        return False
    open(path, "w").write(wand.text())
    sh("nice", "-n", "15", os.path.join(HERE, "wandsim.out"), path, run, *levers)
    if desktop:
        settings = " ".join("'%s'" % line for line in scene.get("settings", []))
        if there("sh ~/Hubba/Beagle/sim/desk.sh start %s && mkdir -p %s/out && cat > %s/track.txt" % (settings, THERE, THERE), stdin=open(os.path.join(run, "track.txt"))).returncode:
            sys.exit("%s: the hidden desktop did not start" % name)
        open(os.path.join(run, "input.txt"), "w").write("".join("%.4f %s\n" % one for one in wand.other))
        for file in ("tmag.txt", "glow.txt", "input.txt"):  # (the made-up sensors' table and the fit's report, for that desktop's Diagnostics; the other hand's controls: record.py)
            there("cat > %s/%s" % (THERE, file), stdin=open(os.path.join(run, file)), check=True)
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
    if "app" in scene:  # the app by itself, here (appsim.cpp)
        open(os.path.join(run, "events.txt"), "w").write(events(open(os.path.join(run, "track.txt")).read()))
        sh("nice", "-n", "15", os.path.join(HERE, scene["app"] + "sim.out"), os.path.join(run, "events.txt"), run, *scene.get("opens", []))
    if not scene.get("film", True):  # (a look round: the run is kept, no film is made of it)
        return True
    words = [sys.executable, os.path.join(HERE, "film.py"), run, os.path.join(out, name)]
    if wand.begins is not None:
        words += ["--from", "%.3f" % wand.begins]
    for key in ("to", "still", "gif-width"):  # (still: seconds into the FILM)
        if key in scene:
            words += ["--" + key, str(scene[key] + (wand.begins or 0) if key == "still" else scene[key])]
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


def sand_look(w):
    w.to(67, 60).hold(0.4).stroke([(30, 40), (60, 40), (100, 44)], 40).hold(1.5).away(0.3)


# Sand's icons, as its picture has them: the things down the left edge (x 5) from sand at 19, eleven apart (water 31,
# oil 42, lava 53, acid 63, gunpowder 74, gas 85, fire 97, ice 107, plant 118, wood 129, rock 140, glass 151); the
# machines down the right (x 129); the bar along the top (y 7): the brushes 21, 36, 51, a source 66, speed 81, more 96,
# shake 111, the bin 126.
def sand_way(w):
    w.to(72, 72).hold(1.5)  # (it pours a little sand by itself as it starts)
    w.tap(5, 129, 0.25).stroke([(34, 106), (70, 106), (104, 102)], 55)  # wood: a shelf
    w.tap(5, 19, 0.25)  # sand, poured on it from above
    w.to(58, 44, HOVER * 0.6).to(58, 44, PRESS, 0.2).hold(1.6).to(86, 46, PRESS, 0.7).hold(0.9).to(86, 46, HOVER * 0.6, 0.2)
    w.tap(5, 97, 0.25).tap(37, 105, 0.2).to(70, 70).hold(2.6)  # fire, set to the shelf's end: the shelf burns and the sand comes down
    w.tap(5, 31, 0.25).stroke([(40, 62), (96, 62)], 26)  # water over what is left
    w.to(78, 50).hold(2.4).away(0.4)


def circuit_way(w):  # the example "LRC ringing": a coil and a capacitor, and a switch that says "touch the switch"
    w.to(72, 104).hold(0.5).to(104, 62, None, 0.7).hold(0.7).to(84, 80, None, 0.5).hold(0.7)  # over the parts: the bottom line names each
    w.tap(88, 45, 2.4).to(62, 142, None, 0.6).hold(0.9)  # the switch thrown: the loop rings, on the scope below
    w.tap(88, 45, 1.2).tap(88, 45, 2.6).away(0.4)


def semi_way(w):  # the example "electric dipole": two charges and the field between them; a bar of each more is drawn in
    w.to(66, 104).hold(0.6).to(44, 80, None, 0.6).to(92, 80, None, 1.1).hold(0.4)
    w.tap(129, 52, 0.3).stroke([(19, 50), (19, 112)], 45).hold(1.4)  # Q+, and a bar of it drawn down the left
    w.tap(129, 63, 0.3).stroke([(115, 112), (115, 50)], 45).hold(1.8)  # Q-, and a bar up the right
    w.to(70, 82).hold(1.2).away(0.4)


# The folders' rows, as rows_of() in desk/deskd.py places them (a folder of up to seven words: 19 apart from 27; Games,
# the games alone since 2026-12-28, has eight: 18 apart from 24; Apps has nine: 16 apart from 23). NEVER a tap on Apps'
# Hubba or Testolomew, nor on System's Terminal.
GAMES = dict(back=24, sand=42, bricks=60, swarm=78, crawl=96, fence=114, wrangle=132, duel=150)
APPS = dict(back=23, paint=39, body3=55, glow=71, motion=87, circuit=135, semi=151)
SYSTEM = dict(back=27, diagnostics=65, buttons=84, files=103)


def into(w, folder, row, wait=1.8):
    """From the first list into an app: its folder's word, then its own (folder None: it stands on the first list)."""
    w.to(70, 96).hold(0.3)
    if folder:
        w.tap(30, ROWS[folder], 0.7)
    return w.tap(30, row, wait)


def home_way(w):
    w.to(40, 22, 26, 0.9)
    for name in ("games", "apps", "system", "tools", "settings", "help"):  # down the list: the word under the wand is lettered in the rainbow
        w.to(34, ROWS[name], 24, 0.32).hold(0.22)
    w.to(34, ROWS["games"], 24, 0.7).tap(30, ROWS["games"], 0.6)  # Games: its folder
    for y in (GAMES["sand"], GAMES["swarm"], GAMES["fence"], GAMES["duel"]):
        w.to(36, y, 24, 0.35).hold(0.25)
    w.tap(30, GAMES["back"], 0.7).to(70, 70).hold(0.5).away(0.4)


def body3_way(w):  # 3 Body: the wand is one more body, heavier the nearer the glass (and never touching: a touch in a corner is its settings)
    into(w, "apps", APPS["body3"], 2.0).cut()
    w.to(67, 80, 40, 0.8).hold(1.2)
    for i in range(1, 61):  # round the middle, coming down, then out and round the other way
        a = i / 60 * 2 * math.pi * 1.5
        w.to(67 + (30 + 10 * math.sin(a / 3)) * math.cos(a), 84 + 40 * math.sin(a), 30 - 14 * i / 60, 0.1)
    w.to(30, 40, 15, 0.8).hold(1.0).to(100, 120, 15, 1.4).hold(1.2).to(67, 80, 45, 1.0).hold(1.5).away(0.4)


def sweep(folder, row, seconds=9.0, y=140, begin=True, low=20):
    """A game played by hovering: into it, a touch to begin, then the wand to and fro over its bottom rows."""
    def way(w):
        into(w, folder, row, 2.0).cut()
        w.to(67, y, low, 0.6).hold(0.4)
        if begin:
            w.to(67, y, PRESS, 0.2).hold(0.12).to(67, y, low, 0.2)
        n = int(seconds / 0.05)
        for i in range(1, n + 1):  # not a plain swing: two rates laid on one another, as a hand hunting for something
            t = i * 0.05
            w.to(67 + 44 * math.sin(1.9 * t) * math.cos(0.43 * t + 0.6), y + 5 * math.sin(1.1 * t), low, 0.05)
        w.away(0.4)
    return way


def wrangle_way(w):  # Wrangle: the bodies are to be kept on the screen by the wand's pull alone
    into(w, "games", GAMES["wrangle"], 2.0).cut()
    w.to(67, 80, 22, 0.6).hold(0.5)
    for i in range(1, 181):
        t = i * 0.05
        w.to(67 + 40 * math.sin(1.3 * t + 1), 80 + 50 * math.sin(0.9 * t), 16 + 5 * math.sin(0.7 * t), 0.05)
    w.away(0.4)


def fence_way(w):  # Fence: a touch starts a fence at the mark; ground with no ball in it is taken
    into(w, "games", GAMES["fence"], 2.0).cut()
    w.to(67, 80, 22, 0.6).hold(0.8)
    for x, y in ((30, 60), (104, 110), (60, 130), (96, 44), (40, 100)):
        w.tap(x, y, 1.5)
    w.away(0.4)


def duel_way(w):  # Duel against the shooter that plays by itself (the drum, before the first shot, says "CPU"): to and fro along the bottom, a touch a shot
    into(w, "games", GAMES["duel"], 2.0).cut()
    w.to(67, 142, 20, 0.5).hold(0.4).drum(1).hold(0.8)
    for x in (40, 92, 58, 104, 30, 76, 48, 96, 66, 36, 88, 60):
        w.to(x, 142, 18, 0.45).to(x, 142, PRESS, 0.12).hold(0.06).to(x, 142, 18, 0.12).hold(0.25)
    w.away(0.4)


def dream_way(w):  # nobody at it: the dream comes by itself (three seconds here; five minutes as it is set), and goes at the first move
    w.to(70, 70).hold(0.8).away(11.0).to(70, 90, 30).hold(1.2).away(0.4)


def help_way(w):  # Help: the list of pages, one opened and read down
    into(w, None, ROWS["help"], 1.2).cut()
    for y in (33, 46, 59, 72):
        w.to(40, y, 24, 0.3).hold(0.2)
    w.tap(40, 46, 1.6).tap(40, 151, 1.4).tap(40, 151, 1.4).tap(30, 20, 1.0).away(0.4)  # the second page of the list; "more" at the foot of the screen, twice; back


def diagnostics_way(w):  # Diagnostics, its Magnets page: the sixteen sensors behind the glass as the wand goes over them
    into(w, "system", SYSTEM["diagnostics"], 1.6)
    w.tap(63, 19, 1.0).cut()  # the tab "Magnets"
    w.to(100, 130, 34, 0.8)
    for x, y, z in ((30, 130, 30), (30, 40, 26), (104, 40, 22), (104, 120, 18), (67, 80, 14), (67, 80, 30), (20, 80, 20), (114, 80, 20)):
        w.to(x, y, z, 1.0).hold(0.25)
    w.tap(67, 100, 0.6).away(0.8)


def settings_way(w):  # Settings: its first page, Panel, a number's editor slid along, back, and the Clicks page
    into(w, None, ROWS["settings"], 1.3).cut()
    w.to(40, 33, 24, 0.5).hold(0.4).tap(40, 33, 1.0)  # Panel
    w.tap(40, 46, 1.0)  # Contrast: its editor, the value large
    w.stroke([(74, 73), (40, 73), (58, 73)], 30).hold(0.6)  # the slider (its track is at 73 down the picture: 84 was the gap over "-" and "+", and nothing slid), slid down and back a little
    w.tap(30, 20, 0.7).tap(30, 20, 0.8).tap(40, 85, 1.6).tap(30, 20, 0.8).away(0.4)  # back, back, Clicks, back


def paint_way(w):  # Paint's soft brush: it draws before the wand touches, more colour the nearer the glass
    into(w, "apps", APPS["paint"], 2.2).cut()
    w.to(30, 120, 20, 0.7)
    for i in range(1, 91):  # a long wave across, coming down to the glass in its middle and lifting off again
        k = i / 90
        w.to(30 + 80 * k, 110 - 34 * math.sin(k * 2 * math.pi * 1.5), 17 - 8 * math.sin(k * math.pi), 0.035)
    w.to(110, 60, 24, 0.4)
    for i in range(1, 73):  # a loop, on the glass
        a = i / 72 * 2 * math.pi
        w.to(72 + 30 * math.cos(a), 62 + 26 * math.sin(a), 9.6 if 6 < i < 66 else 13, 0.035)
    w.to(72, 62, 26, 0.4).hold(1.0).away(0.4)


def still(folder, row, wait=2.2):  # an app opened and looked at: for its still
    def way(w):
        into(w, folder, row, wait).cut()
        w.to(84, 96, 30, 0.5).hold(1.0).away(0.3)
    return way


EXAMPLES = os.path.join(HERE, "..", "%s", "examples", "%s")
SCENES = {
    "light": dict(way=light_alone, desktop=False, still=2.6),
    "sand": dict(way=sand_way, app="sand", levers=["glow bright=0.15"], still=13.0),  # (the light dim, as the desktop has it while Sand shows on the one device: its "In apps")
    "circuit": dict(way=circuit_way, app="circuit", opens=[EXAMPLES % ("circuit", "01 Basics/06 LRC ringing.txt")], still=5.0),
    "semi": dict(way=semi_way, app="semi", opens=[EXAMPLES % ("semi", "electric-dipole.semisim")], still=9.0),
    "x-sand": dict(way=sand_look, app="sand", film=False),
    "x-circuit": dict(way=lambda w: w.to(67, 80).hold(2.5).to(100, 6).hold(1.0).away(0.3), app="circuit", film=False),
    **{"x-c%d" % n: dict(way=lambda w: w.to(67, 80).hold(4).away(0.3), app="circuit", film=False, opens=[os.path.join(HERE, "..", "circuit", "examples", f)])
       for n, f in enumerate(["04 Transistors/01 Switch.txt", "01 Basics/06 LRC ringing.txt", "08 555 timer/01 Square wave.txt"])},
    **{"x-s%d" % n: dict(way=lambda w: w.to(67, 80).hold(5).away(0.3), app="semi", film=False, opens=[os.path.join(HERE, "..", "semi", "examples", f + ".semisim")])
       for n, f in enumerate(["pn-junction-diode", "n-mosfet-enh", "light-emitting-diode", "lc-circuit", "electric-dipole"])},
    "x-semi": dict(way=lambda w: w.to(67, 80).hold(2.5).to(100, 6).hold(1.0).away(0.3), app="semi", film=False),
    "home": dict(way=home_way, still=3.0),
    "paint": dict(way=paint_way, still=7.0),
    "3body": dict(way=body3_way, still=6.0),
    "settings": dict(way=settings_way, still=5.0),
    "bricks": dict(way=sweep("games", GAMES["bricks"], 10.0, 148), still=6.0),
    "swarm": dict(way=sweep("games", GAMES["swarm"], 10.0, 146), still=6.0),
    "crawl": dict(way=sweep("games", GAMES["crawl"], 10.0, 144), still=6.0),
    "fence": dict(way=fence_way, still=6.0),
    "wrangle": dict(way=wrangle_way, still=5.0),
    "duel": dict(way=duel_way, still=6.0),
    "help": dict(way=help_way, still=4.0),
    "diagnostics": dict(way=diagnostics_way, still=5.0),
    "dream": dict(way=dream_way, settings=["dream_after=3"], still=8.0),
    "files": dict(way=still("system", SYSTEM["files"]), still=1.0),
    "tools": dict(way=still(None, ROWS["tools"]), still=1.0),
    "buttons": dict(way=still("system", SYSTEM["buttons"]), still=1.0),
    "motion": dict(way=still("apps", APPS["motion"]), still=1.0),
    **{"x-" + name: look((30, y)) for name, y in ROWS.items()},
    # a button held (probe.py: zero_hold): B down 1.7 s with the wand over the glass (refused: two short clicks), then with the wand away on the first list and in Files (a zero each: "fit zero" in the hidden desktop's `say` file, and Files still there: no cancel came of it), then a short B (Files' way back)
    "x-hold": dict(way=lambda w: (w.to(100, 140).hold(0.5), w.other.extend([(w.t, "k F2 1"), (w.t + 1.7, "k F2 0")]), w.hold(2.4), w.away(1.6), w.other.extend([(w.t, "k F2 1"), (w.t + 1.7, "k F2 0")]), w.away(2.4),
                               into(w, "system", SYSTEM["files"], 1.2), w.away(1.6), w.other.extend([(w.t, "k F2 1"), (w.t + 1.7, "k F2 0")]), w.away(2.6), w.other.extend([(w.t, "k F2 1"), (w.t + 0.2, "k F2 0")]), w.away(1.5))[-1], film=False),
    # the ball in Bricks: no arrow over the game (2026-12-28). The wand away, the ball rolled right on the first list (the arrow shows there), then Bricks, the wand away, the ball rolled right again
    "x-ball": dict(way=lambda w: (w.to(100, 140).hold(0.4), w.away(1.2), w.other.extend([(w.t + 0.05 * n, "roll 0 0 0 2") for n in range(12)]), w.away(1.5), into(w, "games", GAMES["bricks"], 2.2), w.away(1.2),
                               w.other.extend([(w.t + 0.05 * n, "roll 0 0 0 2") for n in range(12)]), w.away(1.6))[-1], film=False),
    "x-paint": dict(way=lambda w: into(w, "apps", APPS["paint"], 2.5).to(6, 40, 20, 0.6).hold(1.5).away(0.3), film=False),
    "x-contrast": dict(way=lambda w: into(w, None, ROWS["settings"], 1.3).tap(40, 33, 1.0).tap(40, 46, 1.5).away(0.3), film=False),
}


def check():
    w = Wand().to(67, 80).tap(20, 30).stroke([(10, 10), (40, 10)]).away()
    rows = [[float(v) for v in row.split()] for row in w.rows]
    times = [r[0] for r in rows]
    assert times == sorted(times) and abs(rows[0][3] - 70) < 1 and rows[-1][3] == -1 and min(r[3] for r in rows if r[3] >= 0) < GLASS  # it comes in high, touches the glass, and is gone at the end
    on = [r for r in rows if 0 <= r[3] < GLASS]
    assert any(abs(r[1] - 20) < 1 and abs(r[2] - 30) < 1 for r in on) and any(abs(r[1] - 40) < 1 and abs(r[2] - 10) < 1 for r in on)
    assert "say 1.5000 glow bright=0.1" in w.text([(1.5, "glow bright=0.1")])
    two = Wand().to(60, 60).drum(1, 2).push()
    assert [line for _, line in two.other] == ["b 5 1", "b 5 0", "b 5 1", "b 5 0", "k KP_Enter 1", "k KP_Enter 0"] and two.other[2][0] > two.other[0][0] and two.t > two.other[-1][0]
    for name, scene in SCENES.items():  # every scene's way can be written, ends with the wand gone, and is no hour long
        one = Wand()
        scene["way"](one)
        assert one.rows[-1].split()[3] == "-1.00" and 2 < one.t < 60 and (one.begins is None or 0 < one.begins < one.t), name
    first = ["present=0.03", "glow bright=1", "glow on=on"]
    assert changes("0.0000 glow bright=1\n0.0000 map=1 2 3\n3.2000 glow bright=0.15\n3.3 plane=9 0 0\n8.1 glow bright=1\n", first) == [(3.2, "glow bright=0.15"), (8.1, "glow bright=1")]
    made = events("0.0 0 0 40 1 0.1 20.2 30.1 25\n0.1 0 0 12 1 0.1 20.2 30.1 1.0\n0.2 0 0 30 1 0.1 50 60 20\n0.3 0 0 30 0 9 0 0 0\n").splitlines()
    assert made == ["0.0000 m 20 30", "0.1000 b 1", "0.2000 m 50 60", "0.2000 b 0", "0.3000 m 50 60"], made  # a move, the touch by its height, away again; the end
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
