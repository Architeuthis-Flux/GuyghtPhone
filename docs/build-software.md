# Build one: the software

**Who this is for.** You have [the hardware](build-hardware.md) wired, or at least a PocketBeagle 2 on your
desk, and you want the desktop on the LEDs.

**What you end up with.** A board that starts by itself into guyghtOS, with a picture about six seconds after the
button and the list of apps after about half a minute.

**How long it takes.** The build itself is eight to ten minutes on the board. The rest is typing, in eight short
steps. Fair warning, this is the path my one unit took, and I wrote it down afterwards. There's no installer
that does it in one go, and the list at the end says which steps I never repeated on a second card.

<img src="../media/pocketbeagle.jpg" width="420" alt="A PocketBeagle 2 on a workbench with a red USB cable plugged in and three wires soldered to one end">

*The computer, a PocketBeagle 2.*

## What you need

- A PocketBeagle 2 with its Debian 13 image on a card (step 1 says which).
- A computer with `ssh`, and a USB cable to the board. I used a Mac, and I never tried any of it from Windows.
- This repo and a checkout of [Testolomew](https://github.com/Architeuthis-Flux/Testolomew)'s `v6-body` branch beside it (step 2).
- For the first start you need the wand, and somewhere to put it that's away from the panel.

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

- PocketBeagle 2 with its Debian 13 image (my unit runs kernel `7.3.5-arm64-k3-r13`, PREEMPT_RT). I didn't write
  down which image file it began as. It was a BeagleBoard image that booted a "techlab workshop" entry by
  default.
- The image already has g++, make, TI's PRU compiler (`clpru`), the device-tree compiler, python3 with
  libgpiod, and git.
- The board has no network of its own once Wi-Fi is off. To install packages, lend it your computer's:
  on the computer `ssh -N -R 1080 USER@<board>`, on the board
  `sudo apt-get -o Acquire::http::Proxy=socks5h://127.0.0.1:1080 -o Acquire::https::Proxy=socks5h://127.0.0.1:1080 install ...`.

## 2. The sources

The build needs this repo and, beside it, a checkout of
[Testolomew](https://github.com/Architeuthis-Flux/Testolomew) (the magnet-locating code is shared with it). It has
to be Testolomew's `v6-body` branch (`git clone -b v6-body ...`), because its `main` is older and lacks files
this build compiles:

```
~/GuyghtPhone/        this repo (src/, Beagle/, tools/)
~/Testolomew/         its sibling, on v6-body
```

From a computer, `make -C Beagle push BEAGLE=user@host` copies both. It goes by content and ignores the dates,
because the board's clock is wrong whenever it has no network.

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
- **Don't skip the last line.** Without that shutdown hook a power-off only halts the processor, so the power
  light stays on and the button does nothing until you hold it for eight seconds. The hook tells the board's
  power chip to switch off. No make target installs it yet.
- `./cross.sh sysroot` once and then `./cross.sh` compiles on a Mac in seconds and only links on the board.
- `sh first-run/build_board.sh NAME` is the careful way to rebuild later. It keeps the program in place as
  `hubba.before-NAME`, builds beside it, runs the two checks that need the board, and swaps the new one in only
  if both pass.

## 4. Boot settings

In `/boot/firmware/extlinux/extlinux.conf` (keep a copy first):

- `timeout 10` and `quiet` on the default entry's `append` line. Never `timeout 0`.
- `fdtoverlays /overlays/k3-am62-pocketbeagle2-leds-off.dtbo /overlays/hubba-usb-header.dtbo`

The second overlay turns the header's USB port into a device port. Build it on the board
(`dtc -@ -I dts -O dtb -o hubba-usb-header.dtbo hubba-usb-header.dtso`) and copy it to
`/boot/firmware/overlays/`. **Install the USB gadget first (next step) and restart, then add the overlay.** Do
it the other way round and no port has a gadget at all.

## 5. USB

`sudo sh guyght-usb.sh --go`, then restart. Each device port then offers a computer two network cards (RNDIS
for Windows, CDC ECM for Mac and Linux), a serial port and a 4 MB read-only drive with a start page on it.

| Port | Windows | Mac, Linux |
|---|---|---|
| the socket on the case (header port) | 192.168.7.2 | 192.168.6.2 |
| the board's own USB-C | 192.168.8.2 | 192.168.9.2 |

The board hands the computer an address itself, so there's no router and no DNS. `sudo sh guyght-usb.sh --undo`
takes it back out.

## 6. Names

`sudo sh guyghtphone.sh --go` renames the first user to `GuyghtPhone`, the host to `guyghtphone`, moves the
tree to `~/GuyghtPhone`, and sets the account's password to the one written in that script. Change it with
`passwd`, because that account can `sudo`. Run it without `--go` and it only looks and says what it would do. It
takes two restarts and puts everything back if a step fails. **I hadn't run its root part on my unit when I
wrote this**, so treat it as untried.

## 7. What was switched off

I disabled Docker, containerd, nginx, Cockpit, the Wi-Fi and Bluetooth daemons, unattended upgrades and two apt
timers (they're still installed, only switched off), and capped the journal at 30 MB. That gets the desktop up in
half a minute.

## 8. First start

- Start it with the wand away from the panel or in its holder, because every start measures the sensors' zero.
- The picture appears about six seconds after the button, and the list of apps after about half a minute.
- Then, on the device: Settings, Magnets, Calibrate (three strength taps and nine crosses), then Trace glass;
  Settings, Controls, Ball set-up; Settings, Panel for which way up. Brightness is the knob.
- The scale of the battery reading is `battery_times` in `~/.guyghtos`. Measure the cell with a meter and
  adjust it until Diagnostics agrees.

## Checks

`make check` in `Beagle/` builds and runs every check that needs no hardware (it runs on a Mac or a PC, where
Hubba drives a model of the PRUs). `make check-desk-apps` runs each Python app's own `--check`.

## Backing up the card

- `clone_card.sh copy | read FILE | write FILE` on a Mac with the card in a reader, the board shut down.
- `first-run/clone_card.py` copies a running board's card to a second card in the computer's reader and reads
  it back to compare. It was written for one card size and one machine, so read it before you use it.

## Not repeated on a second card

I did everything above once, by hand, over two weeks. What I never tried is the whole list in one sitting on a
fresh image, `guyghtphone.sh --go`, and any of it from Windows.
