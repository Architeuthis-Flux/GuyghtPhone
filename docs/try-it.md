# Try guyghtOS on your own computer

Partway through the build I blew the PocketBeagle somehow. While I waited for a new one I put guyghtOS on a
Linux tablet, with the tablet's screen standing in for the LED panel and my finger for the wand. That
stand-in is still in the repo, and it works with a mouse too, so you can try the desktop and the apps without
building any hardware.

![The window on a computer: the first list in large square pixels, the word Apps in rainbow colours with a small light on it where the mouse is, and under it a second small window with the device's buttons](../media/try-it-window.png)

*The window with the mouse over Apps. The small window under it has the device's buttons.*

There are three ways to get it. The first works anywhere Docker does, and the other two are for Linux.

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

The second small window has the same buttons to click. Anything else you type at the big window goes to the
desktop as keys.

The relays, the trackball, the knob and the tilt sensor aren't there, so nothing clicks and the apps that use
tilt have nothing to read. Settings' Reboot and Power off do nothing.

## In a browser, with Docker

If you have Docker, these two lines build it and start it:

```sh
docker build -t guyghtos https://raw.githubusercontent.com/Architeuthis-Flux/GuyghtPhone/main/Beagle/Dockerfile
docker run --rm -p 127.0.0.1:6080:6080 guyghtos
```

Then open <http://localhost:6080>. The first line downloads the two repos and compiles them inside a container,
which took a minute or two on my Mac. The second starts it, and Ctrl-C stops it.

The mouse in the browser tab is the wand. If your browser keeps a key for itself (F1 or F3, say), click that
button in the small window.

Nothing is installed on your computer but the Docker image, which is about 230 MB. `docker rmi guyghtos` removes
it. Docker keeps what the first line downloaded, so to get a newer version later, add `--no-cache` to that line. The page at port 6080 has no password, and `127.0.0.1` in the second line keeps it to your own computer.

## Ready built, on Linux

This is the same thing already compiled, for Debian 12, Ubuntu 24.04 or anything newer:

```sh
sudo apt install xvfb xfonts-base xfonts-75dpi xfonts-100dpi x11-utils x11-apps xterm xdotool python3-xlib python3-pil libxpm4
wget https://github.com/Architeuthis-Flux/GuyghtPhone/releases/latest/download/guyghtos-linux-x86_64.tar.gz
tar xzf guyghtos-linux-x86_64.tar.gz
guyghtos/Beagle/tablet.sh
```

Two windows open. Closing the big one stops everything.

The download is 15 MB. On a 64-bit ARM computer, use `guyghtos-linux-aarch64.tar.gz` in the second and third
lines. On a system older than Debian 12 it won't start, because its C library is too old, so build it from
source there.

## From source, on Linux

### 1. Packages

```sh
sudo apt install git g++ make xvfb xfonts-base xfonts-75dpi xfonts-100dpi x11-utils x11-apps xterm xdotool \
  python3-xlib python3-pil libx11-dev libxext-dev libxpm-dev
```

This is the only step that uses `sudo`. The names are Debian's and Ubuntu's.

### 2. Download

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

### 3. Build

```sh
cd GuyghtPhone/Beagle
make hubba desk
make -C sand && make -C circuit && make -C semi semi
```

The first `make` builds the program and the window manager that the Mac skin uses. The second line builds Sand,
Circuit and Semi, which are the three apps written in C++.

### 4. Run

```sh
./tablet.sh
```

Two windows open. Closing the big one stops everything.

## The first start

The first start writes a settings file, `~/.guyghtos`, with my device's look, which is the list of words, the
wand's light as I have it set, no click from holding still, and a made-up magnet that's stronger than the real
one. It has to be stronger because at the real wand's strength the program refuses a magnet over the top and
bottom rows of the picture, and you couldn't reach the top line. If you already have that file, it's left alone.

From there, [the tour](tour.md) has things to try in each app and [the user guide](user-guide.md) has what the
controls do.

## How far I've tried it

I ran it for three days on one tablet, a Vulcan with an Atom processor and Linux Mint 20.2, from December 21
to 23.

On December 30 all three ways were run on my Mac in clean containers, as a user who isn't root, with a hidden X
screen standing in for the computer's own:

- The Docker way, with the picture opened in Chrome.
- The ready-built download, both files, on Debian 12 and on Ubuntu 24.04 with no compiler installed.
- The steps from source, on Ubuntu 24.04, for a PC's processor and for ARM.

Each time the window came up with the first list, the pointer and its light followed the mouse, and a click
opened the Apps folder. On the from-source run Circuit, Settings and Help were opened too, and so was the Mac
skin with its window manager.

That leaves out a real screen with a mouse in my hand, a touch screen other than that tablet's, Wayland (where
the window would go through XWayland), Windows, and any Linux that isn't Debian or Ubuntu.

If something fails for you, [open an issue](https://github.com/Architeuthis-Flux/GuyghtPhone/issues) and I'll fix
this page.

## What it needs

- X11 on Linux. The Docker way brings its own.
- Python 3.11 or newer. The files all compile on 3.9, but the Tools app needs 3.11, and the device runs 3.13.
  The tablet's Mint had 3.8, which is too old for the Help and Tools apps, so I built a newer Python for it.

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
rid of all of it, delete the `guyght` or `guyghtos` folder and the ones in this table. With Docker all of these
are inside the container and go when it stops.

## How it's put together

`tablet.sh` starts three things. `hubba` runs on a model of the board instead of the board. The desktop runs on a
hidden X screen of 135 x 160 pixels, the same way it does on the device. `tablet_view.py` is the window. It asks
Hubba for its picture up to thirty times a second, and it writes the mouse's place into a file that the fit reads
as a magnet. [Adding to it](developing.md) lists the files they talk through.

The Docker way runs the same three in a container, on one more hidden screen that the browser looks at through
noVNC. [`Beagle/Dockerfile`](../Beagle/Dockerfile) is the whole recipe, and the ready-built download comes out of
its first stage.

Two lines of Circuit's own `make check` and two of Semi's fail in this copy, because some of the files they
compare against aren't in the repo.
