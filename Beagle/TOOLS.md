# Tools: adding your own things to the panel

The panel is a small Linux computer (a PocketBeagle 2, Debian, Python 3.13, a C++ compiler,
git) showing a 135 × 160 X11 screen on the LEDs. Anything that can open an X window can be on
it. **Tools** is the list of what you've added, and I modelled it on the Light SDK
(`lightphone/light-sdk`), so most of this should look familiar.

## A tool is a folder with a `lighttool.toml`

Put a folder in `~/tools` on the board and it's in the Tools list. There's nothing else to
register.

```toml
[tool]
id = "com.example.clock"      # dotted, lower case, two parts or more
label = "Clock"               # 1 to 50 characters
versionCode = 1               # an integer that only goes up
versionName = "1.0.0"         # major.minor.patch
exec = "python3 clock.py"     # this panel's one addition: the command, run by sh in the folder
```

`exec` is the only key the Light SDK doesn't have. Leave it out and a `tool.py` beside the
file is run. `permissions`, `capabilities` and `serverPackage` are read and listed. They aren't
enforced, because there's no sandbox and a tool is an ordinary program running as the board's
user.

So a program that already exists becomes a tool in five lines
([tools-examples/org.htop](tools-examples/org.htop/lighttool.toml)):

```toml
[tool]
id = "org.htop"
label = "htop"
versionCode = 1
versionName = "1.0.0"
exec = '"$DESK/apps/terminal" -T htop -e htop'
```

## The command

The command is `desk/tools.py`, on the board (`ssh` in, or use the Terminal on the panel):

| | |
|---|---|
| `tools.py new com.you.thing "Thing"` | a new tool in `~/tools/com.you.thing` from the template: two screens, a view model, a kept counter. Edit its `tool.py`; the list runs the file as it is |
| `tools.py install <folder or git URL>` | copies the folder or clones the repository into `~/tools/<id>`. The `lighttool.toml` may be at the top or in `tool/` (the SDK's layout). An installed tool is replaced only by a higher `versionCode` (`--force` otherwise) |
| `tools.py list [-v]` | what is installed, and any folder in `~/tools` that isn't a valid tool, with why |
| `tools.py check <folder>` | says what is wrong with a `lighttool.toml` |
| `tools.py run <id>` | starts it from the shell, as the list would |
| `tools.py remove <id>` | deletes its folder (the Tools app's "Manage" does the same on the panel) |

## Writing one: `lightsdk`

`desk/lightsdk.py` is the SDK's shape in Python (the board can't carry a JVM, so there's no
Kotlin or Compose here). This is how the two line up:

| Light SDK | here |
|---|---|
| `@InitialScreen class HomeScreen : LightScreen<R, VM>` | `@initial_screen class HomeScreen(LightScreen)` with `view_model_class = VM` |
| `@Composable override fun Content()` | `def content(self)`: returns a list of rows |
| `navigateTo(::Detail) { result -> }` | `self.navigate_to(Detail, on_result)` |
| `goBack(result)` | `self.go_back(result)` |
| `LightViewModel`, `onScreenShow`, `onCleared` | `LightViewModel`, `on_screen_show`, `on_cleared` |
| `willShow`, `willHide`, `onBackPressed` | `will_show`, `will_hide`, `on_back_pressed` |
| `dataStore`, `filesDir` | `light.data_store` (a dict, saved as JSON at every change), `light.files_dir` |
| `LightTextField(label, value, …, onClick)` | `TextField(label, value, on_click)` |
| the rest of `lightContext` | `light.probe()` (the wand: pixel, height, touching), `light.tilt()`, `light.screen` |

```python
from lightsdk import LightScreen, LightViewModel, initial_screen, Text, Button, light, run

class Counter(LightViewModel):
    def __init__(self):
        self.count = light.data_store.get("count", 0)
    def bump(self):
        self.count += 1
        light.data_store["count"] = self.count

@initial_screen
class HomeScreen(LightScreen):
    view_model_class = Counter
    def content(self):
        return [Text("Hello, panel"),
                Button("Count", self.view_model.bump, value=str(self.view_model.count))]

if __name__ == "__main__":
    run()
```

A screen is a list of rows, because the pointer is a magnet wand about as precise as a thumb.
The rows are `Text`, `Button`, `Choice` (opens a list of names), `Slider` (opens a slider) and
`TextField`. `content()` is called again after every tap and once a second, so there's nothing
to invalidate. Every screen has a "< Back" row first, and on the first screen it leaves the tool.

**What it doesn't do:** text entry into a row (the on-screen keyboard only types into X programs,
so `lightsdk` rows don't get it), notifications, background jobs, audio. It's for tools that are
lists.

## Anything else: just open a window

For a game, a visualiser, or another language, skip `lightsdk` and open an X window.

- **The screen is 135 × 160.** A window that size or larger gets the whole screen, and the
  desktop draws a back arrow in the top-left 14 × 14 (a tap sends Escape; a second tap within
  three seconds kills the program). Smaller windows are placed like the built-in apps.
- **Input is ordinary X events.** The wand is the pointer and a touch is button 1. If the
  extra controls are wired, the drum is the wheel (buttons 4 and 5), OK is Return, Back is
  Escape, Next is F3, and A and B are Return and Escape as well (yes and cancel, since
  2026-12-19, and before that F1 and F2, which only a keyboard sends now).
- **Set the window property `_HUBBA_NO_DWELL`** (any value) on a canvas, or a wand held still
  will click on it.
- **A colour from the user:** `import picker; colour = picker.pick(0xFF8000, "Brush")` shows the
  system's colour picker over your window and gives back 0xRRGGBB, or None for Cancel. From
  anything that isn't Python, `python3 "$DESK/picker.py" FF8000 Brush` prints the colour.
- **No back arrow:** set `_HUBBA_NO_ARROW` on a window that has the whole screen and the
  desktop's arrow isn't drawn over it. Then you have to give the way out yourself (Glow shows
  an X in whichever corner the pointer comes to).
- **The wand's light over your window:** set the window property `_HUBBA_GLOW` (a cardinal)
  to 0 and the wand's light is off while your window has the screen, or to 1 and it's dim.
  Set it before the window is mapped. Settings → LEDs → In apps can overrule it for a window
  whose name is one of the built-in apps'. For any other window, the line `light_in_NAME=off`
  (or `dim`, `full`) in `~/.guyghtos` does that, with NAME being your window's name in small
  letters and digits.
- **The trackball as keys:** set `_HUBBA_BALL_KEYS` on your window and, while it has the
  screen, the ball doesn't move the pointer. Each step comes as a tap of KP_Left, KP_Right,
  KP_Up or KP_Down and its press as KP_Begin (Paint turns its colour wheel with them; since
  2026-12-26).
- **The drum beside the wand:** a turn of the drum takes the pointer from the wand, which
  gets it back by moving eight pixels. Set `_HUBBA_BOTH_HANDS` on your window and it doesn't.
  Bricks for two uses that, with the wand on one paddle and the drum on the other. Duel does the
  same, and it asks for the drum's push as a key of its own, `_HUBBA_DRUM_PUSH`, so the push and
  the wand's touch are two players' shots.
- **The wand, the motion sensor and the clicker** are plain files (see
  [What the panel tells a tool](#what-the-panel-tells-a-tool)).
- **Mind the light.** These are LEDs on a modest supply, so keep backgrounds black and bright
  areas small. Colours under about 120 of 255 barely show.

There are worked examples in this repository: `desk/bricks.py` (a game in Python with
python-xlib), `desk/paint.py`, `sand/` (C++ with Xlib, built with `make`), `desk/dream.py`.

Your tool's environment has `LIGHT_TOOL_ID`, `LIGHT_TOOL_LABEL`, `LIGHT_TOOL_DIR`,
`LIGHT_FILES_DIR` (a folder of its own, created for it), `DISPLAY`, `DESK` (the `desk/`
folder) and a `PYTHONPATH` that finds `lightsdk` and `listapp`.

## What the controls do, everywhere

Every screen responds to every control, and the same control means the same kind of thing
everywhere. A tool made with `lightsdk` gets the "any list" column for free, and a window of your
own should follow it.

| control | X event | the first list | any list (Settings, Files, Tools, a `lightsdk` tool) | Motion, Diagnostics | games (Sand, Bricks and the rest) |
|---|---|---|---|---|---|
| the wand | pointer, button 1 | a tap starts it | a tap on a row | a tap: the next page | the game's own |
| the drum | buttons 4, 5 | the mark up, down | the mark up, down; past a page's end, the next page. In an editor of a number: the value, up is more | the page before, the next | the game's own |
| OK | Return | starts the marked one | a tap on the marked row | the next page | the game's own |
| Back | Escape | out of a folder | back a page; from the first page, out. The same as a tap on the list's first row, "< Back", which every list has (an app's first list too, since 2026-12-28) | out | out |
| Next | F3 | the mark down | the next page (after the last, the first) | the next page | the game's own |
| A, B | Return, Escape, a tap each (since 2026-12-19: yes and cancel, what OK and Back are; before, F1 and F2) | as OK, as Back | as OK, as Back | as OK, as Back | as OK, as Back (Bricks' paddle is the pointer's, the drum's and a keyboard's arrows' now; Paint's undo and redo are a keyboard's F1 and F2 or z and y) |
| Back held | (the line `home`) | | out of whatever shows, cut off | | |
| OK held | (the line `kbd`) | | the on-screen keyboard | | |
| A held 0.6 s | (Return down that long) | | the row's own, in an app that gives `listapp.run()` a `held` (Settings: a favorite, or one no more); else a tap. On the Light skin | | |
| **A and B held five seconds** | (the line `main`) | | **out of everything to the first list, and the panel's chips set up again** | | |

"The mark" is the row the buttons are on. It shows the way the row under the pointer does, a
colour a letter. Moving the pointer takes the mark back. A tap on the desktop's top line closes the
app that's showing. In a corner the wand counts as touching from a little higher up, so that line
is always within reach (`probe_corner` in `~/.guyghtos`, Settings → Magnets → Corners).

Glow and 3 Body show nothing but themselves. In them Back leaves, and OK, Next, A and B open their
settings. Paint and the terminal keep the keys for themselves (in Paint the wheel goes over its
icons, Next changes the colour, and the ball turns its colour wheel). An arrow that hasn't moved
for three seconds goes away, and it's back at the next move.

## What the panel tells a tool

Hubba, the program that drives the LEDs and reads the sensors, keeps these in `/run/hubba`,
rewritten many times a second. Read them like any file. A file that's missing or more than half a
second old means there's nothing to report (no wand near, no sensor wired).

| file | what | from `lightsdk` |
|---|---|---|
| `magnet` | the wand: x y z in mm from the panel's middle, fit ok (1), its error in mm, **pixel x, pixel y, height over the glass in mm**, then how it leans | `light.probe()` |
| `motion` | the motion sensor, a line a thing: `down X Y Z` (g), `spin X Y Z` (degrees a second), `field X Y Z` (microtesla; `beyond` after it when a magnet swamps it), `warm T` (°C), `shakes N`, `chip NAME`. Axes: x to the picture's right, y down it, z out towards you | `light.motion()` |
| `tilt` | the same sensor's `down` and shake count alone, on one line | `light.tilt()` |
| `controls` | every control: its pin, what it reads now, how often it has moved. A button that reads `copies ball down` is on that line's wire: a fault in the wiring, and Hubba takes no press from it | |
| `tmag` | the sixteen magnetometers behind the panel, a line each | |
| `/tmp/hubba-status` | Hubba's own report, every second: frame rate, the fit, the brightness in force | |

And one file takes lines **from** you, `/run/hubba/say` (append to it: `echo "click tap" >> /run/hubba/say`):

| line | what it does | from `lightsdk` |
|---|---|---|
| `click tap` (or `press`, `step`, `ab`, `ask`, `a`, `b`, `drum`, `ball`, `roll`) | the clicker in the case: one of its named clicks | `light.click("tap")` |
| `click relays tap=main step=soft a=both roll=off` | which relay plays each named click: `main` (the first), `soft` (the second), `softer` (the second, each pulse cut short), `both`, `off`. Until Hubba stops; the desktop says its settings (`click_a`, `click_b`, `click_step`, `click_drum`, `click_roll`, `click_ball`, `click_tap`, `click_ask`: Settings → Clicks) each minute | |
| `click soft 12 30 12` (or `both`, `main`, `softer`) | numbers played on that relay | |
| `click hold main` | that relay's coil in and kept in (`soft`, `both` likewise; `click hold off` lets go). Hubba lets go by itself 3 s after it was last said, so say it again, every second or so, for as long as you mean it: Diagnostics' Ctrl page does. The relay's LED nood is lit while it is held, the coil draws some 120 mA, and its field at the sensors may put the wand's pointer off. A dark panel holds no coil: said while the panel sleeps, it lets go | |
| `click short 3` | the milliseconds a pulse on `softer` is in for at the most (1 to 60; plays nothing; the desktop says its setting `click_short`, Settings → Clicks → Softer ms, each minute) | |
| `click long 12` | the milliseconds every pulse on `soft` is in for (1 to 60, or 0: as the click's pattern has it; plays nothing; the setting `click_long`, the row Soft ms) | |
| `click 15 40 15` | a click of your own: milliseconds in, out, in (six numbers at the most, 60 ms in at the most) | `light.click("15 40 15")` |
| `re-init panel` | the LED chips' set-up written again (a frame's flicker); the desktop does it by itself when apps change. It also brings back a panel that is out | |
| `panel off`, `panel on` | the panel's supply off through its switch with the board still up, and back with the chips set up again. **These two are the desktop's own (its "Sleep after"). If a tool sends `panel off`, the desktop still acts as if the panel is lit.** To put the device to sleep from a tool: `desk/tell sleep` | |

That file also takes Hubba's own settings by name (`level=`, `current gain=` and the rest, which the
Settings app's Panel page writes there). **Leave the brightness ones alone in a tool,** because
on the battery a bright full panel is more than the supply gives, and the board browns out.

[tools-examples/phone.guyght.level](tools-examples/phone.guyght.level/tool.py) is a whole tool made of
these. It's forty lines, with the motion sensor, a click when the panel comes level, and a number it
keeps. `desk/motion.py` is the compass, the level and the rest as a window of its own, with the sums.

## Pages have dots

A list longer than a screen shows its pages as dots down the right-hand edge, a ring a page and the
showing one filled (`listapp.py`: `page_marks()`). Past a dozen pages it's a thin bar with a thumb.
A `lightsdk` tool gets them for free. A window of your own with pages should draw the same five-pixel
dots, nine apart, three pixels in from the right (`desk/motion.py` does it in twelve lines).

## Dreaming a tool

Settings → Desktop → Dream chooses what the panel shows when it's left alone. It lists the built-in apps.
To dream a tool, set it from a shell with `desk/set dream <name of a starter in desk/apps>`.
(Tools aren't in that list yet.)
