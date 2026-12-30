# Adding to it

**Who this is for.** You have a Guyght Phone, or just this repo, and you want it to do one more thing.

**What you end up with.** Your own row in its list. The smallest kind, a tool, is one command and a five-line
file.

The device is a Linux computer with an X screen 135 pixels wide and 160 high. Anything that draws in an X
window runs on it, and I built it to be changed. This page is the map. [TOOLS.md](../Beagle/TOOLS.md) and
[desk/README.md](../Beagle/desk/README.md) are the full references, and they're on the device too.

<img src="../media/screens/tools.png" width="300" alt="The Tools list on the panel: Back, a tool, Manage, How to add one">

*Where a tool of yours shows up. (This is a still from a simulation of the screen, so it isn't a photo. Here's
[how those are made](how-it-works.md#how-the-films-on-these-pages-are-made).)*

## Three ways in, smallest first

### 1. A tool

A tool is a folder in `~/tools` with a manifest. I modelled it on the Light SDK on purpose.

```sh
cd ~/GuyghtPhone/Beagle
python3 desk/tools.py new you.name.thing "Thing"      # a working two-screen tool
python3 desk/tools.py install tools-examples/phone.guyght.level
python3 desk/tools.py list | check | run ID | remove ID
```

`lighttool.toml` has five lines: `id`, `label`, `versionCode`, `versionName`, `exec`. The Python kit is
`desk/lightsdk.py`: `LightScreen`, `LightViewModel`, `Text`, `Button`, `Choice`, `Slider`, `TextField`, a kept
store, and `light.click()`, `light.probe()`, `light.motion()`, `light.tilt()`. Tools show up under Tools.

### 2. A list app

Most built-in apps (Settings, Files, Help) are a list of rows. `desk/listapp.py` does the drawing, the paging,
the wand's tap, the drum, A and B:

```python
import listapp
def rows(): return [("Hello", "world"), ("Level", "3")]
def tap(row, steps): ...
listapp.run("Mine", rows, tap)
```

[files.py](../Beagle/desk/files.py) is 80 lines and a good one to copy.

### 3. Any X program

Python with Xlib (that's how the games are done), C++ with Xlib (Sand, Circuit, Semi), or anything else. To put it
on the desktop:

- `desk/apps/NAME`: an executable starter, usually two lines: `exec python3 "$DESK/NAME.py" "$@"`
- `desk/apps/NAME.xpm`: a 16 x 16 picture. Without it the app won't be in any list.
- `desk/help/NAME.md`: its help page (below).

It shows up in the list at the desktop's next start, under Apps. Which folder it's in, and the order, are
`FOLDERS` and `ORDER` in `desk/deskd.py`. Settings, Desktop, "Top menu" puts any app on the first list.

## What the controls send

| Control | Your window gets |
|---|---|
| Wand hovering, touching | pointer motion; button 1 down and up |
| Trackball | pointer motion; its press is button 1 |
| Drum | buttons 4 and 5 (the wheel) |
| A, B | Return and Escape, one tap each as the button is let go |
| Drum's push | as A |

A window can ask for more by setting a property on itself (any value):

| Property | Effect |
|---|---|
| `_HUBBA_DRUM_KEYS` | the drum comes as the keys Up and Down, to the window in front wherever the pointer is |
| `_HUBBA_DRUM_PUSH` | the drum's push comes as KP_Enter instead of as A |
| `_HUBBA_OWN_AB` | A and B come as F1 and F2, down for as long as they are held (a paddle, a held action) |
| `_HUBBA_BALL_KEYS` | the trackball comes as KP_Left, KP_Right, KP_Up, KP_Down and its press as KP_Begin; it doesn't move the pointer |
| `_HUBBA_BOTH_HANDS` | the drum doesn't take the pointer from the wand (two players) |
| `_HUBBA_NO_DWELL` | no hold-to-click over this window (a canvas) |
| `_HUBBA_GLOW` | the wand's glow: 0 off, 1 dim |
| `_HUBBA_NO_ARROW`, `_HUBBA_NO_CORNER` | the app has its own way out |

TOOLS.md has a table of what every control should do in every app. The house rule is that every button does
something on every screen.

## Files instead of an API

Hubba publishes what it knows as small text files in `/run/hubba`, and takes commands as lines appended to one
of them.

| File | What |
|---|---|
| `magnet` | the wand: place, height, lean, strength |
| `pointer` | where the desktop has the pointer, and whether it is down |
| `controls` | every control: pins, level now, count |
| `tilt`, `motion` | which way is down; spin, shakes, temperature |
| `tmag` | the sixteen sensors' readings |
| `level` | the brightness, and whether the knob or a setting set it |
| `click` | the click patterns and relays (after `click list`) |
| `say` | **commands in**, one a line |

```sh
echo "click tap" >> /run/hubba/say              # a haptic click: tap, step, a, b, drum, ball, roll, ask
echo "click 15 40 15" >> /run/hubba/say         # your own: milliseconds in, out, in
echo "click soft 12" >> /run/hubba/say          # on the second, softer relay
echo "re-init panel" >> /run/hubba/say          # set the LED chips up again
echo "panel off" >> /run/hubba/say              # the panel's supply off ("panel on": back)
echo "reboot" >> /run/hubba/say
```

Settings are `name=value` lines in `~/.guyghtos`, and `desk/set NAME VALUE` writes one safely. A new row on a
Settings page is one tuple in `desk/settings.py` (`table()`, `magnets()`, `controls()`, `clicks()`).

## Help pages

Each app gets one file, `desk/help/NAME.md`, in a small subset of Markdown: `# Name`, a sentence, then `## How it
works`, `## Controls`, `## Tips`, `## Leaving` with paragraphs and `- ` bullets. No tables, links or
formatting, and ASCII only, because that's all the panel's pager shows. The same files become the pages in
[docs/apps/](apps/) and on the web. `python3 desk/help.py --check` fails if an app has no page.

## Trying things without the device

You don't need the device to write for it. Everything below runs on an ordinary computer or on a second,
hidden screen.

- `make check` in `Beagle/` builds Hubba against a model of the PRUs and runs every check on any computer.
- `HUBBA_MODEL=1 ./hubba` runs the whole program on that model.
- [tablet.sh](../Beagle/tablet.sh) runs the model, the desktop on a hidden X screen and a window that stands in
  for the panel, on a PC.
- On the device, a second hidden screen keeps a test off the live one:
  `first-run/try_app.sh NAME` starts an app on `Xvfb :7` and sweeps a pointer over it.
- `python3 desk/fake_probe.py 30,62,40,0.5` is a pretend wand.
- Every app answers `--check` with its own asserts; `make check-desk-apps` runs them all.
- [Beagle/sim/](../Beagle/sim/) plays a made-up wand to the device's own fit and light and films the result.
  The films in these pages are made with it ([how](how-it-works.md#how-the-films-on-these-pages-are-made)).

## Changing Hubba itself

`cd ~/GuyghtPhone/Beagle && make hubba` takes eight to ten minutes on the board, and the panel lags while it
runs. `sh first-run/build_board.sh NAME` is the safe way to do it (it keeps the old program and only swaps a
checked one in), and if you're on a Mac `./cross.sh` is the fast way. Restart Hubba with the wand in its holder
or away.

Hubba's sources are split in two. [src/](../src/) is shared with the microcontroller build
([rp2350-build.md](rp2350-build.md)), and `Beagle/` holds the parts that are only the PocketBeagle's: the PRU
link (`board/link.h`), the sensors (`tmag.h`, `fit.cpp`), the controls (`toy.h`), the clickers (`click.h`), the
desktop's side (`desk.h`).
