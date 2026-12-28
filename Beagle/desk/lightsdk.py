#!/usr/bin/env python3
"""lightsdk: a tool for this panel written the way a Light Phone tool is (../TOOLS.md).

The shape is the Light SDK's (github.com/lightphone/light-sdk: its :sdk:client), in Python,
since Python is what this board runs: one screen marked as the first, screens that say what
they show, navigate_to() and go_back() with a result, a view model a screen keeps its state
in, and what the device offers hung on one object, `light`.

    from lightsdk import LightScreen, LightViewModel, initial_screen, Text, Button, light, run

    class Counter(LightViewModel):
        def __init__(self):
            self.count = light.data_store.get("count", 0)
        def bump(self):
            self.count += 1
            light.data_store["count"] = self.count      # kept: it is there at the next start

    @initial_screen
    class HomeScreen(LightScreen):
        view_model_class = Counter
        def content(self):
            return [Text("Hello, panel"),
                    Button("Count", self.view_model.bump, value=str(self.view_model.count)),
                    Button("About", lambda: self.navigate_to(AboutScreen))]

    class AboutScreen(LightScreen):
        def content(self):
            return [Text("A tool of two screens.")]

    if __name__ == "__main__":
        run()

WHAT A SCREEN SHOWS is a list of rows, which is what this panel's own apps are made of
(listapp.py: a word on the left, a value on the right, tapped with a wand that is no better
than a fat finger, paged when they do not fit). content() is asked again after every tap
and every second, so a screen shows its view model as it is; there is nothing to
invalidate.

    Text(text)                               a line of words; a tap is nothing
    Button(label, on_click, value="")        a tap is on_click()
    Choice(label, names, at, on_change)      a named value: a tap opens the names; on_change(place)
    Slider(label, at, count, on_change)      one of `count` values in an order: a tap opens a slider; on_change(place)
    TextField(label, value, on_click)        as the SDK's LightTextField: it shows, and a tap is on_click()
                                             (there is no text entry here yet: the on-screen keyboard types into X programs, not into rows)
  any of them with help="words about it", which its editor shows.

NAVIGATION. self.navigate_to(Screen, on_result=None) puts a screen on top (a class, or
anything that makes one when called); self.go_back(result=None) takes this one off and hands
the result to the on_result the screen under it gave. A screen that is not the first has
"< Back" as its first row (which is go_back() with no result: on_result(None)); the first has one too, listapp.py's own, which
leaves the tool as closing its window does (no hook is called: 2026-12-28). The SDK's hooks, by their Python names: will_show(),
will_hide(), on_back_pressed() -> True to keep the screen, and on a view model
on_screen_show(screen), on_cleared().

WHAT THE DEVICE OFFERS, on `light`:
    light.tool_id, light.label     from the tool's lighttool.toml (tools.py hands them over)
    light.data_store               a dict that is kept (the SDK's dataStore): JSON in files_dir, written whole at every change
    light.files_dir                this tool's own folder for what it keeps (the SDK's filesDir)
    light.screen                   (135, 160): the panel, in pixels
    light.probe()                  the magnet wand now: {"x", "y" (pixels of the picture), "height" (mm over the glass),
                                   "touching", "mm": (x, y, z)}, or None with no wand near
    light.tilt()                   the tilt sensor now: {"down": (x, y, z) in g, "shakes": n}, or None with none wired
    light.motion()                 all the motion sensor says now, what the chip has of it: {"down": (x, y, z) g,
                                   "spin": (x, y, z) degrees a second, "field": (x, y, z) microtesla, "beyond": the
                                   compass is past its range, "warm": degrees C, "shakes": n, "chip": its name}; None
                                   with none wired. The picture's axes: x to its right, y down it, z out towards you
                                   (motion.py is the app made of it, and has the compass's and the level's sums)
    light.click(kind="tap")        the clicker, felt in the case (as the SDK's vibrator is): "tap", "press", "step",
                                   "ab" (two) or "ask" (three), or a pattern of your own in milliseconds in and out,
                                   "15 40 15" (../click.h)
There are no permissions to ask for: the board is its owner's. A tool that wants the whole
screen, its own drawing, or another language is any X program (135 x 160, see ../TOOLS.md):
this library is for the tools that are lists.

    python3 lightsdk.py --check     the screens' stack, the rows, the store, without an X server
"""
import json, os, sys, time

RUN = os.environ.get("HUBBA_RUN", "/run/hubba")


class Row:
    def __init__(self, label, value="", on_click=None, editor=None, on_change=None, help=None):
        self.label, self.value, self.on_click, self.editor, self.on_change, self.help = label, value, on_click, editor, on_change, help

    def shown(self):  # as listapp takes a row
        return (self.label, self.value) + ((self.editor,) if self.editor or self.help else ()) + ((self.help,) if self.help else ())


def Text(text, help=None):
    return Row(text, help=help)


def Button(label, on_click, value="", help=None):
    return Row(label, value, on_click=on_click, help=help)


def TextField(label, value="", on_click=None, placeholder="", help=None):
    return Row(label, value or placeholder, on_click=on_click, help=help)


def Choice(label, names, at, on_change, help=None):
    names = [str(n) for n in names]
    return Row(label, names[at] if 0 <= at < len(names) else "", editor=(at, names), on_change=on_change, help=help)


def Slider(label, at, count, on_change, value=None, help=None):
    return Row(label, str(at) if value is None else value, editor=(at, count), on_change=on_change, help=help)


class Store(dict):
    """A dict that is kept: read from its file when made, written whole (beside, onto the card, renamed over: the
    plug is this panel's off switch) at every change. Values are what JSON holds."""

    def __init__(self, path):
        self.path = path
        try:
            super().__init__(json.load(open(path)))
        except (OSError, ValueError):
            super().__init__()

    def keep(self):
        os.makedirs(os.path.dirname(self.path), exist_ok=True)
        with open(self.path + ".new", "w") as f:
            json.dump(self, f)
            f.flush()
            os.fsync(f.fileno())
        os.replace(self.path + ".new", self.path)

    def __setitem__(self, key, value):
        if self.get(key, self) != value:
            super().__setitem__(key, value)
            self.keep()

    def __delitem__(self, key):
        super().__delitem__(key)
        self.keep()

    def update(self, *a, **k):
        super().update(*a, **k)
        self.keep()

    def pop(self, *a):
        out = super().pop(*a)
        self.keep()
        return out

    def clear(self):
        super().clear()
        self.keep()


class Light:
    """What the device offers a tool (the SDK's lightContext)."""
    screen = (135, 160)

    def __init__(self):
        self.tool_id = os.environ.get("LIGHT_TOOL_ID", "local.tool")
        self.label = os.environ.get("LIGHT_TOOL_LABEL", "Tool")
        self._store = None

    @property
    def files_dir(self):
        path = os.environ.get("LIGHT_FILES_DIR") or os.path.expanduser("~/.local/share/light-tools/" + self.tool_id)
        os.makedirs(path, exist_ok=True)
        return path

    @property
    def data_store(self):
        if self._store is None:
            self._store = Store(os.path.join(self.files_dir, "datastore.json"))
        return self._store

    @staticmethod
    def _fresh(name, stale=0.5):  # a file of Hubba's as words, None if it is not being written
        try:
            if time.time() - os.stat(RUN + "/" + name).st_mtime > stale:
                return None
            return open(RUN + "/" + name).read().split()
        except OSError:
            return None

    def probe(self):
        w = self._fresh("magnet", 0.3)
        try:
            if not w or w[3] != "1":
                return None
            return {"x": float(w[5]), "y": float(w[6]), "height": float(w[7]), "touching": float(w[7]) < 2, "mm": (float(w[0]), float(w[1]), float(w[2]))}
        except (ValueError, IndexError):
            return None

    def tilt(self):
        w = self._fresh("tilt")
        try:
            return {"down": (float(w[0]), float(w[1]), float(w[2])), "shakes": int(w[3])} if w else None
        except (ValueError, IndexError):
            return None

    def motion(self):
        try:
            if time.time() - os.stat(RUN + "/motion").st_mtime > 0.5:
                return None
            from motion import read_motion  # (the app's own reader of the file: one place knows its lines)
            return read_motion(open(RUN + "/motion").read()) or None
        except OSError:
            return None

    @staticmethod
    def click(kind="tap"):
        try:
            with open(RUN + "/say", "a") as f:  # (added to the file, as deskd.py's own clicks are: a line waiting there is not lost)
                f.write("click " + " ".join(str(kind).split()) + "\n")
        except OSError:
            pass


light = Light()


class LightViewModel:
    """A screen's state, apart from what it shows (the SDK's LightViewModel)."""

    def on_screen_show(self, screen):
        pass

    def on_cleared(self):
        pass


class LightScreen:
    """A screen (the SDK's LightScreen): content() says what it shows. view_model_class, if it has one, is made
    with the screen and is self.view_model."""
    view_model_class = None
    title = None  # (the window's name while this screen is the first; the tool's label if None)

    def __init__(self, app):
        self.app = app
        self.view_model = self.create_view_model()

    def create_view_model(self):
        return self.view_model_class() if self.view_model_class else None

    def content(self):
        return []

    def navigate_to(self, screen, on_result=None):
        self.app.push(screen, on_result)

    def go_back(self, result=None):
        self.app.pop(result)

    def will_show(self):
        pass

    def will_hide(self):
        pass

    def on_back_pressed(self):  # True: the press is this screen's, and it stays
        return False


_first = []


def initial_screen(cls):
    """Marks the screen a tool begins with (the SDK's @InitialScreen): exactly one."""
    _first.append(cls)
    return cls


class App:
    """The screens, one on another, as rows for listapp: rows() and tap() are what listapp.run takes."""

    def __init__(self, first):
        self.stack, self.shown, self.over = [], [], False  # [(screen, on_result)]; the rows as last shown (a tap is one of those); the last screen has gone
        self.push(first, None)

    def top(self):
        return self.stack[-1][0]

    def push(self, make, on_result):
        if self.stack:
            self.top().will_hide()
        screen = make(self)
        self.stack.append((screen, on_result))
        self._show(screen)

    def _show(self, screen):
        screen.will_show()
        if screen.view_model:
            screen.view_model.on_screen_show(screen)

    def pop(self, result=None):
        screen, on_result = self.stack.pop()
        screen.will_hide()
        if screen.view_model:
            screen.view_model.on_cleared()
        if not self.stack:
            self.over = True
            return
        self._show(self.top())
        if on_result:
            on_result(result)

    def rows(self):
        self.shown = ([Row("< Back", on_click=self.back)] if len(self.stack) > 1 else []) + list(self.top().content())
        return [r.shown() for r in self.shown]

    def back(self):
        if not self.top().on_back_pressed():
            self.pop()

    def tap(self, row, steps):
        if not 0 <= row < len(self.shown):
            return
        r = self.shown[row]
        if r.editor and r.on_change:
            at, of = r.editor
            count = len(of) if isinstance(of, (list, tuple)) else of
            r.on_change(min(max(at + steps, 0), max(count - 1, 0)))
        elif r.on_click:
            r.on_click()
        if self.over:
            sys.exit(0)


def run(first=None):
    """The tool, until its window is closed or its first screen goes back."""
    if first is None:
        if len(_first) != 1:
            sys.exit("lightsdk: a tool has exactly one @initial_screen (this one has %d)" % len(_first))
        first = _first[0]
    import listapp
    app = App(first)
    listapp.run(app.top().title or light.label, app.rows, app.tap)


def check():
    import tempfile
    with tempfile.TemporaryDirectory() as folder:
        os.environ["LIGHT_FILES_DIR"], os.environ["LIGHT_TOOL_ID"] = folder, "com.example.check"
        me = Light()
        me.data_store["count"] = 2
        me.data_store.update(name="x")
        assert json.load(open(folder + "/datastore.json")) == {"count": 2, "name": "x"} and os.listdir(folder) == ["datastore.json"]
        assert Light().data_store == {"count": 2, "name": "x"} and me.tool_id == "com.example.check" and me.screen == (135, 160)
        del me.data_store["name"]
        assert Light().data_store == {"count": 2}
    seen = []

    class Model(LightViewModel):
        def __init__(self):
            self.n = 0

        def on_screen_show(self, screen):
            seen.append("model sees " + type(screen).__name__)

        def on_cleared(self):
            seen.append("model cleared")

    class Second(LightScreen):
        def content(self):
            return [Text("second"), Button("Done", lambda: self.go_back("the result"))]

        def will_show(self):
            seen.append("second shows")

        def will_hide(self):
            seen.append("second hides")

    class Home(LightScreen):
        view_model_class = Model

        def content(self):
            vm = self.view_model
            return [Text("hello", help="words"), Button("Count", lambda: setattr(vm, "n", vm.n + 1), value=str(vm.n)),
                    Button("Next", lambda: self.navigate_to(Second, lambda r: seen.append(r))),
                    Choice("Colour", ["red", "green"], 0, lambda at: seen.append("colour %d" % at)), Slider("Level", 3, 10, lambda at: seen.append("level %d" % at))]

    app = App(Home)
    assert app.rows() == [("hello", "", None, "words"), ("Count", "0"), ("Next", ""), ("Colour", "red", (0, ["red", "green"])), ("Level", "3", (3, 10))]
    app.tap(1, 1), app.tap(0, 1), app.tap(99, 1)  # a button; words, and a row that is not there: nothing
    assert app.rows()[1] == ("Count", "1")
    app.tap(3, 1), app.tap(3, 5), app.tap(4, -9)  # the chooser a place on, and held at its ends; the slider back to its first
    assert seen == ["model sees Home", "colour 1", "colour 1", "level 0"], seen
    app.tap(2, 1)
    assert app.rows() == [("< Back", ""), ("second", ""), ("Done", "")] and seen[-1] == "second shows"
    app.tap(2, 1)  # Done: back, with its result
    assert seen[-3:] == ["second hides", "model sees Home", "the result"] and len(app.stack) == 1 and app.rows()[0][0] == "hello"
    app.tap(2, 1), app.rows(), app.tap(0, 1)  # there again, and "< Back": the result is None
    assert len(app.stack) == 1 and seen[-2:] == ["model sees Home", None]
    app.pop()  # the first screen gone: the tool is over
    assert app.over and seen[-1] == "model cleared"
    assert Row("a", "b").shown() == ("a", "b") and TextField("Name", "", placeholder="none").shown() == ("Name", "none")
    assert light.probe() is None or "height" in light.probe()
    print("lightsdk.py: all of it passed")


if __name__ == "__main__":
    check() if "--check" in sys.argv else sys.exit("lightsdk is a library: see its first lines, and ../TOOLS.md")
