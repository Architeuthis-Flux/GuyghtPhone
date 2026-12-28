# sim: the films in the docs

The moving pictures in the docs are not filmed with a camera. They are made here, from the device's own
programs, and every one says so where it is shown.

A film is three things laid on one another:

| | where it comes from |
|---|---|
| **the wand** | a path written by hand in `scenes.py`: where its tip goes, how high, when it touches |
| **the light under it** | the device's own fit and light ([../fit.cpp](../fit.cpp), with Testolomew's locator and its probe light), run on sixteen sensors made of software and a made-up magnet that follows the path: `wandsim.cpp` |
| **the screen** | the device's own desktop and apps, run on the device on a second X screen that nobody sees, with the fit's answers played to it as Hubba would hand them over: `desk.sh`, `record.py` |

`film.py` then lays the light over the screen the way Hubba does, shows every pixel as an LED, and draws the
wand where the path had it. The stick is drawn pulled back along its own length by its height over the glass,
so the gap between its tip and its light is how high it is held. Tip on the light is a touch.

What is real and what is not:

- **Real:** the fit, its lag and its small errors (the light is where the fit found the magnet, not where the
  path put it), the light's look (the settings in `light.txt` are the one device's), the tap by height, every
  pixel of the desktop and the apps.
- **Made up:** the magnet (a perfect dipole, 18,008 mT mm³, over sensors with no noise of their own beyond
  what the model gives them), the glass (flat, 10 mm over the sensors: no calibration), the hand (a path with
  a little sway), the look of the LEDs and of the stick.
- **Not in a film:** the clicks, the trackball, the drum, the tilt sensor, and how bright the real thing is.

## Making them

On a computer with the tree, a C++ compiler, Python with numpy and PIL, and ffmpeg:

    make check                  # in the folder above: builds the fit's objects wandsim links
    make -C sim check
    python3 sim/scenes.py --check && python3 sim/film.py --check
    OUT=../media/screens python3 sim/scenes.py light      # needs no device

A scene that shows the desktop needs the device on the link (`BBN_HOST`, [../first-run/bbn](../first-run/bbn)),
with this tree on it, and nobody using it: the second desktop is only started while the real one says it is
dreaming or asleep (`desk.sh away`). Nothing of the real desktop is touched: the second one has its own run
folder, settings file and home, and no sleep or power-off timers.

    OUT=../media/screens python3 sim/scenes.py home paint sand

| file | |
|---|---|
| `scenes.py` | the scenes, and the steps from a scene to its film |
| `wandsim.cpp` | the fit and the light on a made-up magnet: `track.txt` (the fit's lines, sixty a second) and `glow.rgba` (the light, thirty pictures a second) |
| `light.txt` | the light's and the tracking's settings, as on the one device |
| `desk.sh` | on the device: start and stop the second desktop; whether anybody is at the real one |
| `record.py` | on the device: play a track to that desktop and keep its screen, picture by picture |
| `film.py` | the pictures as LEDs with the wand drawn in: `.mp4`, `.gif`, `.png` |

A film is 30 pictures a second; its GIF is 15, 372 pixels wide, so that a page on GitHub can carry a few.
