#!/usr/bin/env python3
"""Tools: programs from elsewhere on the panel, declared the way a Light Phone tool is (../TOOLS.md).

A TOOL is a folder in ~/tools (LIGHT_TOOLS names another) with a lighttool.toml in it, the
Light SDK's one file of a tool's facts (github.com/lightphone/light-sdk: tool/lighttool.toml),
with one line more for this panel: what to run.

    [tool]
    id = "com.example.clock"          # dotted, lower case, two parts or more: the tool's name for good
    label = "Clock"                   # what the list calls it: 1 to 50 letters
    versionCode = 1                   # a whole number that only ever goes up
    versionName = "1.0.0"             # major.minor.patch
    exec = "python3 clock.py"         # THIS PANEL'S: the command, run by sh in the tool's folder.
                                      # Left out, it is "python3 tool.py" if there is a tool.py
    # permissions, capabilities, serverPackage: read, shown by `tools.py list -v`, and not
    # enforced: the board is its owner's, and a tool is a program like any other on it

Drop such a folder in ~/tools and it is in the list: nothing else is told. So a program that
exists already is a tool with five lines (exec = "htop" in a terminal: exec = "xterm -e htop").
What a tool is given when it is started (its environment):
    LIGHT_TOOL_ID, LIGHT_TOOL_LABEL, LIGHT_TOOL_DIR      its id, label and folder
    LIGHT_FILES_DIR                                      a folder of its own for what it keeps (~/.local/share/light-tools/ID), made
    DISPLAY, DESK_SKIN, HUBBA_RUN, DESK                  the X screen (135 x 160), the skin, Hubba's files, this folder
    PYTHONPATH                                           with this folder first: `import lightsdk` and `import listapp` work
A window of the screen's size or more has the whole screen (the desktop puts its back arrow
in the top left corner); a smaller one is placed as the desktop's own apps are.

ON THE PANEL (the Tools app: this program with no words after it) the tools are a list; a tap
starts one. "Manage" lists them with their versions; a tap there asks, and removes the tool's
folder (what it kept in its files folder stays).

FROM A SHELL (ssh to the board, or the Terminal):
    tools.py list [-v]                 the tools, one a line (-v: every fact of each)
    tools.py new ID "LABEL"            a new tool in ~/tools/ID from the template: two screens on lightsdk, ready to change
    tools.py install FOLDER | GIT-URL  a copy of the folder, or a clone of the repository (its lighttool.toml at the top, or in tool/),
                                       as ~/tools/ID. One that is there is replaced if the new versionCode is higher (--force: whatever it is)
    tools.py remove ID                 its folder gone
    tools.py run ID                    started from here, as the list starts it
    tools.py check FOLDER              is its lighttool.toml right? Says what is not
    tools.py --check                   this program's own check, without an X server
"""
import os, re, shutil, signal, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.environ.get("LIGHT_TOOLS") or os.path.expanduser("~/tools")
KEPT = os.path.expanduser("~/.local/share/light-tools")
ID = re.compile(r"[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)+")
VERSION = re.compile(r"\d+\.\d+\.\d+")


def read(folder):
    """A tool's folder -> (its facts {id, label, versionCode, versionName, exec, dir, ...}, []), or (None, what is wrong, a line each)."""
    import tomllib
    try:
        with open(os.path.join(folder, "lighttool.toml"), "rb") as f:
            t = tomllib.load(f).get("tool")
    except OSError:
        return None, ["no lighttool.toml in " + folder]
    except tomllib.TOMLDecodeError as e:
        return None, ["lighttool.toml is not TOML: %s" % e]
    if not isinstance(t, dict):
        return None, ["lighttool.toml has no [tool] table"]
    wrong = []
    if not (isinstance(t.get("id"), str) and ID.fullmatch(t["id"])):
        wrong.append('id: dotted and lower case, two parts or more, as "com.example.clock"')
    if not (isinstance(t.get("label"), str) and 1 <= len(t["label"]) <= 50 and t["label"].isprintable() and not set(t["label"]) & set("<>")):
        wrong.append("label: 1 to 50 printable letters, no < or >")
    if not (isinstance(t.get("versionCode"), int) and not isinstance(t.get("versionCode"), bool) and t["versionCode"] >= 1):
        wrong.append("versionCode: a whole number, 1 or more")
    if not (isinstance(t.get("versionName"), str) and VERSION.fullmatch(t["versionName"])):
        wrong.append('versionName: major.minor.patch, as "1.0.0"')
    run = t.get("exec", "python3 tool.py" if os.path.exists(os.path.join(folder, "tool.py")) else None)
    if not (isinstance(run, str) and run.strip()):
        wrong.append('exec: the command to run in the tool\'s folder, as "python3 clock.py" (or a tool.py beside the file)')
    if wrong:
        return None, wrong
    return dict(t, exec=run, dir=os.path.abspath(folder)), []


def found(tools=None):
    """-> the tools there are, by label: every folder of ~/tools whose lighttool.toml is right (one that is not is left out, without a word here: `check` says why)."""
    tools = tools or TOOLS
    out = []
    try:
        names = sorted(os.listdir(tools))
    except OSError:
        return out
    for name in names:
        t, _ = read(os.path.join(tools, name))
        if t and all(t["id"] != other["id"] for other in out):
            out.append(t)
    return sorted(out, key=lambda t: t["label"].casefold())


def environment(t):
    kept = os.path.join(KEPT, t["id"])
    os.makedirs(kept, exist_ok=True)
    return dict(os.environ, LIGHT_TOOL_ID=t["id"], LIGHT_TOOL_LABEL=t["label"], LIGHT_TOOL_DIR=t["dir"], LIGHT_FILES_DIR=kept, DESK=HERE,
                PYTHONPATH=HERE + (":" + os.environ["PYTHONPATH"] if os.environ.get("PYTHONPATH") else ""))


def start(t):
    """The tool begun, as a program of its own (not waited for) -> it, or None if it could not be."""
    try:
        return subprocess.Popen(["sh", "-c", t["exec"]], cwd=t["dir"], env=environment(t), start_new_session=True, stdin=subprocess.DEVNULL,
                                preexec_fn=lambda: signal.signal(signal.SIGCHLD, signal.SIG_DFL))
    except OSError:
        return None


TEMPLATE_TOML = '''# A tool for the panel, declared as a Light Phone tool is (Beagle/TOOLS.md).
[tool]
id = "%s"
label = "%s"
versionCode = 1
versionName = "1.0.0"
exec = "python3 tool.py"
permissions = []
capabilities = []
'''
TEMPLATE_PY = '''#!/usr/bin/env python3
"""%s: a tool for the panel. Change it, and it is changed: the list starts this file as it is.
(lightsdk is the Light SDK's shape in Python: `python3 -c "import lightsdk; help(lightsdk)"`, or desk/lightsdk.py's first lines.)"""
from lightsdk import LightScreen, LightViewModel, initial_screen, Text, Button, Choice, light, run


class HomeModel(LightViewModel):
    def __init__(self):
        self.count = light.data_store.get("count", 0)  # kept from the last time

    def bump(self):
        self.count += 1
        light.data_store["count"] = self.count


@initial_screen
class HomeScreen(LightScreen):
    view_model_class = HomeModel

    def content(self):
        wand = light.probe()  # the magnet wand, if it is near (asked again every second, and after every tap)
        return [Text("Hello from %s"),
                Button("Count", self.view_model.bump, value=str(self.view_model.count)),
                Text("Wand", ) if wand is None else Button("Wand", lambda: None, value="%%.0f mm up" %% wand["height"]),
                Button("More", lambda: self.navigate_to(MoreScreen, self.chose))]

    def chose(self, colour):  # what MoreScreen went back with (None: only "< Back")
        if colour:
            light.data_store["colour"] = colour


class MoreScreen(LightScreen):
    def content(self):
        names = ["red", "green", "blue"]
        now = light.data_store.get("colour", "red")
        return [Text("A second screen."),
                Choice("Colour", names, names.index(now) if now in names else 0, lambda at: self.go_back(names[at]))]


if __name__ == "__main__":
    run()
'''


def new(tool_id, label, tools=None):
    tools = tools or TOOLS
    folder = os.path.join(tools, tool_id)
    if not ID.fullmatch(tool_id):
        return 'the id is dotted and lower case, two parts or more, as "com.example.clock"'
    if os.path.exists(folder):
        return folder + " is there already"
    os.makedirs(folder)
    with open(os.path.join(folder, "lighttool.toml"), "w") as f:
        f.write(TEMPLATE_TOML % (tool_id, label.replace('"', "'")))
    with open(os.path.join(folder, "tool.py"), "w") as f:
        f.write(TEMPLATE_PY % (label, label.replace('"', "'")))
    t, wrong = read(folder)
    return None if t else "; ".join(wrong)


def install(source, force=False, tools=None):
    """A folder copied, or a git repository cloned, into ~/tools/ID -> (the tool's facts, None) or (None, why not)."""
    tools = tools or TOOLS
    os.makedirs(tools, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=tools, prefix=".coming-") as coming:  # (beside where it goes: the move at the end is then a rename)
        got = os.path.join(coming, "tool")
        if os.path.isdir(source):
            shutil.copytree(source, got, symlinks=True, ignore=shutil.ignore_patterns(".git", "__pycache__"))
        else:
            done = subprocess.run(["git", "clone", "--depth", "1", "--quiet", source, got], capture_output=True, text=True)
            if done.returncode:
                return None, "git could not clone it: " + (done.stderr.strip().splitlines() or ["?"])[-1]
            shutil.rmtree(os.path.join(got, ".git"), ignore_errors=True)
        if not os.path.exists(os.path.join(got, "lighttool.toml")) and os.path.exists(os.path.join(got, "tool", "lighttool.toml")):
            got = os.path.join(got, "tool")  # (the Light SDK's own layout: the tool in tool/)
        t, wrong = read(got)
        if not t:
            return None, "; ".join(wrong)
        to = os.path.join(tools, t["id"])
        had, _ = read(to) if os.path.isdir(to) else (None, [])
        if had and not force and t["versionCode"] <= had["versionCode"]:
            return None, "%s is there at versionCode %d, and this is %d: a new one has a higher versionCode (or --force)" % (t["id"], had["versionCode"], t["versionCode"])
        if os.path.isdir(to):
            shutil.rmtree(to)
        os.rename(got, to)
    return read(to)[0], None


def remove(tool_id, tools=None):
    for t in found(tools):
        if t["id"] == tool_id:
            shutil.rmtree(t["dir"])
            return True
    return False


def app():
    import listapp
    page = [None]  # None: the list; "manage"; ("ask", a tool); "how"
    shown = []     # what each row does, as the rows were last made

    def rows():
        tools = found()
        shown.clear()
        if page[0] == "manage":
            out = [("< Back", "")] + [(t["label"], t["versionName"]) for t in tools]
            shown.extend([lambda: page.__setitem__(0, None)] + [lambda t=t: page.__setitem__(0, ("ask", t)) for t in tools])
        elif isinstance(page[0], tuple):
            t = page[0][1]
            out = [("< Back", ""), ("Remove " + t["label"] + "?", ""), ("Yes", ""), ("Cancel", "")]  # (its own way back, to Manage: the one listapp puts over a list that has none leaves the app, and so did B here until 2026-12-28)
            shown.extend([lambda: page.__setitem__(0, "manage"), lambda: None, lambda: (remove(t["id"]), page.__setitem__(0, "manage")), lambda: page.__setitem__(0, "manage")])
        elif page[0] == "how":
            out = [("< Back", ""), ("A tool is a folder", ""), ("in ~/tools with a", ""), ("lighttool.toml.", ""), ("From a shell:", ""), ("tools.py new ID LABEL", ""), ("tools.py install URL", ""), ("More: TOOLS.md", "")]
            shown.extend([lambda: page.__setitem__(0, None)] + [lambda: None] * 7)
        else:  # (the first list: listapp.py puts "< Back" over it, which leaves)
            out = [(t["label"], ">") for t in tools] or [("No tools yet", "")]
            shown.extend([lambda t=t: start(t) for t in tools] or [lambda: None])
            out += [("Manage", ">")] * bool(tools) + [("How to add one", ">")]
            shown.extend([lambda: page.__setitem__(0, "manage")] * bool(tools) + [lambda: page.__setitem__(0, "how")])
        return out

    def tap(row, steps):
        if 0 <= row < len(shown):
            shown[row]()

    signal.signal(signal.SIGCHLD, signal.SIG_IGN)  # (the tools it starts are not waited for: none is left a zombie)
    listapp.run("Tools", rows, tap, every=2.0)


def check():
    with tempfile.TemporaryDirectory() as tools:
        assert found(tools) == [] and new("com.example.clock", "Clock", tools) is None and new("com.example.clock", "Clock", tools).endswith("is there already")
        assert new("Clock", "Clock", tools).startswith("the id is dotted") and new("com.example.b", 'Say "b"', tools) is None
        t = found(tools)
        assert [x["label"] for x in t] == ["Clock", "Say 'b'"] and t[0]["exec"] == "python3 tool.py" and t[0]["versionCode"] == 1 and t[0]["dir"] == os.path.realpath(tools + "/com.example.clock") or t[0]["dir"] == tools + "/com.example.clock"
        compile(open(tools + "/com.example.clock/tool.py").read(), "tool.py", "exec")  # the template is Python
        # what is wrong with a lighttool.toml, said
        bad = tools + "/bad"
        os.makedirs(bad)
        assert read(bad)[1] == ["no lighttool.toml in " + bad]
        open(bad + "/lighttool.toml", "w").write('[tool]\nid = "Clock"\nlabel = ""\nversionCode = "1"\nversionName = "1.0"\n')
        assert read(bad)[0] is None and len(read(bad)[1]) == 5 and [x["id"] for x in found(tools)] == ["com.example.clock", "com.example.b"]  # (the bad one is not in the list)
        open(bad + "/lighttool.toml", "w").write('[tool]\nid = "com.example.old"\nlabel = "Old"\nversionCode = 3\nversionName = "1.2.0"\nexec = "xterm -e htop"\npermissions = ["android.permission.INTERNET"]\n')
        assert read(bad)[0]["exec"] == "xterm -e htop" and read(bad)[0]["permissions"] == ["android.permission.INTERNET"]
        open(bad + "/lighttool.toml", "w").write("not toml [")
        assert read(bad)[1][0].startswith("lighttool.toml is not TOML")
        shutil.rmtree(bad)
        # install: a folder, the SDK's layout (the tool in tool/), a version that is no higher, --force; remove
        with tempfile.TemporaryDirectory() as src:
            os.makedirs(src + "/tool")
            open(src + "/tool/lighttool.toml", "w").write('[tool]\nid = "com.example.clock"\nlabel = "Clock 2"\nversionCode = 1\nversionName = "1.0.1"\nexec = "true"\n')
            open(src + "/tool/data.txt", "w").write("x")
            assert install(src, tools=tools) == (None, "com.example.clock is there at versionCode 1, and this is 1: a new one has a higher versionCode (or --force)")
            got, why = install(src, force=True, tools=tools)
            assert why is None and got["label"] == "Clock 2" and os.path.exists(tools + "/com.example.clock/data.txt") and not os.path.exists(tools + "/com.example.clock/tool.py")
            open(src + "/tool/lighttool.toml", "w").write('[tool]\nid = "com.example.clock"\nlabel = "Clock 3"\nversionCode = 2\nversionName = "1.1.0"\nexec = "true"\n')
            assert install(src, tools=tools)[0]["label"] == "Clock 3" and install(src + "/nothing-here.git", tools=tools)[0] is None
        assert sorted(os.listdir(tools)) == ["com.example.b", "com.example.clock"]  # (nothing left of what was coming)
        env = environment(found(tools)[0])
        assert env["LIGHT_TOOL_ID"] == "com.example.clock" and env["LIGHT_TOOL_LABEL"] == "Clock 3" and env["PYTHONPATH"].split(":")[0] == HERE and env["LIGHT_FILES_DIR"].endswith("/light-tools/com.example.clock")
        # started: the command runs in the tool's folder, with its environment
        open(tools + "/com.example.clock/lighttool.toml", "w").write('[tool]\nid = "com.example.clock"\nlabel = "Clock"\nversionCode = 2\nversionName = "1.1.0"\nexec = "echo $LIGHT_TOOL_ID in $PWD > out.txt"\n')
        p = start(found(tools)[0])
        p.wait()
        said = open(tools + "/com.example.clock/out.txt").read().split()
        assert said[0] == "com.example.clock" and os.path.realpath(said[2]) == os.path.realpath(tools + "/com.example.clock")
        assert remove("com.example.clock", tools) and not remove("com.example.clock", tools) and [x["id"] for x in found(tools)] == ["com.example.b"]
    print("tools.py: all of it passed")


def main(words):
    if not words or words[0].startswith("-g"):  # (as the desktop starts it, with or without a -geometry)
        return app()
    if words[0] == "--check":
        return check()
    if words[0] == "list":
        for t in found():
            print("%-28s %-20s %s (%d)  %s" % (t["id"], t["label"], t["versionName"], t["versionCode"], t["exec"]))
            if "-v" in words:
                print("".join("    %s = %r\n" % (k, v) for k, v in sorted(t.items())), end="")
        try:
            for name in sorted(os.listdir(TOOLS)):
                folder = os.path.join(TOOLS, name)
                if os.path.isdir(folder) and not name.startswith(".") and not read(folder)[0]:
                    print("NOT a tool: %s: %s" % (folder, "; ".join(read(folder)[1])))
        except OSError:
            print("(no folder %s yet: `tools.py new ID LABEL` makes it)" % TOOLS)
    elif words[0] == "new" and len(words) == 3:
        why = new(words[1], words[2])
        print(why or "made %s: change its tool.py, and it is in the Tools list now" % os.path.join(TOOLS, words[1]))
        return 1 if why else 0
    elif words[0] == "install" and len(words) >= 2:
        t, why = install([w for w in words[1:] if w != "--force"][0], "--force" in words)
        print(why or "installed %s %s as %s" % (t["label"], t["versionName"], t["dir"]))
        return 1 if why else 0
    elif words[0] == "remove" and len(words) == 2:
        ok = remove(words[1])
        print("removed" if ok else "no tool of that id (tools.py list)")
        return 0 if ok else 1
    elif words[0] == "run" and len(words) == 2:
        t = next((t for t in found() if t["id"] == words[1]), None)
        if not t:
            print("no tool of that id (tools.py list)")
            return 1
        return subprocess.call(["sh", "-c", t["exec"]], cwd=t["dir"], env=environment(t))
    elif words[0] == "check" and len(words) == 2:
        t, wrong = read(words[1])
        print("\n".join(wrong) if wrong else "right: %s, %s %s, runs: %s" % (t["id"], t["label"], t["versionName"], t["exec"]))
        return 1 if wrong else 0
    else:
        print(__doc__)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
