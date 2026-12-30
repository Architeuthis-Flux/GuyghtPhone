# Guyght Phone: start here

This is a 135 × 160 LED panel, a magnet wand for a pointer, and a small Linux computer behind it
(a PocketBeagle 2, Debian 13) that draws a desktop called guyghtOS on the LEDs. Everything on it
is ordinary files you can read and change, and I built it to be changed.

## Using it

- **The wand** is the pointer. Hover and the pointer follows, with a glow under the tip, and
  touching the glass is a tap. (Settings → Magnets → Hold to click makes holding it still a tap
  too. It comes switched off.)
- **The list** is the whole desktop. Games, Apps and System are folders, and the rest start at
  a tap.
- **In an app, the top line is the way out,** and you can tap it anywhere. Its corners are easy
  to hit.
- **The two buttons, the drum and the trackball** do the wand's work without the wand. The drum
  moves a mark and the ball moves the pointer, A taps what's marked (or what the pointer is on),
  and B goes back. [TOOLS.md](TOOLS.md#what-the-controls-do-everywhere) has the whole table. It
  names an OK, a Back and a Next button too. This one has no such buttons, and A and B do their
  work. If the trackball moves the pointer the wrong way, Settings, Controls,
  **Ball set-up** learns its directions when you tap it and roll up, down, left and right as it
  asks.
- **Help** is on the first list, with a page for every app and game. **In an app, press A and B
  together for half a second and let go,** and that app's page opens over it. B (or the top line)
  goes back to the app. (This doesn't work in Settings or on the Buttons page, which take A and B
  for themselves.)
- **Hold A and B together for five seconds** if anything looks wrong. It drops back to the first
  list and sets the LED chips up again.
- **Hold any one button for five seconds** if part of the picture is bars or blank. It sets the
  LED chips up again where you are (you hear a click). It also does that whenever what's showing
  changes (an app begun or left, a folder).
- **Settings** has everything else: brightness and which way up the picture is (Panel: Rotation,
  and Auto rotate, which follows how you hold it), the look and how long it waits before it
  dreams or turns itself off (Desktop: there's a Mac OS 9 skin too), the wand (Magnets), the
  wand's light (LEDs), Reboot, Power off and About (System).
- **Put the wand back in its holder** when you're done, and start the panel with it there.
  The edge of the picture beside the holder bulges as it goes in and as it comes out. While
  it's in the holder it doesn't act as a pointer, and the pointer goes back to where the wand
  last rested. While the wand is moving near the panel the trackball's steps don't count (its
  switches feel the wand's magnet), and that lasts a second or two after.
  The sensors feel the wand a little even in its holder. Settings → Magnets → Probe holder
  teaches the panel what that feels like (do what the row says: wand far away, then into the
  holder), so the pointer is right in the middle of the screen straight out of the holder.
  While it rests there the panel takes a new zero by itself, twenty seconds after you put it
  back and every minute after. If the pointer is ever off in the middle, use
  Settings → Magnets → Re-zero with the wand held far away. Forget holder, on the same page,
  undoes the teaching.

## On, off and charging

- **The button starts it.** Hold it a little over half a second. It takes about six seconds to
  the first picture and half a minute to the list.
- **While it runs, a press of the button puts it to sleep.** The panel goes dark and the computer
  stays up. Another press wakes it at once, and so do the wand, the drum, the ball, A or B, and
  picking it up.
- **Hold the button two seconds to turn it off** (a click says the hold was taken). It shuts down
  properly and the power goes off. Settings → System → Power off does the same, and so does the
  top line's menu. At the list, tap the top line, then Power off, then Power off now.
- **Left alone** it sleeps (Settings → Desktop → Sleep after) and later turns itself off (Off
  after; "never" is a choice for both). It never turns itself off while a computer is plugged in,
  and with Desk mode on it doesn't sleep then either. The top line's menu has the same three for
  this run only, and Sleep now.
- **If nothing answers,** hold A and B together five seconds (back to the list, the LEDs set up
  again). If that does nothing, hold the button eight seconds and the power chip cuts the power
  itself, the way pulling a plug would (I haven't tried this one yet). The last resort is the
  small slide switch inside the case beside the two blue relays, which takes the battery off the
  computer board. Switch it off, wait ten seconds, switch it on. The board may start by itself as
  the battery comes back (its power chip starts at the first supply). If it doesn't, hold the
  button. I haven't tried the switch this way yet.
- **The one socket** charges it, from a charger or a computer, and is the way in for a computer
  (below). You can use it while it charges. Nothing on the panel says that it's charging. The
  battery mark on the top line is the cells' voltage, so it creeps up as they fill. Plugging it
  in doesn't start it.
- **When the battery is empty it goes off.** You don't lose anything by that, because the
  settings are written safely. Charge it a while, then hold the button.

## Getting in

Plug the socket on the case into a computer and three things show up. There's a little read-only
drive called GUYGHT, with a page on it, `START HERE.html`, that says all of this with links to
click. There's also a network card and a serial port. Windows, a Mac and Linux all have what it
needs built in (the first time, Windows takes up to a minute to set the card up, and lists one
unknown device called "CDC ECM" beside it, which is the half meant for a Mac).

    ssh GuyghtPhone@guyghtphone.local        the password is the one the rename script set

If the name doesn't answer, use the number, which is `192.168.7.2` from Windows and `192.168.6.2`
from a Mac or Linux. The board's own USB-C socket, inside, does the same (`192.168.8.2` and
`192.168.9.2`).

Change the password with `passwd` if the panel ever goes on a network you don't own, because
that account can `sudo`. There's also a terminal on the panel itself (System → Terminal), with an
on-screen keyboard at the bottom right corner's tab, and a code editor in a browser on the
computer it's plugged into, at `https://guyghtphone.local:3000` (the browser warns about the
certificate, which is the board's own, and it asks for no password, so the same care applies).

## Making something for it

The Tools list is yours. A tool is a folder in `~/tools` with a five-line `lighttool.toml`, and
I modelled it on the Light SDK on purpose.

    cd ~/GuyghtPhone/Beagle
    python3 desk/tools.py new you.name.thing "Thing"     # a working two-screen tool in ~/tools
    python3 desk/tools.py install tools-examples/phone.guyght.level

[TOOLS.md](TOOLS.md) is the guide. It covers the manifest, the Python kit (`lightsdk`: screens,
view models, a kept store, the wand, the motion sensor, the clicker), how to be any X program
instead, what every control should do, and the files the panel keeps for you to read.

## Where things are

| | |
|---|---|
| `~/tools/` | your tools |
| `~/.guyghtos` | the desktop's settings, `name=value` lines (`desk/set NAME VALUE` writes one; the Settings app writes the same file) |
| `~/GuyghtPhone/Beagle/desk/` | guyghtOS: `deskd.py` (the desktop itself), `listapp.py` (what every list is made of), one file an app, `apps/` (what the list shows: a starter and a picture each) |
| `~/GuyghtPhone/Beagle/desk/README.md` | how the desktop works, in full |
| `~/GuyghtPhone/Beagle/` | Hubba, the C++ program that drives the LEDs from the board's two PRUs and tracks the wand with sixteen magnetometers (`hubba.cpp`, `fit.cpp`, `README.md`) |
| `~/GuyghtPhone/Beagle/wiring.html` | what is on every pin of the board's two headers, drawn from the program's own pin tables: its third drawing from the face with the sockets, its fourth mirrored, from the processor's face; `controls-wiring.html` and `tmag-wiring.html` have the solder pads |
| `/run/hubba/` | what Hubba knows, as files (TOOLS.md lists them) |
| `/tmp/hubba-status` | Hubba's report on itself, every second |

## Changing the system itself

- **An app or the desktop** (Python): edit the file in `desk/`. An app runs its new code the next
  time it starts. For `deskd.py` itself, run `sudo systemctl restart guyghtos`.
- **A new built-in app** is a starter `desk/apps/NAME` (a two-line shell script) and a 16 × 16
  `desk/apps/NAME.xpm` beside it. With those two it's in the list under Apps. `desk/motion.py` and
  `desk/apps/motion` are the newest pair to copy from.
- **Hubba** (C++): `cd ~/GuyghtPhone/Beagle && make hubba` (eight minutes on the board), then
  `sudo systemctl restart hubba` with the wand in its holder or away, because each start measures
  the sensors' zero. `make check` runs every check there is, on any computer with a C++ compiler,
  and nothing in it needs the panel.
- **What the board came with and doesn't need** (Docker, a web server, Cockpit, the Wi-Fi and
  Bluetooth daemons, unattended upgrades) is switched off and still installed, so `sudo systemctl enable
  --now docker` brings one back. With the Wi-Fi off it has no way to set its clock, so the date it
  shows is wrong, and that's all right.
- **The USB side** (what a computer sees when it's plugged in) is `guyght-usb-gadgets`, beside
  this file. `sudo sh guyght-usb.sh --go` installs it again after a change, and makes the
  little drive again from the folder `usb-drive/`. `cross.sh` builds Hubba on a Mac in seconds.
- **Every app checks itself** with `python3 desk/NAME.py --check`, or all of them with
  `make check-desk-apps`.

## Care

- **Brightness and the battery.** Settings → Panel has the level. A whole bright panel draws more
  than the battery's supply gives, and the board then restarts, so keep pictures mostly dark, the
  way everything built in does.
- **Magnets.** The wand is tracked by its magnet. Other magnets and steel tools near the panel
  confuse it for as long as they're near.
- **If the pointer is off,** use Settings → Magnets → Re-zero (lift the wand away first), and
  Calibrate for the full twelve-tap alignment.
- **If the panel is dark,** press the button once (it may only be asleep). If it's still dark,
  `ssh` in and look at `/tmp/hubba-status` and `systemctl status hubba guyghtos`.
