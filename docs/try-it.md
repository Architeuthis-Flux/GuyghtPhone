# Try guyghtOS on a Linux computer

Partway through the build I blew the PocketBeagle somehow. While I waited for a new one I put guyghtOS on a
Linux tablet, with the tablet's screen standing in for the LED panel and my finger for the wand. That
stand-in is still in the repo, and it works with a mouse too, so you can try the desktop and the apps on a Linux
computer without building any hardware.

![The first list, simulated: a wand comes down over it, the word under its tip turns rainbow, and a tap opens a folder](../media/screens/home.gif)

*This film is one of the simulations from [the tour](tour.md), because I don't have a screenshot of the window
itself. The window shows the same picture as plain square pixels, five to an LED.*

## What you get

It's the same `hubba` program, the same desktop and the same apps as on the device. On a computer the sixteen
Hall sensors are made of software, and wherever your mouse is, a made-up magnet is put over them. The program
then finds that magnet the way it finds the real wand, so the pointer and the light under it are its own work.

| On the computer | On the device |
|---|---|
| The mouse moved with no button held | the wand held 25 mm over the glass, so the pointer and its light follow it |
| The mouse button held | the wand on the glass, which is a tap or a drag |
| The mouse wheel | the drum |
| A finger on a touch screen | the wand on the glass |
| Esc, Enter, F3 | Back, OK, Next |
| F1, F2 | the A and B buttons (both together open an app's help page, as on the device) |
| Page Up, Page Down, End | the drum turned one way, the other way, and pushed |

A second small window has the same buttons to click. Anything else you type at the big window goes to the
desktop as keys.

The relays, the trackball, the knob and the tilt sensor aren't there, so nothing clicks and the apps that use
tilt have nothing to read. Settings' Reboot and Power off do nothing.

## How far I've tried it

I've only ever run it on that one tablet, a Vulcan with an Atom processor and Linux Mint 20.2, out of my working
folder, from December 21 to 23. The code has changed since then. Nobody has run the steps below from a fresh
download on another computer yet, and that includes me.

What I checked on December 30 is that step 2's downloads work as written, that the code they bring builds the
program and passes its checks on a Mac, and that the made-up magnet is found at the middle and at every edge of
the picture. The window manager, the desktop starting up and the window itself weren't part of that, because a
Mac can't run them.

If a step fails for you, [open an issue](https://github.com/Architeuthis-Flux/GuyghtPhone/issues) and I'll fix
this page.

## What you need

- A Linux computer with a desktop. I ran it under X11. On Wayland the window would go through XWayland, which I
  haven't tried.
- Python 3.11 or newer. The files all compile on 3.9, but the Tools app needs 3.11, and the device runs 3.13.
  The tablet's Mint had 3.8, which is too old for the Help and Tools apps, so I built a newer Python for it.
- The packages in step 1. Their names are Debian's and Ubuntu's.

## 1. Packages

```sh
sudo apt install git g++ make xvfb xfonts-base xfonts-75dpi xfonts-100dpi x11-utils x11-apps xterm xdotool \
  python3-xlib python3-pil libx11-dev libxext-dev libxpm-dev
```

This is the only step that uses `sudo`.

## 2. Download

```sh
mkdir guyght && cd guyght
git clone --depth 1 --filter=blob:none --sparse https://github.com/Architeuthis-Flux/GuyghtPhone
git -C GuyghtPhone sparse-checkout set Beagle src tools
git clone --depth 1 --filter=blob:none --sparse -b v6-body https://github.com/Architeuthis-Flux/Testolomew
git -C Testolomew sparse-checkout set src
```

The second repo is Testolomew, my firmware for tracking a probe over a breadboard. guyghtOS uses its
magnet-locating code, so it has to sit beside GuyghtPhone, and it has to be the `v6-body` branch. The `sparse`
lines leave out the films, the photos and the board files, which keeps the two downloads to about 40 MB.

## 3. Build

```sh
cd GuyghtPhone/Beagle
make hubba desk
make -C sand && make -C circuit && make -C semi semi
```

The first `make` builds the program and the window manager that the Mac skin uses. The second line builds Sand,
Circuit and Semi, which are the three apps written in C++.

## 4. Run

```sh
./tablet.sh
```

Two windows open. Closing the big one stops everything.

The first start writes a settings file, `~/.guyghtos`, with my device's look, which is the list of words, the
wand's light as I have it set, no click from holding still, and a made-up magnet that's stronger than the real
one. It has to be stronger because at the real wand's strength the program refuses a magnet over the top and
bottom rows of the picture, and you couldn't reach the top line. If you already have that file, it's left alone.

From there, [the tour](tour.md) has things to try in each app and [the user guide](user-guide.md) has what the
controls do.

## Don't run it as root

`tablet.sh` won't start as root. On the PocketBeagle the program runs as root and maps the board's memory to
reach its pins, and as root on a PC it would open the PC's own memory the same way. So the `sudo make ...` and
`sudo ./hubba` lines in the other guides are only for the board. Don't use them on a computer.

## Two files that are only for my tablet

`tablet_touch.py` reads the tablet's touch chip directly, so that a finger held over the glass counts as the wand
in the air. `tablet_gain.py` changes that chip's stored settings. Both are written for one chip (a Goodix GT9271)
in one tablet. The window only tries to start the reader on a computer whose touch screen is a Goodix one, the reader stops
at once unless the chip says it's a GT9271, and nothing starts `tablet_gain.py` by itself. Leave both alone on
anything else.

## What it leaves on your computer

| | |
|---|---|
| `~/.guyghtos` | the desktop's settings |
| `~/hubba-data` | Hubba's own saved settings |
| `~/Pictures/hubba` | what you paint in Paint |
| `~/tools` and `~/.local/share/light-tools` | tools, if you install any in the Tools app |

While it runs it also keeps working files in a folder called `hubba` under `$XDG_RUNTIME_DIR` (or `/tmp`). To get
rid of all of it, delete the `guyght` folder and the ones in this table.

## How it's put together

`tablet.sh` starts three things. `hubba` runs on a model of the board instead of the board. The desktop runs on a
hidden X screen of 135 x 160 pixels, the same way it does on the device. `tablet_view.py` is the window. It asks
Hubba for its picture up to thirty times a second, and it writes the mouse's place into a file that the fit reads
as a magnet. [Adding to it](developing.md) lists the files they talk through.

Two lines of Circuit's own `make check` and two of Semi's fail in this copy, because some of the files they
compare against aren't in the repo.
