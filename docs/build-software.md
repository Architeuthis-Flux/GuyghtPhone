# Build one: the software

**Who this is for.** You have [the hardware](build-hardware.md) wired, or at least a PocketBeagle 2 on your
desk, and you want the desktop on the LEDs.

**What you end up with.** A board that starts by itself into guyghtOS: a picture about six seconds after the
button, the list of apps after about half a minute.

**How long it takes.** The build itself is eight to ten minutes on the board. The rest is typing: eight short
steps. Be warned that this is the path the one existing unit took, written down afterwards. There is no
installer that does it in one go, and the list at the end says which steps were never repeated on a second
card.

<img src="../media/pocketbeagle.jpg" width="420" alt="A PocketBeagle 2 on a workbench with a red USB cable plugged in and three wires soldered to one end">

*The computer: a PocketBeagle 2.*

## What you need

- A PocketBeagle 2 with its Debian 13 image on a card (step 1 says which).
- A computer with `ssh`, and a USB cable to the board. A Mac was used; none of it was ever tried from Windows.
- This repo and a checkout of [Testolomew](https://github.com/Architeuthis-Flux/Testolomew) beside it (step 2).
- For the first start: the wand, and somewhere to put it that is not near the panel.

## What runs

| Piece | What it is | Where |
|---|---|---|
| `hubba` | C++: drives the panel from the two PRUs, reads the sixteen sensors and fits the wand's place, reads the controls, plays the clickers | [Beagle/](../Beagle/), with shared sources in [src/](../src/) |
| guyghtOS | Python: an X server with no screen (Xvfb, 135 x 160), the desktop (`deskd.py`), the apps | [Beagle/desk/](../Beagle/desk/) |
| PRU firmware | two small assembly programs, one a PRU | [Beagle/pru/](../Beagle/pru/) |
| USB gadget | makes the board a network card, a serial port and a little read-only drive on both device ports | `guyght-usb-gadgets`, `guyght-usb.sh` |

Hubba shows whatever the X screen holds while the file `/run/hubba/desk` exists, and its own patterns otherwise.
The two talk through files in `/run/hubba` ([developing.md](developing.md) lists them).

## 1. The card

- PocketBeagle 2 with its Debian 13 image (the unit runs kernel `7.3.5-arm64-k3-r13`, PREEMPT_RT). Which image
  file it began as was not written down; it was a BeagleBoard image that booted a "techlab workshop" entry by
  default.
- The image already has g++, make, TI's PRU compiler (`clpru`), the device-tree compiler, python3 with
  libgpiod, and git.
- The board has no network of its own once Wi-Fi is off. To install packages, lend it the computer's:
  on the computer `ssh -N -R 1080 USER@<board>`, on the board
  `sudo apt-get -o Acquire::http::Proxy=socks5h://127.0.0.1:1080 -o Acquire::https::Proxy=socks5h://127.0.0.1:1080 install ...`.

## 2. The sources

The build needs this repo and, beside it, a checkout of
[Testolomew](https://github.com/Architeuthis-Flux/Testolomew) (the magnet-locating code is shared with it):

```
~/GuyghtPhone/        this repo (src/, Beagle/, tools/)
~/Testolomew/         its sibling
```

From a computer: `make -C Beagle push BEAGLE=user@host` copies both (by content, not by date: the board's clock
is wrong whenever it has no network).

## 3. Build and install, on the board

```sh
cd ~/GuyghtPhone/Beagle
sudo make desk-packages      # Xvfb, fonts, xterm, xdotool, python3-xlib, the X headers
make                         # hubba and both PRU firmwares: eight to ten minutes on the board
make desk                    # the Mac skin's window manager
make -C sand && make -C circuit && make -C semi semi && nice make -C testolomew
sudo make service            # hubba.service: PRU firmware into /lib/firmware, hubba at every start
sudo make desk-service       # guyghtos.service: the desktop, as your user
sudo install -o root -g root -m 755 first-run/pmic-off /usr/lib/systemd/system-shutdown/pmic-off
```

- `hubba` runs as root (it maps `/dev/mem` and loads the PRUs). The desktop runs as your user.
- **The last line matters.** Without that shutdown hook a power-off only halts the processor: the power light
  stays on and the button does nothing until it is held for eight seconds. The hook tells the board's power
  chip to switch off. No make target installs it yet.
- `./cross.sh sysroot` once and then `./cross.sh` compiles on a Mac in seconds and only links on the board.
- `sh first-run/build_board.sh NAME` is the careful way to rebuild later: it keeps the program in place as
  `hubba.before-NAME`, builds beside it, runs the two checks that need the board, and swaps the new one in only
  if both pass.

## 4. Boot settings

In `/boot/firmware/extlinux/extlinux.conf` (keep a copy first):

- `timeout 10` and `quiet` on the default entry's `append` line. Never `timeout 0`.
- `fdtoverlays /overlays/k3-am62-pocketbeagle2-leds-off.dtbo /overlays/hubba-usb-header.dtbo`

The second overlay turns the header's USB port into a device port. Build it on the board
(`dtc -@ -I dts -O dtb -o hubba-usb-header.dtbo hubba-usb-header.dtso`) and copy it to
`/boot/firmware/overlays/`. **Install the USB gadget first (next step) and restart, then add the overlay:** the
other way round no port has a gadget at all.

## 5. USB

`sudo sh guyght-usb.sh --go`, then restart. Each device port then offers a computer two network cards (RNDIS
for Windows, CDC ECM for Mac and Linux), a serial port and a 4 MB read-only drive with a start page on it.

| Port | Windows | Mac, Linux |
|---|---|---|
| the socket on the case (header port) | 192.168.7.2 | 192.168.6.2 |
| the board's own USB-C | 192.168.8.2 | 192.168.9.2 |

The board hands the computer an address itself; there is no router and no DNS. `sudo sh guyght-usb.sh --undo`
takes it out.

## 6. Names

`sudo sh guyghtphone.sh --go` renames the first user to `GuyghtPhone`, the host to `guyghtphone`, moves the
tree to `~/GuyghtPhone`, and sets the account's password to the one written in that script. Change it with
`passwd`: that account can `sudo`. Run without `--go` it only looks and says what it would do. It takes two
restarts and puts everything back if a step fails. **Its root part had not been run on the existing unit when
this was written**, so treat it as untried.

## 7. What was switched off

Docker, containerd, nginx, Cockpit, the Wi-Fi and Bluetooth daemons, unattended upgrades and two apt timers are
disabled (not removed), and the journal is capped at 30 MB. It gets the desktop up in half a minute.

## 8. First start

- Start it with the wand away from the panel or in its holder: every start measures the sensors' zero.
- The picture appears about six seconds after the button; the list of apps after about half a minute.
- Then, on the device: Settings, Magnets, Calibrate (three strength taps and nine crosses), then Trace glass;
  Settings, Controls, Ball set-up; Settings, Panel for brightness and which way up.
- The scale of the battery reading is `battery_times` in `~/.guyghtos`: measure the cell with a meter and
  adjust it until Diagnostics agrees.

## Checks

`make check` in `Beagle/` builds and runs every check that needs no hardware (it runs on a Mac or a PC: Hubba
drives a model of the PRUs there). `make check-desk-apps` runs each Python app's own `--check`.

## Backing up the card

- `clone_card.sh copy | read FILE | write FILE` on a Mac with the card in a reader, the board shut down.
- `first-run/clone_card.py` copies a running board's card to a second card in the computer's reader and reads
  it back to compare. It was written for one card size and one machine; read it before using it.

## Not repeated on a second card

Everything above was done once, by hand, over two weeks. Never tried: the whole list in one sitting on a fresh
image; `guyghtphone.sh --go`; any of it from Windows.
