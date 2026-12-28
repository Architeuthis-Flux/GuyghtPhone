# Guyght Phone: the user guide

A 135 x 160 LED panel, a magnet wand that is its pointer, a drum, a trackball, two chunky buttons and a knob,
and a small Linux computer behind it that draws a desktop on the LEDs: guyghtOS. It makes no calls. Everything
on it is ordinary files you can read and change, and it is meant to be changed.

The same pages are on the device: **Help** on the first list, and [START-HERE.md](../Beagle/START-HERE.md) in
the home folder.

## The controls

| Control | Everywhere | Notes |
|---|---|---|
| **The wand** | Hover: the pointer follows, with a glow under the tip. Touch the glass: a tap. | Settings, Magnets, "Hold to click" makes holding still a tap too. |
| **The drum** | Moves the mark through a list or a toolbar. | Its push is another A. |
| **The trackball** | Moves the pointer. Its press is a tap, and it drags. | In Paint it turns a colour wheel. |
| **A** | Yes: starts or taps what is marked. | |
| **B** | Back: out of a page, a folder, an app. | Every list also has a Back row at its top: a tap on it is the same. |
| **A and B together** | Half a second: the help page for what is on the screen. Five seconds: back to the first list, and the LEDs are set up again. | Not in Settings or on the Buttons page, which take A and B for themselves: their pages are in Help's list. |
| **The knob** | Brightness. Push it in to hide it. | |

![The wand's light on a dark screen: a small coloured spot follows the tip, leaves sparks where it moves fast, and turns white where the wand touches the glass](../media/screens/light.gif)

*The wand's light, simulated: the device's own tracking and light code, fed a made-up magnet. The gap between the
stick's tip and its light is how high it is held; tip on the light is a touch.*
| **The button** | Sleep and wake; held, off. | Below. |

- **The list** is what there is: Games, Apps and System are folders, the other words start at a tap.
- **In an app the top line is the way out:** tap it anywhere. A game that has the whole screen shows only an
  arrow in the top left corner.
- **With no app open, the top line is a menu:** Sleep now, the sleep and off times for this run, Desk mode,
  Help, Power off.
- **Put the wand back in its holder** when you are done, and start the panel with it there. In the holder it is
  no pointer. While the wand moves near the panel the trackball's steps do not count: its switches feel the
  magnet.
- Every app has its own page: [apps/](apps/).

## Power

| You do | It does |
|---|---|
| Hold the button a little over half a second, from off | Starts. About six seconds to the first picture, half a minute to the list. |
| Press the button while it runs | Sleeps: the panel goes dark, the computer stays up. |
| Press it again, or touch the wand, drum, ball, A or B, or pick it up | Wakes at once. (For its first three seconds asleep it ignores everything, so setting it down does not wake it.) |
| Hold the button two seconds | A click, a clean shutdown, power off. |
| Leave it alone | Sleeps after "Sleep after", then turns itself off after "Off after" (Settings, Desktop; "never" is a choice for both). |
| Plug it into a computer | It never turns itself off while a computer is on the socket. With Desk mode on it does not sleep then either. |
| Plug it into a charger | Charges. It can be used meanwhile. Plugging in does not start it. |

- **Nothing on the panel says "charging".** The battery mark on the top line is the cells' voltage: it creeps up
  as they fill. How long a full charge takes, and how long a charge lasts, had not been measured when this was
  written.
- **A bright full screen is more than the battery gives.** The cells sag and the computer restarts. Keep the
  level modest (Settings, Panel) and pictures mostly dark, as everything built in does.
- **When the battery is empty it simply goes off.** Nothing is lost: settings are written safely, Paint keeps
  the picture after every stroke.
- Sleeping by itself and turning itself off by itself were built and checked off the device, but had not yet
  been watched happening on it. If either misbehaves, set it to "never".

## When something is wrong

Work down this list; each step is stronger than the one before.

1. **The screen is dark.** Press the button once. It was probably asleep.
2. **Part of the picture is bars or blank.** Hold any one button five seconds: the LED chips are set up again
   where you are, with a click.
3. **An app is stuck, or you are lost.** Hold A and B together five seconds: out to the first list, LEDs set up
   again. This works even when the desktop itself has hung.
4. **The pointer is off.** Put the wand in its holder for half a minute: the sensors take a new zero by
   themselves, every minute while it rests there. By hand: Settings, Magnets, Re-zero (the first row), with the
   wand held far away. Still off: Calibrate on the same
   page (three strength taps, nine crosses), then Trace glass. Upside down after turning the device:
   Settings, Panel, Rotation or Auto rotate; the pointer follows the picture. (Auto rotate leaves the picture
   alone inside Sand and Motion, which are tilted on purpose.)
5. **The trackball goes the wrong way.** It follows the picture when the device is turned over. Wrong both
   ways up: Settings, Controls, Ball set-up: tap it and roll up, down, left and right as it asks.
6. **Restart it.** Settings, System, Reboot (it asks "Yes, then wand away": every start measures the sensors
   with no magnet near). About half a minute.
7. **Turn it off and on.** Hold the button two seconds; wait for the dark; hold it again to start.
8. **Nothing answers at all.** Hold the button eight seconds: the power chip cuts the power itself, as pulling a
   plug would. Then hold the button to start. (This is the chip's own feature and had not been tried on this
   unit yet.)
9. **Still nothing: the battery cutoff switch.** Inside the case, beside the two blue relays, is a small slide
   switch in the battery's lead to the computer board. Slide it off, wait ten seconds, slide it on. The board may
   start by itself as the battery comes back (its power chip is set to start at the first supply); if it does
   not, hold the button. **Nobody has tried the switch this way yet**, and which lead it sits in was not traced.
   Use it also before working inside: with the battery connected the board is live even with every cable out.
10. **It starts but the panel never lights.** Plug it into a computer and get in (next section):
    `cat /tmp/hubba-status` and `systemctl status hubba guyghtos` say what each half thinks.
    `echo "re-init panel" >> /run/hubba/say`, twice, sets the LED chips up from outside.
11. **A change to Hubba broke it.** Every build leaves the program it replaced beside it:
    `cd ~/GuyghtPhone/Beagle && ls hubba.before-*`, copy the newest good one over `hubba`, and
    `sudo systemctl restart hubba`.
12. **It does not start at all after a change to the system.** Put the card in a computer. On its first
    partition, in `extlinux/extlinux.conf`, add `systemd.mask=hubba.service` to the end of the default entry's
    `append` line. It then starts without Hubba and you can get in. (Written down from how the service is
    built; nobody has needed it yet.)

Things that are not faults: the date on the device is wrong (it has no clock battery and no network); steel
tools and other magnets near the panel confuse the pointer while they are near.

## Getting in

Plug the socket on the case into a computer. A little read-only drive called GUYGHT appears with a start page
on it, along with a network card and a serial port. Windows, Mac and Linux have the drivers built in.

    ssh GuyghtPhone@guyghtphone.local

The password is on the device's own start page and in `START-HERE.md`. Change it with `passwd` before the device
ever goes on a network you do not own: that account can `sudo`. If the name does not answer, use the number:
`192.168.7.2` from Windows, `192.168.6.2` from a Mac or Linux.

There is also a terminal on the panel itself (System, Terminal) with an on-screen keyboard, and a code editor
in the browser of the computer it is plugged into, at `https://guyghtphone.local:3000`.

## Making it do more

Start with [developing.md](developing.md). The short version:

- **A tool** is a folder in `~/tools` with a five-line manifest, modelled on the Light SDK on purpose:
  `python3 desk/tools.py new you.name.thing "Thing"` makes a working two-screen one.
- **An app** is one Python file in `desk/` and a two-line starter beside a 16 x 16 picture in `desk/apps/`.
- **Its help page** is one more small file in `desk/help/`.
- **Every app checks itself:** `python3 desk/NAME.py --check`.
- **The haptics** are one line: `echo "click tap" >> /run/hubba/say`.

## Where things are

| | |
|---|---|
| `~/tools/` | your tools |
| `~/.guyghtos` | the desktop's settings, `name=value` lines; the Settings app writes the same file |
| `~/GuyghtPhone/Beagle/desk/` | guyghtOS: the desktop, one file an app, `apps/`, `help/` |
| `~/GuyghtPhone/Beagle/` | Hubba, the program that drives the LEDs and tracks the wand |
| `~/GuyghtPhone/docs/` | these pages |
| `/run/hubba/` | what Hubba knows, as files |
| `/tmp/hubba-status` | Hubba's report on itself, every second |
