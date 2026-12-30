# The desktop on the panel

guyghtOS, the desktop of the Guyght Phone (JumperlOS until 2026-12-18): a small Linux desktop on the Hubba panel, run by the PocketBeagle 2. A
135 × 160 screen (the panel on its side) with a pointer, windows, and apps for Hubba's
patterns, Testolomew, a terminal and diagnostics. It has two looks: one after Mac OS 9, one
after the Light Phone. The pointer and keys come from the magnet probe and an on-screen
keyboard, from the drum, buttons and trackball (see [The controls](#the-controls)), from a
USB keyboard and mouse, or from the Mac over the USB cable. It comes up by
itself when the board starts: the Jumperless mark's zoom over the start's log from 5 seconds into
Linux's start, the desktop at 25.

Built and first run on 2026-12-11; the probe, the keyboard, the Light skin, diagnostics and
the start-up pictures that night. [What is checked](#what-is-checked) says what has been
tried and what has not. **No magnet sensor was wired when the probe's part was written.**

## Using it

**From the Mac, over the USB cable** (the same serial port `knob.py` uses; close the serial
monitor first):

```
python3 tools/desk.py
```

A page opens in the browser with the panel's picture. Click the picture, and the mouse and
the keys go to the panel. Ctrl-C in the terminal stops it and frees the port.

- `python3 tools/desk.py --grab out.png` saves what the panel shows.
- `python3 tools/desk.py --send "m 60 80;b 1 1;b 1 0"` sends events by hand (move to 60, 80;
  left button down; up). `k Return 1;k Return 0` is a key.
- `python3 tools/desk.py --line "desk off"` hands the panel to Hubba's patterns, `"desk on"`
  brings the desktop back.

**With a USB keyboard and mouse** on the board's host port: see [USB host](#usb-host).

**With the magnet probe:** see [The magnet probe](#the-magnet-probe).

**On the desktop (the Mac skin):**

- The menus take a click on the name, then a click on the item.
- The Jumperless menu (top left) starts Hubba, Testolomew, the terminal, Diagnostics, Files,
  Settings, a clock and eyes.
- **Special → Settings** is the Settings app; **Special → Go Light** changes to the Light
  skin (the desktop begins again, some five seconds). What starts with the desktop is in
  Settings.
- The icons, in three columns evenly spaced across the screen, or in four once there are more
  than fifteen apps (2026-12-26: with four new games there were twenty, and Kevin: "the mac
  icons' text is cut off now"), rows from the top, the toys first. A name too long for its
  column is in the smaller 4 x 6 letters, and in four columns `diagnostics` and `testolomew`
  are "diag" and "testolo" (`deskd.py`: `SHORT`), so that each is whole and clear of its
  neighbours. They start the same things: a click chooses one, a
  click on the chosen one starts it (a double click, or two taps of the probe however far
  apart).
  **Over twenty apps (twenty-two on 2026-12-29, and the names were cut again) the desktop has the list's
  folders:** Games, Apps and System as folder icons, then the apps that stand on the first list (Tools,
  Settings, Help). Two taps on a folder put its apps in place of the desktop's icons, with a way back first.
  No view has more than twelve icons, so every name is whole (`probe.py`, `mac_icons`; `deskd.py`,
  `open_folder`). Checked on the Mac by its own check only: not yet seen on an X screen.
- Only the left button is a click on the desktop's own things (the icons, the keyboard, the
  Light skin's list and line): the wheel is not.
- Windows drag by their title bar; the box at its left closes one.
- The little keyboard in the bottom right corner shows the
  [on-screen keyboard](#the-on-screen-keyboard) and puts it away.

**On the desktop (the Light skin):** see [The Light skin](#the-light-skin).

## The apps

| App | What it does | Leaving it |
|---|---|---|
| **Paint** | a drawing app on the whole screen ([paint.py](paint.py)): a black canvas, a touch draws. **A column of five folders stands at its left all the time** (since 2026-12-13, 22:30; Kevin: "they should be like folders on the left, where you hover over brush and it shows the brushes, feel should show those options, color (on the left)"): the tool, the colour, the brush's size and mirrors, the feel, the menu, each showing what is chosen now. The pointer held on one for an eighth of a second opens **its panel** beside it: its tiles, 20 pixels or more each way, and a top line that **names the tile the pointer is on**. A tap on a tile chooses it and the panel goes (the Feel's stays: its four are set one after another); the pointer off the folder and its panel for 0.4 s closes it, as does a touch on the canvas, a key, or the wand that opened it gone for a second and a half (a lifted wand leaves the pointer where it was). The column gives way to a stroke as the bar does, and the canvas has the twelve pixels the colours' column had on the right. In the Colours panel, "any colour" is **the picker** ([picker.py](picker.py)), the one every app has: a field of every hue from pale to dark, eighteen colours ready made, the old and the new colour side by side, OK and Cancel (`picker.pick(colour)` from Python, `python3 picker.py RRGGBB` from anything else; Settings uses it for the desktop's colour). **The soft brush**, the first tool, lays colour over what is there as much as its opacity says, soft at its edge, and what it is like follows the probe: its **opacity the height** over the glass (nothing from 15 mm up, all of it on the glass: it draws as the wand comes down, with no touch), its **width the speed** (fast: thin), its **hardness the lean** of the wand (upright: hard). Which follows which, or nothing, and the height it begins at (8, 15, 25 or 40 mm), is the **Feel** folder (kept), and choosing there takes the soft brush, the only tool with a feel. "Fast" is 200 pixels a second and "all the way over" 30 degrees, by Kevin's wand in use (half its readings under 35 pixels a second and 10 degrees, nine in ten under 131 and 18): at 400 and 50, as they were until 2026-12-13 22:30, width and hardness hardly moved whatever they followed ("the feel settings dont do anything"). It lays nothing while the wand is over the bar, the column or an open panel, and they stay. A mouse draws with it while pressed. The bar on top has the way out, the tool, the colour, the brush, undo and the menu; each opens a screen of large tiles and acts on a tap. Sixteen tools (rainbow pen, pen, spray, eraser, line, box, oval, fill, filled box and oval, dropper, five stamps), fifteen colours and a field of all the others, brush sizes 1 to 12, mirrors (left-right, up-down, four ways, a kaleidoscope of twelve), sixteen undos, clear, a replay of how the picture was drawn, and a gallery (`~/Pictures/hubba/`: save, open, delete with a second tap). The picture is written to the card after every stroke and is there again at the next start, however Paint ended. The drum is the brush's size, F1 and F2 (A and B) undo and redo, F3 (Next) the colours, Return (OK) the tools; a shake of the tilt sensor clears (undo brings it back). **The trackball chooses the colour, on a colour wheel** (2026-12-26; Kevin: "let the trackball in paint choose the color on a color wheel"): while the canvas shows with no folder open, the ball is not the pointer there. Rolled left and right the colour goes round the hues (3 degrees a step, a flick half way round); up, out to the rim, the hue at its strongest; down, in to the middle, which is white. The ball's press gives the wheel a dim middle in place of the white one, and the next press the white one again. The wheel shows while the ball is rolled and a second after, small, in the corner of the canvas furthest from the pointer: dots round the hues, a white box where the colour is, a chip of it. The first step only brings it up; the next stroke has the colour. (`deskd.py` gives the ball to a window that carries `_HUBBA_BALL_KEYS` as the keys KP_Left, KP_Right, KP_Up and KP_Down, and its press as KP_Begin. Hubba passes on no step of the ball while a magnet moves, so the colour turns with the wand held still or away. **Tried on a second X screen with those keys; not with the ball.**) Hold-to-click is off over its canvas. **Tried on a second X screen and, once, on the panel with a pretend pointer; not with the real probe** | the arrow in its corner or Escape: back a screen, and from the canvas out |
| **Sand** | a falling-sand toy on the whole screen ([../sand/](../sand/): `sand.h` the world and what each thing does, `screen.h` what shows, `sand.cpp` the app; C++, built on the board with `make -C sand`). A touch pours what is chosen, **over whatever is there** (since 2026-12-13, 22:30: rock over sand, water over a wall of wood; only the screen's own edge is not drawn over. A source's pour still needs room). **Thirteen things**, down the left edge: **sand** (in the rainbow, so the piles are striped), **water** (flows and levels), **oil** (floats on water; burns), **lava** (lights what burns, turns to rock at water, makes glass of sand, cools to rock), **acid** (eats sand, rock, plant, ice, wood, gunpowder and wire; glass holds it), **gunpowder** (falls as sand does; set off, it throws what is loose, breaks rock and runs along a trail of itself), **gas** (rises, collects under a roof, burns), **fire**, **ice**, **plant** (drinks water and grows twigs; burns), **wood** (burns slowly where it is: a line of it is a fuse, a second a cell), **rock**, **glass**. **Eight more things** (2026-12-26; Kevin: "make a bunch more materials in the sand game that iteract in interesting ways"), on the left column's second page: **seed** (beside water it becomes a plant; burns; acid eats it), **bug** (walks, climbs a step, turns at a wall; eats plant and leaves seeds and more bugs; burns; sets off a sensor), **mercury** (the heaviest liquid: sand floats on it; it carries a wire's pulse, so a pool of it joins two wires until it is tipped away), **nitro** (a liquid that goes off at a flame, a blast or a heater, or when it lands after a fall of twelve cells: poured from high up, tipped over, shaken), **soda** (turns acid to water and steam; smothers flames and embers), **clay** (fire, lava or a heater bake it to **brick**, which no blast and no acid breaks; acid eats clay), **wax** (heat melts it to oil, and a cooler sets oil to wax; round a wick of wood it is a candle), **rocket** (lit, it flies up trailing flame and bursts into sand of one colour, lighting its neighbours: a stack of them goes one after another). **Twelve machines**, down the right edge, each of which stays where it is put and does one thing: **wire** (carries a pulse a cell a step, however thick it is drawn), **battery** (a pulse into the wire that touches it, once a second), **sensor** (a pulse when something loose, a gas or a flame touches it), **igniter** (fire round it at a pulse), **gate** (a wall; a pulse opens all of it, the next shuts it; open, things fall through), **mesh** (liquids and gases through, sand not), **belts** to the right and to the left (carry what lies on them), **fan** (holds up what is over it), **pump** (a pipe of it lifts liquid from the pool at its foot to its top), **heater** (boils water, melts ice), **cooler** (steam to water, water to ice, lava to rock, fire out); and the **eraser**. So: a hopper over a gate on a battery; a sensor that fires a charge; a pump, a tray and a mesh; water boiled below and rained down above. Everything there is to choose is an icon, 12 by 11 pixels each: the machines, the eraser and the bar on the screen all the time, **the left column one of its two pages at a time** (since 2026-12-26: a column has thirteen rows and there are twenty-one things. Until then everything stayed on the screen, which Kevin asked for on 2026-12-13; whether a page is right is his to say). The icon the pointer is on has its name beside it (a wand held over the glass is the pointer, so the name is there before the touch). Along the top, 15 pixels an icon (17 until 2026-12-26): the brush (small, mid, big or **source**), how fast a source pours (one to three arrowheads; a touch: the next), **more** (drawn as what is chosen, with a dot a page under it: a touch turns the left column's page), a shake, and the bin, which clears with a rainbow line. With the source brush a touch plants a **source**, which pours its thing by itself from then on: a drip, a flow or a gush. A source of the eraser is a drain. A source is of what pours, rises or burns (sand, water, oil, lava, acid, gunpowder, gas, fire); of what stays (ice, plant, wood, rock, glass, every machine) there is none, and with the source brush those are drawn, by the brush as it last was. **What answers a wire's pulse:** the igniter (fire round it) and the gate (it turns: open, shut); the battery and the sensor make pulses, the wire carries them; belts, fan, pump, heater and cooler run all the time. Twelve at the most; the eraser's brush takes one away, clearing all. The drum's mark goes over the icons of both pages, the page it is on coming up, and its push takes the one it is on; it goes past the bin, so the drum never clears (Kevin, 2026-12-26: "in sand, don't make the drum button clear"). Next is the next thing; A or OK clears; B shakes. With the tilt sensor, down is where the panel's low side is, and the steeper the tilt the faster things fall; nothing falls only within 2 degrees of flat (it was 15; Kevin, 2026-12-26: "make the deadzone in the sand game basically nothign and use finer steps with the accelerometer and use the gyro to twist and stuff"). A shake throws everything up, and a twist of the panel stirs what is loose the other way round, as if it stayed behind (the gyro). The numbers are in `sand.h` under "the tilt sensor": **none has been tried in the hand**, and which way the stir goes on the panel has not been seen (`SWIRL`, negative if it is the wrong way). A little sand pours by itself at the start; nothing is kept. The light: dim colours for what can fill the screen (each with one colour at 120 of 255 or more: under that the LEDs show nothing), the machines woven (every other cell dark), never more than 1500 bright cells, the worst picture 22 % of a white screen's light by the panel's gamma (the Mac skin's own desktop colour is 27 %), a played-with one 2 to 4 %. The first Sand, of sand alone ([sand.py](sand.py)), is what starts if the program is not built | the arrow in its corner, Escape or q |
| **Circuit** | a circuit simulator on the whole screen, after Paul Falstad's ([falstad.com/circuit](https://www.falstad.com/circuit/)), **reading and writing his files, the older lines of words both ways and his newer XML in** (Kevin, 2026-12-25: "a version of falstad ... We should be able to export them in a format we can use on a browser. Use the general ui of Sand and paint"). [../circuit/](../circuit/): `circuit.h` the circuit, the sum that is solved and the file; `parts.h`, `chips.h` the parts; `xml.h` his XML read; `screen.h` the app; `circuit.cpp` its window; C++, built on the board with `make -C circuit` (seven minutes: the compiler takes 170 MB). [../kit.h](../kit.h) is what it shares with Semi: the picture, the light's governor (any picture over a quarter of a white screen is dimmed to it), a screen of tiles, a list, a value's editor; [../kitx.h](../kitx.h) puts either on the X screen. **The circuit**: wires in their voltage's colour (grey at ground, green over it, red under), yellow dots that run with the current, each part's value beside it from three eighths of his size up; the part the pointer is on is cyan and **the bottom line tells it** ("R 1k 5V 5mA"); a post joined to nothing has a red dot. **The column**, Sand's, down the left: the hand (a touch on a switch or a logic input throws it, on any other part opens its values; a drag slides the picture), the mover (a part's end, or all of it), ten parts, the part last taken from the screen of parts, the remover; the name of the icon the pointer is on stands beside it. **A part is drawn as in his**: press where one end goes, drag, let go where the other goes; both go to the grid. A part of one post (a ground, a rail, a chip) is also put by a tap. **The bar**: run or stop, back to time zero, all the parts (tiles, Paint's: 60 kinds on three pages, each drawn as it is), the view (current dots, voltage colours, values, small grid, box resistors, fit, zoom, his simulation speed, dot speed, time step, the volts that are full colour: the first four are the file's own flags), the scopes, the menu (Examples, Open, Save, New, Undo, Redo, Fit, About). **A part's values** are a list (a resistor: its resistance; a source: its wave of seven, voltage, frequency, offset, phase, duty; a diode: its model of his thirteen), each set in the editor: "-" and "+" the next of 1, 2, 5, "/10" and "x10", the drum the same; and "Flip end for end", "Scope it", "Remove it". **Scopes** stand along the bottom, a part's voltage (green) and current (yellow) against time, each to its own scale, up to four side by side; they are his files' `o` lines, read and written. **What it works out**: wires, resistors, capacitors, coils, grounds, sources of two ends and of one (DC, AC, square, triangle, sawtooth, pulse, noise; the clock; the slider's rail), current sources, switches of one way and two, the potentiometer, diodes, zeners, LEDs, NPN and PNP transistors, MOSFETs and JFETs of both kinds, the op-amp, the voltage-thrown switches, the transformer, the lamp, the spark gap, the memristor, logic inputs and outputs, the inverter, AND, NAND, OR, NOR, XOR, XNOR, the Schmitt triggers, D, JK and T flip-flops, the counter, the 555, the sweep, the AM and FM sources, the antenna, the ammeter, the voltmeter, the output, labeled nodes, test points, text, boxes and lines: **54 of his 170 or so kinds**. A part of any other kind in a file of his is kept as its line came, shown as a dashed link with a "?" and told by his name for it on the bottom line ("relay: not here yet"), is no part of the sum, and is written back untouched, as are his sliders' and hints' lines and his models'. **41 examples** in eight folders, as his menu has them (Basics, AC circuits, Diodes, Transistors, MOSFETs, Op-amps, Logic, 555 timer): mine, in his format, in [../circuit/examples/](../circuit/examples/), a folder a kind and a file a circuit, so one of his own dropped there is in the list. **Kept**: every change is written to `~/Circuits/.circuit-now.txt` and is there at the next start; "Save" puts `circuit-0001.txt` beside it, and **`circuit-0001.html`, a page that opens that circuit in his simulator in a browser** (his `?cct=` link; or his File, Open File, with the `.txt`). **The other way:** the page that is up at falstad.com now saves XML (`<cir ...>`), not the lines of words; a file of that kind put in `~/Circuits` (as `NAME.xml` or `.txt`) is in "Open" and is read ([../circuit/xml.h](../circuit/xml.h)): the 60 kinds this program has, his scopes, sliders' and models' lines; a part of any other kind in it is shown and told by name, and is NOT in what is saved from here afterwards (the lines of words have no word for it that is known here; it is written as a `?` line, which his reader passes over). Sixteen undos. F1 and F2 (A, B) undo and redo, F3 (Next) the next tool, Return or space run and stop, the drum the zoom. The first time it starts with the astable (it moves by itself). **Tried: on the Mac by its check, on the board by the same check and on an unseen X screen (xdotool, the pointer swept fifty times a second, the app on the desktop's two cores: 30 pictures a second, 2 ms of a core's 33 for the astable); ten of the examples opened in his own page in a headless Chrome, where each ran as it does here; a sheet of all 60 kinds sent to his page and what it exported read back here, each kind as sent. Not with the wand, not on the LEDs.** **His own examples are in it** (Kevin, 2026-12-25, of his source and examples: "yes download them"): Examples, "Falstad's own", 243 of the 366 of his menu under his menu's names, his files as they are and his licence (GPL 2) beside them, each held to what his page reads ([../circuit/his-page/README.md](../circuit/his-page/README.md)); the other 123 want parts that are not here, or do not come out as in his page, and are left out by name ([../circuit/his-page/left-out.txt](../circuit/his-page/left-out.txt)). | the arrow in its corner or Escape: back a screen, and from the circuit out |
| **Semi** | a semiconductor and electrodynamics simulator on the whole screen, after Brandon Li's SemiSim ([brandonli.net/semisim](https://brandonli.net/semisim/), GPL-3; none of his code at first, and since 2026-12-25 its probes and views follow his code and his example files are in it: a work under his licence), **reading and writing his web version's `.semisim` files** ([../semi/](../semi/): `semi.h` the world, its step, the sum for the potential and the file; `examples.h` the examples, made by code; `screen.h` the app; `semi.cpp` its window; C++ on [../kit.h](../kit.h), built on the board with `make -C semi semi`; written by a helper to a brief, tried by me). A grid of 128 by 128 cells of a tenth of a micron (256 when a file of his needs it: his size), each a material; **what is worked out is his scheme as his published source has it**: Maxwell's equations in the plane (Ex, Ey, Hz) stepped with two gases of carriers, electrons and holes, that drift and diffuse, recombine and are made, with work functions and band gaps at the joins; a metal is the same two gases, dense. So a wire carries current, a capacitor charges, a coil holds it back, a PN junction rectifies, a transistor is switched by its gate or base, and light comes from an LED's junction. **The materials stand down the two columns as Sand's things do**, a letter or two each in its colour, the name of the one the pointer is on beside it: voltage source, switch, metal and its four kinds, intrinsic, P and N, each heavy and light, dielectric, ferromagnet, the two static charges, decoration, and the eraser; under them on the right the hand, draw, line, fill and replace. **The bar**: run or pause, the tools (tiles: the hand, which throws a switch and opens a source's strength; draw, replace, line, fill, eraser, select and move, the probes of voltage and of current, ground, remove a probe, text, pick), the brush, the scalar view (18 of his 19: fields, charge, current, potential, energy, the carriers, heat, the chemical potentials, recombination, light; entropy is not here and says so), the vector view (his seven, as arrows or lines), the menu (Examples, Open, Save, New, Fields to zero, Come to rest, the boundary, step size, steps a frame, brightnesses, colours, the grid's size, the description, About). Probes show their reading beside them; three lines at the foot give the time, the steps a second and what is under the pointer. **21 examples under his names** (Circuit, Resistor, RC Circuit, Electric Dipole, Ohm's Law, LC Circuit, Maze, Galvani Potential, Bridge Rectifier, Electrostatic Shielding, Inductor, Transformer, PN Junction Diode, both BJTs, both N-MOSFETs, N-JFET, Schottky Diode, Light-Emitting Diode, PN Junctions): made here, since his files were not fetched, each kept as a file already at rest ([../semi/examples/](../semi/examples/), `make -C semi examples` on the Mac) so it comes up settled; his thermoelectric cooler (no heat is carried here), ring oscillator and DRAM cell (too large for 104 cells) are left out. **Kept**: the design is written to `~/Semis/.semi-now.semisim` three seconds after the last touch (by a child, so the picture never waits) and on leaving, and is there at the next start; "Save" puts `semi-0001.semisim` beside it: **a file his page opens** (its Open file button). **On the board it is slow next to his page**: a step of a diode's world is 6.5 ms, of a MOSFET's 10.8 ms (the Mac's M3: 0.07 and 0.12), so 60 to 110 steps a second where his page does 600; pictures 6 to 20 a second; Escape takes a second or two (the design is written first). **Tried: on the Mac by its check; on the board built, its bench run, and on an unseen X screen with the desktop's two cores (xdotool: the menu, an example, a view, a stroke painted, the design kept, left by Escape), the LED driver's ring not once run dry in 75 s of it; two of its files opened and running in his own page in a headless Chrome, probes, description and views with them. Not with the wand, not on the LEDs.** **His own 24 example files are in it** (the same word of Kevin's): Examples, after this program's 21, each "his: ...", as his page serves them, his licence (GPL 3) beside them; they are worlds of 256, so a step of one is two to three times one of this program's own examples'. **The probes and the views read as his do**, from his page's own code: a voltage probe reads the carriers' level (what a voltmeter would: 0 across a junction at rest), a current probe has no sign, every view has his factor and his law of brightness, and heat and entropy are here ([../semi/his-page/README.md](../semi/his-page/README.md)). | the arrow in its corner or Escape: back a screen, and from the world out |
| **Tools** | programs from elsewhere, as a list ([tools.py](tools.py); [../TOOLS.md](../TOOLS.md) is the guide, written for the panel's owner). A tool is a folder in `~/tools` with a `lighttool.toml`, the Light SDK's one file of a tool's facts (`id`, `label`, `versionCode`, `versionName`) plus `exec`, the command to run: dropped there, it is in the list. A tap starts it; "Manage" removes one. From a shell, `tools.py new`, `install` (a folder or a git URL), `list`, `check`, `run`, `remove`. [lightsdk.py](lightsdk.py) is the SDK's shape in Python for tools that are lists: `@initial_screen`, `LightScreen.content()`, `navigate_to` and `go_back` with a result, `LightViewModel`, and `light` (`data_store`, `files_dir`, `probe()`, `tilt()`). Two are there to begin with: Hello (the template) and htop (a program that existed, as five lines) |
| **Bricks** | a brick-breaker on the whole screen ([bricks.py](bricks.py)). The paddle is under the pointer, hovering is enough; the drum moves it 6 pixels a click, A and B (F1, F2) or the arrow keys left and right. A touch, OK or space launches the ball, which also goes by itself after three seconds. Three balls, five layouts in turn, each level 8 % faster; where the ball meets the paddle says how it leaves. At the most a fifth of the screen lit. **For two** (2026-12-26; Kevin: "make bricks optionally 2 player (one with wand and the other with the drum"): one ball, one against the other. The wand has the bottom paddle; the drum has a paddle at the top, 8 pixels a click, and the pointer stays the wand's meanwhile (the window's `_HUBBA_BOTH_HANDS`: else the drum takes the pointer from the wand, `deskd.py`). The bricks are a band between the two, the top is no wall, a ball past a paddle costs that player a ball, and the end says "WAND WINS" or "DRUM WINS". **Since 2026-12-28 (Kevin, after playing it: "whoever starts basically wins, the drum is harder so maybe we make the default mode that the drum always starts, the bricks aren't just a line in th middle but more of an hourglass with only 1 layer in the center"; and "we need options for bricks that makes it into pong"): with two the drum's player serves every ball; the bricks between are an hourglass on its side (`HOURGLASS`: five layers at the walls, one in the middle, 33 bricks, 14 % of the screen lit at the most); and the drum steps through four games, a click a game, "1P", "2P", "VS" and "CPU": the last two are a rally, the field for two with no brick in it, to seven points, the ball 4 % faster at every paddle, "VS" the wand against the drum and "CPU" the wand against a paddle that plays by itself (0.8 of the serve's speed sideways at the most: four simulated games against a player always under the ball went 7-2, 7-6, 7-0, 7-1, rallies of 6 to 34 paddles). `BRICKS_MODE=VS` or `CPU` starts in one.** How many play is said with the drum before a game's first ball has gone and once a game is over ("1P", "2P" in the top row; `BRICKS_PLAYERS=2` starts so). **The clicker** ticks when the ball leaves a paddle, thumps three times for a ball lost, and plays five short ones for a level cleared; nothing for a brick. **Two players ran on a second X screen with keys for the drum; nobody has played it, and no click has been felt** | the arrow in its corner, Escape or Back |
| **Swarm** | a fixed shooter on the whole screen ([swarm.py](swarm.py); 2026-12-26, with the three below: Kevin asked for more games, with haptics. Each is its own game in its genre). A formation of attackers at the top, the ship under the pointer near the bottom, firing by itself. Attackers peel off and dive at where the ship was, each of three kinds on its own run (a weave, a figure of eight, a late turn), and may drop a bomb. Three ships; a wave cleared brings another of five formations, sooner and faster. The drum moves the ship too. The clicker: a tap for a diver shot, two thumps for the ship hit, three short ones at a wave's end | the arrow in its corner, Escape or Back |
| **Crawl** | a shooter on the whole screen ([crawl.py](crawl.py)). A chain of twelve links winds down a field of stones, a row at a time; a shot turns a link to stone and makes two crawlers of the chain. The shooter is under the pointer in the six bottom rows and fires by itself. Its own twist is the **snare**: now and then a red ring blinks round where the shooter stands and then shuts, so nobody stands still. Three lives. The clicker: a short click for a link shot, two ticks when a crawler comes down a row near the shooter, a long one when a life goes | the arrow in its corner, Escape or Back |
| **Fence** | balls loose in a field, to be fenced in ([fence.py](fence.py)). A touch (or OK, A, the drum's push) starts a fence at the mark, which grows both ways until it meets an edge or another fence; a ball that touches a half while it grows breaks it and costs a life. Ground left with no ball in it is taken; three quarters taken ends the level, and the next has a ball more. The drum (or Next) turns the fence: across, up and down. **The clicker is felt at every bounce off a fence** (a tap, six a second at the most), a double click for a half finished, a heavy one for a half broken, three for a level | the arrow in its corner, Escape or Back |
| **Wrangle** | 3 Body made a game ([wrangle.py](wrangle.py), on `dream.py`'s physics; Kevin: "a 3 body game where you try to wrangle the bodies using the probe as a gravity source without them flying away"). The bodies begin too fast to stay together; the probe pulls them, harder the nearer the glass it is, and every body is to stay on the screen: one that is more than a margin past an edge has got away and the game is over (a block on the edge says where one is that can still be called back). A level is so many seconds with none lost, then a faster system, and a body more every second level (three to six). Two that touch bounce, and the clicker ticks. With a mouse or the ball the pointer pulls with a fixed mass | the arrow in its corner, Escape or Back |
| **Duel** | a shooting duel for two on the whole screen ([duel.py](duel.py); 2026-12-28: Kevin asked for a two-player shooting game of the old kind, "with some improvements"; this is its own game in that genre, made after Bricks for two). A shooter at each end: the wand's at the bottom, under the pointer, a touch fires; the drum's at the top, its push fires (the window asks for the push as KP_Enter, `_HUBBA_DRUM_PUSH`, so it is not the wand's touch). A shot flies straight, takes half the sideways speed its shooter had as it fired (a shooter on the move fires at an angle) and bounces off the side walls; one in flight a player, a third of a second to reload. Between them the cover, three diamonds of blocks, the same from either end: a block takes a shot and is gone, and one grows back every two seconds. A hit is a point, both stand still a moment, the cover is whole again; five win ("WAND WINS", "DRUM WINS"). The drum before a game's first shot says "2P" or "CPU": the top shooter playing by itself (it sees a shot coming only 14 pixels off; a script that plays it won 42 of 60 games). The clicker: a click for a shot, three thumps for a hit. Under 10 % of the screen lit. **Written and checked on the Mac only, 2026-12-28 (`python3 desk/duel.py --check`: the rules, and the drawing against a window that is only a picture; `make check-desk-apps` does not run it): not seen in a real window, on the panel, or with the wand and the drum** | the arrow in its corner, Escape or Back |
| **3 Body** | the quiet picture as an app ([dream.py](dream.py) `--app`): bodies under their own gravity, each a disc with a fading tail, and **the probe a body more**, which pulls them and is not pulled: at the place it points to, heavier the nearer the glass (four times a body on the glass, nothing from 60 mm up). The masses are far apart (a third of one to two and a half) and a heavier body is a bigger disc. Along the bottom, dim: each body's mass in its own colour (grey while it is off the screen), how many are on the screen, how long this system has run, and the probe's mass while it pulls. The probe's light is out while it shows ("Light in apps", below). The three bars in its top right corner open its settings over it (Settings' 3 Body page, which only they open since 2026-12-28: it is no category of Settings' first page): **Bodies** 2 to 6, **Edges** (open; loop: out at one edge is in at the other, and the pull goes round with it; bounce: walls), **Reset** (a new system by itself when only one body is left on the screen, which is how it comes; as soon as one leaves; or never), **Size**, **Speed** (a quarter to four times), **Trails**, **Probe pull** (none to strong) and **New system**. Each takes hold within a second. Twenty-five frames a second whatever the pointer does; 9 % of a core with five bodies | the arrow in its corner, Escape or q |
| **Glow** | nothing on the screen but the probe's own light ([glow.py](glow.py)): a black screen to play the wand over. What there is to touch hides: the pointer in a corner shows a mark there, and a touch on it (once it has shown for a third of a second) is taken. The two corners at the left show an X, the way out; the two at the right show three sliders, which open Settings' LEDs page alone over it, and that page's way back is to Glow again: a lever moved, tried, moved again. The desktop's own arrow is not there over it (`_HUBBA_NO_ARROW`). As the dream (Settings, Desktop, Dream: glow) it is not ended when someone comes, as any other dreamt app is: it is for the one who comes | the X in a left corner; Escape or q |
| **Hubba** | Hands the whole panel to Hubba's own patterns, upright, at the brightness saved in Hubba's settings. Space or a left click is the next show pattern. Enter (or →) is its on-panel menu's knob pressed, ↑ and ↓ the knob turned (PgUp, PgDn: ten clicks), Backspace (or ←) its back button. `knob.py` and the rest of `tools/` work as they always did | Escape, or a right click |
| **Testolomew** | Testolomew's screens, full screen: see [../testolomew/README.md](../testolomew/README.md) | Escape |
| **Terminal** | `xterm`, 24 × 8 characters, so the on-screen keyboard fits under it | its close box, or `exit` |
| **Diagnostics** | what the board knows about itself, live: the cores, memory, temperatures, the cells' volts by the tap on P1.21 with the marks the line shows for them ("cells 3.79 V  2 of 4", on Sys; `battery_times` is its scale), the panel's frame and scan rates, the sixteen magnet sensors and the fit, the pointer the probe makes, and (Ctrl) every control with what it reads and how often it has moved, the brightness knob last: a bar of its travel with the pin's reading, and the level that came of it with which of the knob and Settings had the last say (2026-12-28) ([diag.py](diag.py)) | its close box, `q` or Escape |
| **Buttons** | a test page for every control ([buttons.py](buttons.py), in the first list's Diagnostics, beside the Diagnostics app): press, turn or roll a thing and its row lights. It shows what Hubba itself reads on each pin (the table `controls` in its run folder), so a joint can be tried whether or not anything uses the key: OK, Back, Next, A, B, the drum's two lines, the ball's four directions and its press, the clicker's count, and whether the motion sensor reads sense. Nothing on it leaves the page, Back being one of the things tried: hold Back, hold A and B, or tap the top line. (2026-12-19.) |
| **Settings** | the settings below as a list ([settings.py](settings.py)): the skin, brightness, contrast, the desktop's colour, what starts with the desktop, the frames a second, and whether the board reaches the internet; and pages of their own. **Favorites** (2026-12-26; Kevin: "make a favorites list in settings that shows near the top. make holding A add remove from favorites"): A or OK held for 0.6 s on a row makes a favorite of it, and held on one that is a favorite makes it one no more; the row says "+ fav" or "- fav" for a second. Once there is one, the first page's first row is "Favorites", the rows in the order they were made, each working as on its own page (one line of the file: `favorites=PAGE/WORD,...`). Not a category or a row that only leads on. **On the Light skin only so far**: on the Mac skin A is a tap as it goes down and is never held. **Panel**: Hubba's settings for the panel's chips and their lines, and "Re-init panel" (Hubba's own, stepped as its menu steps them; not saved here). **Magnets**: the probe on or off, hold-to-click (off, or 0.05 s to 3 s by 0.05 s), flip, the fit's Sensitivity, the touch height and "Touch = here", "Calibrate", "Re-zero", "Learn strength". **Tracking**, **LEDs**, **Colors**, **Tools**: Testolomew's own menu pages, every item under its label with its help text, from Testolomew's table ([testolomew.menu](testolomew.menu), `make menu`). An item is live when Hubba's lever list has its name (`track list`, `glow list`) or it is one of the few made by hand (surface, strength, re-zero, calibrate ...); the rest are behind each page's last row, "N not on Hubba", and Testolomew's other pages behind the first page's "Testolomew only": help only. **How it is worked** ([listapp.py](listapp.py)), made for the probe, which is not precise: nothing changes where the pointer merely is, or on a press alone. A row acts on a tap, a press and its release on the same row; a press that slides off is nothing. A tap turns a setting of two values over (Skin, the probe on or off), and for any other opens its editor, a screen of its own: the value large, a slider that is slid along and not pointed at (a press on it changes nothing; the value is the one at the press and as far on as the pointer has moved since, never finer than 2 pixels a step), "-" and "+" for one step (held: more), "Cancel" for what it was, "< Back"; named values are a list to choose from. Testolomew's items always open their editor, toggles too, with the help under the controls ("v more" for the rest). The row under the pointer is lettered in the rainbow; what is pressed is shown the other way round until 0.6 s after it is let go; nothing is ever drawn larger or elsewhere than it stands, and only what changed is drawn again. All but the skin take hold at once. **The first page is nine categories** (since 2026-12-13) **under "< Back", which leaves the app** (2026-12-28; Kevin: "put a back button at the top of settings (and anything where back isn't in the list)": [listapp.py](listapp.py) puts one over every list that has none of its own, so Files, Help's list, Tools and a tool's first screen have it too). With "Favorites" that is eleven rows, one screen of the Light skin; the Mac skin's window shows nine rows in its frame and pages the rest: Panel (Brightness, Contrast and Frames, then Hubba's own settings for the panel), Desktop (Skin, the desktop's colour from seven named ones or any from the picker, At start, Dream after, Dream, and Top menu: which apps stand on the Light skin's first list), Magnets, Controls, Clicks (which relay plays each kind of click and for how long; a category since 2026-12-28, Kevin: "clicks should be a top level thing in settings and 3 body shouldn't"; until then the last row of Controls), Tracking, LEDs (with "boost"; "In apps": the probe's light for each app, full, dim or off, and how bright dim is; and "Colors", the light's colours), Tools and System (Internet, Testolomew only, and **Reboot**: asked first, "Yes, then wand away", since Hubba takes its zero as it starts; Hubba does it, on the `say` file's `reboot`) | its first page's "< Back", its close box, `q` or Escape (in an editor: out of the editor) |
| **Help** | a page of words for every app and game ([help.py](help.py), the pages in [help/](help/): one little Markdown file an app, which are also the docs' pages; 2026-12-27, Kevin: "make an explainer page for every app and game and allow the user to read it as a help menu from within the game and in the docs/github"). On the first list, and a row of the top line's menu. **In an app, A and B pressed together for half a second and let go open that app's page on top of it** (`probe.py`: `chord`; held on for five seconds the two are still the way home; not over a window that takes A and B as they are held, Settings and the Buttons page, where B going down is already its own); its "< Back", B or the top line is the app again. The app goes on underneath: a game is not paused. **Tried without the panel only (the checks); not yet on a screen** | "< Back", B, the top line |
| **Files** | the board's folders as a list ([files.py](files.py)), from the home folder. Under "< Back", which leaves (2026-12-28), the first row is the folder shown: a tap on it goes up. A tap on a folder goes in; a tap on a file opens it in the Terminal with `less` (`q` leaves). Rows that do not fit are paged by the `v more` and `^ back up` rows, the wheel, or the arrow keys. Names that begin with a dot are left out; nothing is ever moved or removed | its close box, `q` or Escape |

An app is a program in [apps/](apps/). To add one, put an executable `apps/NAME` there and a
16 × 16 picture `apps/NAME.xpm` beside it: the icon, and the word in the Light skin's list,
appear at the next start of the desktop. Both are in the order of `ORDER` in `deskd.py` (the
toys first), then by name. Two columns of icons are all the Mac skin's 135 pixels hold: four
to a column, or with more than eight apps five; the Light skin's rows get lower when more
than seven words have to fit. (`apps/dream` has no picture, so it is in neither: `deskd.py`
starts it.) For the Jumperless menu, add a line to
[mlvwmrc](mlvwmrc).

**Motion** (2026-12-18; `motion.py`, under Apps) shows all the motion sensor says, a page a kind with the
pages' dots down the right: a compass rose that turns under a mark (the bearing, the field's strength and dip,
and "MAGNET NEAR" when the field is not the earth's alone), a level (a bubble lying down, a horizon standing), the
three rates of turn with their peaks, and every number. Hubba writes the sensor's file, `/run/hubba/motion`
(`../tilt.h`, `../toy.h`; [TOOLS.md](../TOOLS.md) has its lines). **No chip was wired when it was written:** it has
shown made-up readings only, and with none wired it says so and what to solder.

## The magnet probe

The sixteen TMAG sensors behind the panel find a magnet in front of it (`../fit.cpp`). A
probe with a magnet in its tip is the mouse: the pointer is under the tip.

- **Move:** hold the probe over the panel. The pointer follows.
- **Click:** touch the glass and lift. The press is the height: below `probe_touch` the
  button is down, and it stays down while the tip slides, so things drag.
- **Click without touching:** hold still for `probe_dwell` seconds (Settings, Magnets, Hold
  to click: off, or 0.05 to 3 s in steps of 0.05). A hold where the probe has just touched
  earns no click: the touch was the tap, and the probe lifting where it tapped used to click
  again on whatever the tap had put there. It has to move away (3 pixels) first.
- **While Hubba's patterns have the panel:** a tap is the next pattern, a touch held a second
  brings the desktop back.

**Two things have to be set with a real magnet**, because no sensor was wired when this was
written. The **Diagnostics** app's Magnets page shows the fit in mm, the pointer's pixel and
whether it counts as touching:

0. **Calibrate** (Settings, Magnets, Calibrate, then Yes: [calibrate.py](calibrate.py)) measures all of
   what follows at once and better. The calibration that was there is kept beside the settings
   (`~/.guyghtos.before-calibrate`: its four `probe_` lines, to put back by hand), and a cross
   nobody rests on is passed over after a minute whatever is read. It counts three seconds down (the probe that tapped it
   is still on the glass), then draws three crosses over the sensors to read the magnet's
   strength with nothing held, holds the median of the three, and then draws nine crosses
   to rest the probe on (three corners, the middle, the fourth corner, then the rest: left
   after six, it has the middle, which the first order had last and Kevin's first run with
   the map never reached), all fitted with that one strength (2026-12-12: with the strength
   read as it went, the first crosses were fitted with 34,523, 8,933 and 7,235 for a magnet
   of 14,200, and their heights did not agree). While it runs it shows what the fit reads
   and, if that is not being taken, why ("too high", "not steady", "no reading here"); from
   the third cross on it says how many are kept and how far the worst is from where the map
   puts it, and writes the calibration after every cross, so it can be left at any time
   and what was measured stays (the back arrow, Escape, or the probe taken away for eight
   seconds). What it keeps (`probe_map`, `probe_plane`, `probe_taps`, `probe_strength`: the
   map from the fit's millimetres to the picture's pixels, the plane of the glass, the
   point's x y z at each rest, the magnet's strength, which is then held) holds through
   restarts, and `probe_flip` and `probe_touch` are not used after it.
   **Its second step is the glass** (by itself after the crosses; alone as Settings, Magnets,
   Trace glass). The rests make a smooth bowl of the glass, and the fit's height is not one:
   low over each row of sensors, high between and beyond them, by millimetres, and a touch is
   the tip under 2 mm. So the tip is slid over all of the glass, pressing as for a tap. The
   screen shows a grid of faint dots, one every 10 mm, and each turns green when it has been
   read (three readings with the tip on the glass: within 4.5 mm of where the rests have it,
   its height not on its way). The corner's arrow does nothing meanwhile; the probe lifted
   away for three seconds ends it. What it keeps is `probe_grid`: at each point, how far the
   fit read the glass over the rests' surface (the middle of the readings; a point nobody
   read is the mean of its neighbours; nothing is kept with under a third of the points
   read). Hubba adds that to the surface its locator goes by (`../fit.cpp`, "The glass,
   dense": between points the four around by their nearness, beyond the grid its edge), so
   the height, the touch and the light all have it. A new run of the crosses drops it and
   slides again. Every reading of the slide is in `~/hubba-calibrate-slide.log`.
   **The rests are the glass's map.** Hubba fits Testolomew's `SurfaceMap` to them (the
   `tap=` lines of the `fit` file): a plane from three rests, a surface with a bow in it
   from six, held at its edge beyond the rests. The height over the glass is then taken
   from the glass where the probe is, not from one plane (Settings' "surface" moves the
   whole map up or down: it rewrites the rests' heights with the plane's): the fit's own height bias is not
   the same over a sensor as between the two rows (Kevin, 2026-12-12: "the z height
   doesn't read equally on the panel across the panel's surface").
   It also keeps, for working on the fit away from the board, every sensor's own readings
   while it ran (`~/hubba-calibrate-raw.log`: Hubba's `fit log` rows) and when the probe
   rested on which cross (`~/hubba-calibrate-rests.log`: cross x y, from, to by that log's
   clock, the fit's x y z and strength there); the last calibration's only.
   Kevin ran it with the real probe twice on 2026-12-12, before the strength-first order
   and the map: **those two are tried against a pretend probe and a model magnet only.**
1. **Which way round.** If the pointer goes left when the probe goes right, or up for down:
   `desk/set probe_flip none` (or `y`, or `xy`; the default is `x`, mirrored across, which is how this panel's sensors lie).
2. **The touch height.** Rest the probe on the glass and tap **Touch = here** on Settings'
   Magnets page (it sets the height read there and 2 mm), or read z and set a few mm more:
   `desk/set probe_touch 14`.

Both take effect at once, with no restart. All the settings are in the table below;
[probe.py](probe.py) says how each works. `python3 desk/fake_probe.py 30,62,40,0.5
30,62,5,0.3 30,62,40,0.3` is a pretend probe (a hover, a touch, a lift) for trying things
without the sensors.

**The probe's holder** (2026-12-18). The probe rests in a holder at the panel's corner, and there the sensors
still read it: 0.05 mT at the most, measured with the probe laid where the holder will be. The fit takes that
into its zeros after a minute or two, which is right until the probe is taken out again: then every reading is
wrong by it, and in the middle of the glass, 55 mm from the nearest sensor, that moves the pointer by
millimetres (`../check_tmag.cpp` measures 6.9 mm). So the holder's field can be **taught** (Settings → Magnets →
Probe holder: after the Yes, the probe far away for six seconds, then into its holder within twelve; the row
counts them), and is then kept out of the zeros (`../fit.cpp`, "the probe's holder"; `../data/dock`). The
status's fit line says "the probe is in its holder" while it is. Not taught, nothing changes. **Tried on
sensors made of software only.**

**Iron calibrate** (Settings → Magnets; [iron.py](iron.py), 2026-12-28) measures the compass and the sixteen
sensors against one another. After the Yes: the probe far away for five seconds, then the thing turned every
way for a minute (the row counts). With the probe away, all that changes at any sensor is how the earth's field
lies in the thing, and that is one field for all of them. It finds the compass's own field and the matrix that
makes a ball of its readings (hard and soft iron); each of the sixteen's zero with no earth in it and what each
of its axes reads of a known field (a gain told from a place, which a magnet over the glass cannot); and how the
compass chip lies against the array. Kept in the home folder: `.guyghtos-compass` (which
[motion.py](motion.py) reads: the compass is right from then on, and its page no longer sets itself),
`.guyghtos-iron` (all of it), `iron-calibration.txt` (the same for a reader), and the recording itself
(`hubba-iron-tmag.log`, `hubba-iron-motion.log`). Forget iron undoes it.

**All of the tilt chip's kept numbers are in the CHIP's own axes** (2026-12-28), not the picture's: Auto rotate turns
the picture half round, the `motion` file's `down`, `spin` and `field` with it, and a number kept in those axes is
then the other way about (it happened twice in Kevin's first Iron calibrate, and the run was refused). So Hubba writes
the chip's own readings beside them (`turn N`, `raw force`, `raw field`), the calibrations work from those, and the
desktop hands what they found back to Hubba with the fit's levers ([probe.py](probe.py) `kept_levers`: `tilt zero=`,
`tilt lean=`, `compass own=`, `compass ball=`), which takes it off every reading before it turns them into the
picture's axes (`../tilt.h`). Three files in the home folder, each ending in a line `axes chip`: `.guyghtos-compass`
(the Compass page's own sphere, or Iron calibrate's), `.guyghtos-iron`, and `.guyghtos-level` (**Level**, Settings →
Controls: with the thing lying face down, where its glass is flat on the table, how the chip leans against the panel,
the force's zero error being known from Iron calibrate's turning, where the force's readings lie on a ball of one g
about it; with no Iron calibrate kept, all of the one reading is taken for the zero error). **Compass in fit**
(Settings → Magnets, off as it comes) hands the fit `compass fit=1`, `compass map=` and `compass size=`: the compass's
word on how the earth's field has turned (`../fit.cpp`, earth_round).

**The corners** count the probe as on the glass from 4 mm higher up than the rest of the picture
(`probe_corner`, Settings → Magnets → Corners; `probe.py`): the way out of an app is the top line, and the
corners are where the height is read worst.

## The controls

A drum (with a push of its own since 2026-12-25), five buttons and a trackball, read by Hubba (`../toy.h`; where they are soldered:
`../controls-wiring.html`). **None was wired when this was written (2026-12-13).**

**The ball is turned with the picture; the drum, A and B never are** (2026-12-27; Kevin: "we need to have the
trackball invert with the display"). The ball is on the case and the picture turns on the panel, by Settings'
Rotation or by Auto rotate: `ball_top` (`left` as it comes) is the picture's top the ball's lines are right at, and
while the picture's top is the other one each line goes the other way ([probe.py](probe.py): `ball_map_at`), so a
roll up goes up the picture whichever way up the thing is held. Settings' Ball set-up keeps the top it was run at as
`ball_top` beside the map. **If the ball is ever wrong at BOTH tops, `ball_top` is the wrong way about: run Ball
set-up once, or set Ball turn to 2/4.**
That it is `left` is his hand's word. From 12-19 the lines were turned whenever the picture was away from Rotation's
top; on 12-26, with Auto rotate on, he had the ball inverted at `right` ("the ball is correct in one orientation and
not in the other, it's not flipping"; it was flipping there: read off the live pointer), and that day the turn was
taken out altogether. On 12-27 I took `right` from that and pushed it (13:04): wrong, at both tops. Asked ("with
the device lying as it is right now, roll the ball up: which way does the pointer move?"), he said down. With
`right` the ball is right at both tops or wrong at both, so wrong means `left` whichever way up it lay: `left` it is
since 18:00, which is also how it was that morning at `left`. **His own Ball set-up a few minutes later wrote
`ball_map=udlr` and `ball_top=left`: the same.** The running desktop has it (asked of its `probe.py` on the board:
at `right` the lines are turned, at `left` as kept). **His word that it is right both ways up is still to come.**
The drum's clicks are turned only if `controls_top` is `left` or `right` (the picture's top they are wired for; `none`
as it comes: never; until 12-27 that setting turned the ball as well). A and B are never changed. Hubba's own menu
turns none of them. The tilt's lie and the wand's map are turned with the picture as they always were.

**The probe always follows the picture, a calibration made on a turned picture too (Kevin, 2026-12-26: "the probe is
flipped, make sure the probe always follows the panel rotation").** The file's `probe_map` is the map for the top the
desktop began with (Settings' Rotation); with the picture at the other top deskd.py hands Hubba that map turned half
round. Calibrate wrote the map as it measured it, whichever way up the picture was: made with Auto rotate's turned
picture, the map was turned once more and the light and pointer were mirrored through the picture's middle at either
top. [calibrate.py](calibrate.py) now reads the top the picture is shown at (the `desk` file) and keeps the map turned
back when that is not the desktop's own (`turned`, `other_way`); Trace glass takes its points from the file's map the
same way. The rests, the glass and the strength are in the sensors' millimetres and never turn.

| Control | On the desktop | While Hubba's patterns have the panel |
|---|---|---|
| the drum | the wheel. On the list of apps and in the list apps it moves the mark; Diagnostics changes page. **In Sand, Paint, Circuit and Semi it moves a mark over the toolbar's icons, an icon a click, which shows for half a second** (a yellow ring or box, and the icon's name), and on their screens of tiles and their lists it moves those screens' own mark (Kevin, 2026-12-25: "the wheel should scroll highlighting through the toolbar items (with it highlighting for a half second) the click should select that option"). What the drum did there before has moved: Sand's and Semi's next thing to pour or paint is Next (F3) or the mark and a push; Circuit's size is the bar's minus and plus; Paint's brush size is its Brush screen. **In a list app's editor of a number it changes the value, up is more** (2026-12-26; Kevin: "allow the drum to change values when we;re on a setting"). In Bricks for two it is the second player's paddle and leaves the pointer to the wand (`_HUBBA_BOTH_HANDS`) | Hubba's menu: the knob. Down is down the list; with an item held, up is more of it (2026-12-26: it was the other way round) |
| the drum's push | **another OK, and a key of its own: KP_Enter**, down while it is held as A's is (Kevin, 2026-12-25: "the drum button should be another okay button, but it should be distinct from the trackball (more of a click) and the A or B buttons (it should mostly act like A though)"). **Everywhere but in four apps it IS the A button** (`probe.py`: `drum_push`): a tap of OK's key as it is let go, so it starts the marked app and taps the marked row, and F1 held on the Buttons page. An app that wants the push as a key of its own puts `_HUBBA_DRUM_PUSH` on its window (as `_HUBBA_OWN_AB` for A and B) and gets one tap of KP_Enter as the push goes down, never a held key (a held key repeats, and each repeat would take the marked thing again): Sand, Paint and the kit's apps do. **In Sand, Paint, Circuit and Semi, on the main screen, it takes the icon the drum's mark is on, as a tap on it would**, whether the mark still shows or not (so a push that comes late chooses what was pointed at; it never does what OK does there, which in Sand clears the picture; after Sand's bin has been taken the mark goes back to what is poured). **Not in Hubba yet: the pin is not known** (`../toy.h`, `../toy_pins.h` want its line); until then only a keyboard's keypad Enter, or the stand-in's "Drum push" (`../tablet_view.py`), sends it | the knob pressed |
| OK | Return. Held: the on-screen keyboard, or away with it | the knob pressed |
| Back | Escape: out of an app. Held: **home**, the app in front is cut off | the menu's back button |
| Next | F3 (Paint: the colours) | the next pattern |
| A | **yes**: what OK is, a tap of Return as it goes down (since 2026-12-19; `probe.py`: `yes_no`). Starts the marked app, taps the marked row. **Held 0.6 s on a row of Settings: a favorite, or one no more** (2026-12-26: an app that gives `listapp.run()` a `held` gets A down and up as they are, `_HUBBA_OWN_AB`, and a tap is then at the letting go) | the knob pressed |
| B | **cancel**: what Back is, a tap of Escape as it goes down. Out of a folder, a page, an app | the desktop again |
| the trackball | moves the pointer; its press is the left button, so it drags. **Over Paint's canvas it turns the colour wheel** and is not the pointer (2026-12-26: a window with `_HUBBA_BALL_KEYS` gets its steps as KP_Left, KP_Right, KP_Up, KP_Down and its press as KP_Begin). Its press clicks the clicker once, as A and B do (2026-12-26; Kevin: "the ball push should also clic the haptics") | its press: the next pattern |

- `ball_turn` (0 to 3) turns the ball's directions by quarter turns and `ball_speed` scales
  them; Settings has both on its **Controls** page, with `tilt_turn`.
- **Which of the ball's four lines is which way** is `ball_map`, and Settings finds it out:
  Controls, **Ball set-up**: tap it, then roll the ball up, down, left and right as the row
  says, four seconds each. "no right" after it means no line stepped for that way: that
  wire or that Hall output is dead. It puts `ball_turn` back to 0.
- **The probe's light, app by app:** while an app has the screen (in the Light skin any app,
  in the Mac skin one that takes the whole screen) the probe's light is full, dim or off:
  the setting `light_in_APP` (Settings, LEDs, In apps), else what the app's window asks with
  the property `_HUBBA_GLOW` (0: off, 1: dim), else off for 3 Body, else full. Dim is the
  light's brightness at `light_dim` (0.2: about the least the LEDs show) with no boost. `deskd.py` hands Hubba the levers
  anew when the app on the screen changes (`see_light`), so nothing is left dim behind an
  app that was cut off. With the light off the arrow is the probe's pointer.
- **Auto rotate stays out of an app that is tilted on purpose:** while the app that has the screen has the
  property `_HUBBA_NO_TURN` on its window, the picture's top stays as it is ([probe.py](probe.py): `auto_top`'s
  `hold`; Kevin, 2026-12-27: "the auto flip shouldn't happen in things like sand"). Sand (turned over to pour) and
  Motion set it. The app left while the thing is held the other way up, the picture turns 0.7 s after, as ever.
  In the Mac skin only an app that takes the whole screen is asked (Sand; Motion in its frame is not).
  **Not seen on the device yet: the rule has its check, the two apps set the property, and the desktop asks the
  window as it asks Paint's for the ball; nobody has turned it over in Sand since.**
- **Hold-to-click stays away from a canvas:** a window with the property `_HUBBA_NO_DWELL`
  on it (or on a window it lies in) gets no click from a probe held still. Paint sets it
  while its canvas shows.
- The probe and the ball move the same pointer. A probe left lying on the glass holds the
  button down, and the ball then drags whatever is under it: put the probe away.
- **Home in the Mac skin** cuts off the window that has the keys. Tried in the Light skin
  only (a second X screen, 2026-12-13).

**Every control does something on every screen** (2026-12-18): [TOOLS.md](../TOOLS.md#what-the-controls-do-everywhere)
has the table. The drum moves a mark through any list and OK taps it (`listapp.py`: `stepped_to()`; the first
list: `deskd.py`: `home_control()`), Back goes back a page, Next is the next page. **A and B held together for five
seconds** go out of everything to the first list and have the panel's chips set up again (`../toy.h` says `main`
and does the set-up itself, so it works with the desktop hung). The desktop also asks for that set-up when an
app starts or a folder opens, a minute apart at the least (`deskd.py`: `reinit()`), **not with the picture at rest since 2026-12-20** (it showed as a jump;
the setting `reinit_idle`, seconds, brings that back: `desk/set reinit_idle 30`), **and at once when any one button has been held for five seconds**, with a
click to say so (`deskd.py` reads the buttons off Hubba's `controls` table; `buttons.py`: `held_long`), so a chip
gone wrong does not stay wrong. A chip that missed its set-up shows its band's whole width as one bar.

## The on-screen keyboard

A tap on the little keyboard in the bottom right corner shows it; another puts it away.
What is tapped goes to the window that has the keys, once: a key is pressed and let go at
the touch, so a slow touch does not repeat it. Letters first; `123` changes to digits
and punctuation (with Esc and Tab) and `abc` back. The arrow at the left of the third row is
Shift, and `ctl` is Ctrl: each waits for the next key and then lets go, so Shift then `1` is
`!`, and Ctrl then `c` stops a program. The bottom row has the space bar and the four arrows.

## The Light skin

`skin=light`: after the Light Phone. A black screen and white words.

- **The line is a menu** (2026-12-26; Kevin: "something like a menu bar from macos ... setting from the menu bar
  only changes this run, in the settings it's the persistent default"). With no app open, a tap on the line opens
  a list: **< Back**, **Settings**, **Sleep now**, **Sleep 10 min**, **Off 1 h**, **Desk mode off**, **Power off**. A tap on one
  of the three before the last steps it, for this run only (until the desktop next starts); Settings → Desktop has
  the ones that hold. **Power off** opens a list of two, **< Back** and **Power off now** (a stray tap is not a
  shut down), and that one powers the board off as Settings → System → Power off does.
  A second tap on the line closes it. On the Mac skin the same is in **Special**: Sleep, Desk Mode On, Desk Mode
  Off (it does not show which is in force). From a shell: `desk/tell sleep`, `desk/tell step desk_mode off`.
- **The list** is two deep. **Games** (Sand, Bricks, Swarm, Crawl, Fence, Wrangle, Duel: the games alone since 2026-12-28, Kevin: "put it in games, glow, paint and 3 body can go in apps"), **Apps** (Paint, 3 Body and Glow first, then every
  other app: one dropped into `apps/` is there) and **System** (Settings, Terminal, Files,
  Diagnostics) each open a list of their own, whose first word, **< Back**, is the way
  back. After them stand the apps that are on the first list themselves and start at a tap:
  **Tools** and **Settings** as it comes, and whichever Settings → Desktop → Top menu says
  (`top_NAME`). (`deskd.py`:
  `FOLDERS`, `ALONE`. Until 2026-12-13 it was every app in one list, ten words in low rows.)
  The word under the pointer takes the colours of the Jumperless wordmark.
- **A list of more than a screen has its pages down the right-hand side**, as Kevin describes the
  Light Phone's (2026-12-18: "the dots on the right to denote pages"; they are in no source read here): a dot a page, rings but for the page that
  shows, which is filled and in the rainbow's colour for that page. Where the pages are too many for dots
  it is the Light SDK's own scroll bar (its `LightScrollView`): a hairline with a thumb. And a slider is
  that SDK's `LightProgressBar`: a hairline, thick as far as the value. Both in every app made of
  `listapp.py` (Settings, Files, the tools of `lightsdk.py`), on this skin only (`page_marks()`). The
  first list of apps has no pages, so no dots. **Not seen on the panel yet.**
- **The line on top** has the time and, where the phone has its battery, little bars: the
  sixteen magnetometers' fields in the rule's colours (the two rows of eight side by side,
  each bar from 0.1 mT with no magnet to 10 mT with the probe resting over it, so the bars
  under the probe stand up) and, in white, how busy each of the board's four cores has been
  (one is always full: Hubba's sender). They are drawn again when they change, four times a
  second at the most. Left of them, **the battery**, if the cell's tap is wired and a cell is on it
  (`battery.py`, `../power-wiring.html`: four marks full, red when empty, nothing with no cell; it cannot
  show charging). Under them a rule in Jumperless's colours. While an app shows, it has a back arrow
  and the app's name: **a tap on the line closes the app.** An app that takes the whole
  screen (Testolomew) leaves only the arrow, in the corner.
- Apps fill the screen under the line. There is no window manager: `deskd.py` places them.
- **Settings** is the same app as in the Mac skin, less the desktop's colour.
- The board has no clock that keeps time while it is off. The line shows the time only
  once the system's clock has been set over a network this start
  (`/run/systemd/timesync/synchronized`); until then it shows the name, guyghtOS: a picture of its own (`pixmap/guyghtos.xpm`), set by hand a pixel
  a character, "guyght" in strokes of one pixel and "OS" in two (Kevin, 2026-12-18: the board's faces are
  outlines scaled badly to this size).

## The board's start

Hubba has the panel 5 s into the board's start; the desktop is there, painted, at 25 s
(the X server takes 4 s to come up and the input program 3 s, with the rest of the system
starting beside them). In between, Hubba shows:

- **The start's own log**, as the system writes it (`journalctl -f`), in small white
  letters (six tenths of full, so that the mark stands out over them; in the rainbow's
  colours until 2026-12-13): 26 lines of 33 letters, the newest at the bottom, each line without
  its time and the board's name. The letters are the X server's 4x6 ([../boot_font.h](../boot_font.h)).
- **Over it the Jumperless mark, as wide as the start has got**: the zoom's frames from
  [boot.bin](boot.bin) (45 of them: the mark from a dot to the screen's width at the
  eighteenth, then the view going through it), and the frame that shows is the last whose
  mark is no wider than the share of log lines this start has written, of those the start
  before had written when its desktop came (`boot.lines`, which Hubba keeps; 330 or so). It
  goes by the work done, not by the clock: a start that hangs stands still. When the desktop
  is there the remaining frames play, 22 ms each, the view passes through the mark and the
  desktop shows.

No brighter than level 4096 at low gain, whatever the desktop is set to (the last frames
fill the panel). `python3 art.py` on the Mac makes `boot.bin` and the logo pictures from
[art/](art/); delete `boot.bin` on the board and the start is a pattern again. Hubba's log
(`journalctl -u hubba`) says when the picture began and ended and how many lines it counted.
For a trial without a restart: `HUBBA_BOOT` names the file and `HUBBA_BOOT_LOG` a command
whose lines are the log.

## The probe's light

Where the probe is, the panel shows a spot of light in place of the pointer's arrow: the
cursor Testolomew draws on a breadboard's LEDs, drawn by Hubba itself over the X screen
(`../fit.cpp`). Its colour is the probe's height over the glass by default (the "height"
scheme), it widens to a comet when the probe moves, and a ring spreads from it when the
probe lands. The arrow comes back the moment a mouse moves, and stays if the light is
turned off (Settings, LEDs, light). An arrow that has stood still for three seconds goes, and is
back at its next move (2026-12-26; Kevin: "hide the mouse cursor after not moving for a bit";
`deskd.py`: `ARROW_RESTS_S`. On a second X screen, in the picture Hubba reads: there 2 s after
a move, gone at 4.5 s, back at the next move. On the panel, by the desk camera after a start: in the first second of the list and not in the next.) Every lever of it is on Settings' LEDs page, one page in an order
of its own (`settings.py`: `LED_ORDER`): how bright (light, bright, boost, full peak, bright by and its
amount), the spot's shape (spot, by height, by speed, speed scale, error width, falloff, bloom), what
moves in it (sparkle and its page "sparkles", pulse, fade, the ring, the tail), its colour (scheme,
turns, hues, on board).
"boost" lets it be brighter than anything on the screen. "speed scale" is how many times its own speed
the light takes the probe to have (0.1 to 20): everything that goes by speed comes that much sooner.
"spot by height" and "spot by speed" go to 40 and "sparkle" to 30 on Hubba (4, 4 and 1 in Testolomew),
and a spot may be four times as wide as Testolomew lets one be (`../Makefile`: the limits of
`probeled/ProbeLeds.h`; how fast "spot by speed" counts to is left at Testolomew's 400 mm/s, so with the
levers where they were nothing is wider than it was). Settings lists those three thinned
(`settings.py`: `listed_at`): tenths to 4, halves to 10, ones from there. **A spot that wide is no longer a spot to the supply, nor to the board.** Measured
with no panel (`../probe/glowcost.cpp`: the renderer over Hubba's own cells, a cursor going round), as a
share of the whole panel white at the frames' level, and the board's time for one round of it:

| the levers | the wand | light | a round |
|---|---|---|---|
| spot 0.2, by speed 3.4, sparkle 0.6 (Kevin's, 2026-12-13) | 300 mm/s | 0.6 % | 0.8 ms |
| the same | 1500 mm/s | 1.5 % | 1.8 ms |
| the same, sparkle 30 | 600 mm/s | 6.6 % | 1.3 ms |
| the same, spot by speed 40 | 600 mm/s | 20 % | 5.4 ms |
| spot 4, by height 40, by speed 40, bloom 1 | 1500 mm/s, 60 mm up | 26 % | 12 ms |
| the same, sparkle 30 | the same | **84 %** | 12 ms |

**The sparkles are Hubba's own** (`../fit.cpp`, "The sparkles"; Kevin, 2026-12-13: "they're all 4
pixels and they should be roughly 1 ... size, brightness, tint, fade times, falloff all be randomly
assigned within some range"). Testolomew's renderer flashes whole cells of its grid, which here are two
pixels by two, all alike; it is told no sparkle, and Hubba lays its own over the light a pixel at a time.
Where and how often one is born is the renderer's rule still (any cell of the glow, three in a hundred a
round at sparkle 1, more by "sparkle by"), so "sparkle", "sparkle by" and "speed scale" mean what they
did. What each one is, is drawn at its birth, and the "sparkles" page of LEDs has two rows for each of
five things, what most are and ("to") what the fewest are, the draw being one side of a bell between
the two:

| | most | to | |
|---|---|---|---|
| size | 1 px | 4 px | across; 1 to 6. In whole pixels: of 1 to 4, six in ten are 1, three are 2, one is 3, one in eighty 4. A wider one is soft at its edge |
| bright | 1 | 0.3 | of the light's own "bright", never over it |
| tint | 0.25 | 1 | how much of a colour of its own (any, by chance) is in its white |
| fade | 0.15 s | 0.6 s | to a third; each fades by its own, whatever the light's "fade" is |
| falloff | 1 | 3 | how fast a wider one dims from its middle out |

There are 4096 alive at the most: past that every cell's odds are less by as much, so the ones that are
born still come from all over the glow. What they cost the fit's thread, on the board with nobody at the
panel: 0.07 ms of a round of 1.4 ms with Kevin's levers of that hour (spot by speed 16, sparkle 0.4), none
of 300 rounds rested; the cells are made pixels and the sparkles laid over them where a picture is asked
for (`fit_glow`), not in the round. (`../probe/sparkcost.cpp` times all of the light's round and saves a picture of it;
`glowcost.cpp` the renderer alone.) A sparkle outlives the glow it was born in by its fade, so a
fast probe leaves a few behind it. The two "sparkle 30" rows of the table above are the renderer's own
sparkles, as they were until then: a sparkle set a cell that was lit at all to the full peak, nine
cells in ten every round at 30, which with a spot that reaches the whole panel was the whole panel at
the boost's brightness.
Nothing in Hubba holds the light's total down (Testolomew dims its chain as a whole by a current
budget; Hubba has none for the light). The rounds are the fit's own thread's, 10 ms apart, so a round
of the light that took 2.5 ms or more is followed by as many without one as it took of those
(`../fit.cpp`: `glow_rest`): the light then moves 33 or 20 times a second, and the fit keeps its pace.

## Settings

`~/.guyghtos` on the board, lines of `name=value`. All are optional. `desk/set NAME VALUE`
writes one, and the **Settings** app sets the ones a person changes. `level`, `contrast`,
`colour` and the probe's are read as soon as they change; the others when the desktop starts
(`desk/set NAME VALUE again` begins it afresh, keeping the panel's picture meanwhile).

| Setting | Default | What |
|---|---|---|
| `startup` | `none` | the app that starts with the desktop: `none`, `hubba`, `testolomew`, `terminal`, `diagnostics`, `files`, `settings` |
| `skin` | `mac` | `mac` or `light` |
| `level` | `4096` | the panel's brightness while the desktop shows: the screen's white, as Hubba's `level` with the gain low. See below. The Settings app's steps are 1024 to 196608, shown as 4 % to 800 % (100 %: what Hubba's own saved level and gain make; 800 %: all the chips can do) |
| `contrast` | `100` | the picture's mid-tones, in percent: less lifts them (dim colours and greys show better on the LEDs), more darkens them. White stays at `level`, black stays black. 25 to 400; the app's steps are 60 to 150 |
| `top` | `left` | which edge of the panel (as its chips are laid out) is the top of the picture: the desktop's and Hubba's patterns' alike. `right` turns it half a turn. Without the desktop: `hubba --top right` |
| `mouse` | `4` | a USB mouse's counts to one pixel |
| `colour` | `336699` | the desktop's colour (the Mac skin) |
| `probe` | `on` | `off`: the magnet is ignored: it moves and clicks nothing, on the desktop or over Hubba's patterns (Settings: "Magnet probe", which asks first; Diagnostics' Magnets page then says so). For working on the sensors. **It lasts until the desktop next starts**: `session` takes the line out, because the probe is the only pointer a person without a keyboard has |
| `probe_flip` | `x` | `none`, `x`, `y` or `xy`: the pointer mirrored left-right, up-down or both. `x` is what this panel needs (the default since 2026-12-12) |
| `probe_touch` | `12` | mm from the sensors: nearer than this is the probe on the glass. **A guess until measured** |
| `probe_lift` | `3` | mm more than that before the button is up again |
| `probe_dwell` | `1.2` | seconds held still that make a click; `0` for never |
| `probe_smooth` | `3` | mm: a move this far is followed at once, a smaller one in proportion |
| `probe_error` | `10` | mm: a fit with a wider error bar than this is ignored |
| `fps` | `60` | the most pictures a second Hubba shows the screen at (Settings: "Frames"). Each picture is 12 ms of one of the board's four cores; the pointer's place is sent as often |
| `track_cursor`, `track_tip`, `track_smoothing` ... | Hubba's | the tracking's levers as the Tracking page set them (`../fit.cpp`: `TRACK`) |
| `probe_map`, `probe_plane`, `probe_taps`, `probe_strength` | none | the calibration's: six numbers (pixel x = a x + b y + c, pixel y = d x + e y + f), three (the glass at z = z0 + zx x + zy y) and the magnet's strength. With them `probe_flip` and `probe_touch` are not used |
| `probe_grid` | none | the calibration's second step, the glass: `NX,NY,X0,Y0,STEP` and then NX × NY numbers, row by row: how far the glass is over the rests' surface at each point of a grid, mm (21 × 19 points from −100, −90, 10 mm apart). "Reset calibration" takes it too |
| `glow_on`, `glow_scheme`, `glow_spot` ... | Testolomew's | the probe's light's levers as Settings' LEDs page sets them (`../fit.cpp`: `GLOW` has every one, with its range) |
| `dream` | `dream` | what is dreamt when nobody is at it: an app's name in `apps/`. `dream` is the quiet picture, which ends itself at the first move; any other app is started as it is and ended by `deskd.py` when someone comes (a probe, a key, a control). "Dream" in Settings |
| `glow_boost` | `1` | how many times the screen's white the probe's light may be (1 to 8, by halves; the panel's own set brightness is the ceiling, three times the screen's at level 8192 with Hubba's gain high). "boost", on Settings' LEDs page under "bright" (until 2026-12-13 13:25 the lever had no row there: nothing showed it). The light is a spot, so the supply hardly feels it |
| `light_in_APP` | full (`3body`: off) | the probe's light while that app has the screen: `full`, `dim` or `off` (APP: the app's window's name in small letters and digits). Settings, LEDs, In apps |
| `glow_speed_scale` | `1` | how many times its own speed the light is told the probe has (0.1 to 20, by tenths): the spot's width by speed, and the brightness and the sparkle where they go by speed, come that much sooner. Hubba's own lever (`../fit.cpp`: `glow_speed`). "speed scale", on Settings' LEDs page under "spot by speed" |
| `light_dim` | `0.2` | how much of its own brightness the light has where it is dim: its "bright" times this, its boost as it is (until 2026-12-13 15:40: that share of the screen's white with no boost, which beside a boosted light was next to nothing). "Dim is" on that page |
| `top_NAME` | `yes` for tools and settings, else `no` | whether the app NAME stands on the Light skin's first list itself, or in its folder. Settings, Desktop, Top menu |
| `body_count`, `body_edges`, `body_size`, `body_speed`, `body_trails`, `body_pull` | `3`, `open`, `2`, `1`, `on`, `1` | the 3 Body app's own (its corner's page, `settings.py --page body`; `dream.py`: `WISHES` has each one's values) |
| `dream_after` | `300` | seconds with nobody at it (no probe, mouse, key or control) before the quiet picture comes: [dream.py](dream.py), three bodies of different colours falling round one another under their own gravity, each with a fading tail (the three-body problem: no two runs alike; a new system when one is thrown out, or after four minutes), a few faint stars, some 220 pixels lit and 4 % of a core, where the desktop lights most of the panel for hours. It goes at the first move or key and what was there is there again. `0`: never. Settings: "Dream after" |
| `sleep_after` | `600` | seconds with nobody at it, and the device not moved, before it SLEEPS: the panel's supply goes off through its relay (`panel off` in the `say` file; Hubba's `panel_sleep` in `../board/link.h`) and the board stays up. The first use brings it back with the dream ended: the wand, the drum, the ball, a button, a key, the device picked up (the tilt sensor's `down` more than `moved_g` from where it lay), or a computer plugged in. For its first 3 s asleep nothing wakes it (the wand that tapped "Sleep now" is still leaving). `0`: never. Settings, Desktop: "Sleep after". **The menu's Sleep now and the case's button sleep and wake the real panel (seen 2026-12-26; the supply switch is a MOSFET since that day: mosfet-switch.html). The sleep that comes by itself after this time has not been watched on the device** |
| `off_after` | `3600` | seconds after that (after the last use, where it never sleeps) before the board powers itself off: `power off` in the `say` file. Not with a computer on the USB socket, whatever `desk_mode` says: an ssh login or a build may be going on. Counted through the dream and through Hubba's patterns too (until 2026-12-26 the clock stood still while a pattern had the panel, and with `dream=hubba` the board never powered off). `0`: never. Settings, Desktop: "Off after" |
| `desk_mode` | `off` | on: with a computer on the USB socket it does not sleep (Kevin: "desk mode, where if it's plugged in it stays on"). off: it sleeps there as anywhere. **Off unless he sets it, against his "by default it should always be on when it's ... plugged in"**: the end of this row is why. **A charger cannot be seen** (nothing on the board reads one), so on a charger it sleeps and powers off as on the cells. And the panel is fed by the cells: on the night of 2026-12-26, a computer on the socket and the dream showing, they were flat by morning. Settings, Desktop: "Desk mode" |
| `moved_g` | `0.08` | how far (g, on any one axis: some five degrees of lean) the tilt sensor's `down` must go from where the device lay to count as moved. Not on a Settings page. Never tried in a hand |
| `cells_low` | `0` | `0`: never. With a figure (say `3.2`), the cells' volts (the tap on P1.21, `battery.py`) under which the panel is put out, whoever is at it: the mean of half a minute's readings; a use brings it back for a minute at a time. Not on a Settings page. **Off as it comes: how far a bright picture pulls the cells down has not been measured, the tap's scale was set against his meter the same day (`battery_times=2.05` in his file: within 20 mV on battery and on charge)** |
| `ball_map` | `udlr` | the trackball as it is soldered: for each of its four lines in `../toy_pins.h`'s order (the ones called up, down, left, right), the way it really is: `u`, `d`, `l`, `r`, or `-` for a line that is none. Settings, Controls, Ball set-up writes it |
| `click_a`, `click_b`, `click_step`, `click_drum`, `click_roll`, `click_ball`, `click_tap`, `click_ask` | `both`, `both`, `main`, `both`, `off`, `both`, `main`, `main` | which of the clicker's two relays plays each kind of click: `main` (the first relay), `soft` (the second, softer one), `softer` (the second, every pulse `click_short` milliseconds: 1 to 60, 3 as it comes, the page's last row "Softer ms"; a kind on `soft` is in for `click_long` milliseconds a pulse: 1 to 60, 12 as it comes, the row "Soft ms", since 2026-12-27; since 2026-12-26, Kevin: "an even softer click for the ball by pulsing for a shorter duration"), `both`, `off`. The kinds: A going down, B going down, a detent of the drum, the drum's own press, the ball rolling (a click every 40 ms at the most), the ball's press, the wand's tap, whatever an app asks. Settings → Clicks; a change is said to Hubba at once and that click played (`probe.py`: `click_relays`, `click_lines`; `../click.h`). (`click_press` and `click_ab`, of the first hour of 2026-12-26's menu, are read by nothing now) |
| `ball_top` | `left` | the picture's top the ball's lines (`ball_map`) are right at; while the picture's top is the other one (Rotation, Auto rotate) each line goes the other way. Settings, Controls, Ball set-up writes the top it was run at. `none`: never turned. Wrong at both tops: the other word (`desk/set ball_top right`) |
| `controls_top` | `none` | the drum only (until 2026-12-27 the ball as well). `none`: its clicks are never turned with the picture. `left` or `right`: the picture's top they are wired for; while the picture's top is the other one they go the other way. Not on a Settings page: `desk/set controls_top left` |
| `click_fast` | `6` | how many milliseconds longer the ball's roll clicks at the fastest roll than at a slow one (`../toy.h`): 0 to 30; `0`: every roll alike. Settings, Clicks, "Fast roll +" |
| `probe_rezero_again` | (Hubba's own: 60) | seconds from one zero taken by itself to the next, with the probe in its holder or away (`../fit.cpp`: `dock_again_s`); `0`: the first only. Not on a Settings page |
| `ball_turn`, `ball_speed` | `0`, `1` | the trackball: quarter turns from its directions (after `ball_map`) to the picture's, and pixels a step |
| `ball_glide` | `0.5` | the trackball's steps come in clumps worth 3 to 10 pixels: the pointer is paid them a picture apart, each time all but this share of what is still owed (a jump of ten pixels goes 5, 2, 1, 1, 1). `0`: all at once. Settings, Controls, "Ball glide" |
| `tilt_turn` | `4` | how the tilt sensor's chip lies behind the panel, 0 to 7 (`../tilt.h`: 4 to 7 on the back, by quarter turns). Hubba's `tilt=` |
| `fit_sense` | `4` | 1 to 5: how weak a field Hubba's fit takes for a magnet (Settings: "Sensitivity"). Each step is a pair, in `SENSE` of [probe.py](probe.py): the field two sensors must read (0.12, 0.08, 0.05, 0.03, 0.02 mT) and how much weak readings are averaged over rounds to make that safe (none, to some sixteen rounds: a sixth of a second behind). Strong readings are never averaged. With the sixteen TMAGs behind Testolomew's locator (2026-12-12) the averaging is the locator's own and the second number is not used; and the field is never under 0.025 mT, so step 5 is 0.025 |
| `fit_present`, `fit_smooth` | none | by hand, in place of what `fit_sense` gives: the field in mT, and the least share a new round has in the readings (1: no averaging) |

`deskd.py` hands these to Hubba as the file `/run/hubba/fit` (with `floor=`, a height in mm
under which Hubba refuses a fit: 0, none, unless `fit_floor` is set by hand; a floor of 10
refused real touches, the probe rests at z 7 to 10). Hubba reads the file whenever it is a
new one, so the levers hold through a restart of Hubba.
**Tried on 2026-12-12** against sixteen minutes of the real sensors with no magnet (noise
0.019 mT a reading): steps 1 to 3 never took noise for a magnet, step 4 did in 0.16 % of the
rounds and step 5 in 0.4 %, and none made a fit of it.

**Brightness.** `level` is the panel's brightness while the desktop shows: how bright the
screen's white is, as Hubba's level with the gain low. Since 2026-12-13 (Kevin: "brightness
should actually control the panel brightness") Hubba makes the desktop's frames at a level of
the desktop's own: that level, times the probe's light's boost, and the picture is scaled
down only by the boost. So the panel itself is turned down or up, light and all, and a
boosted light really is so many times the screen's white (it was held to the menu's own
brightness before, three times the screen's at most). The Settings app's steps are 1024 to
196608, shown as 4 % to 800 %: 100 % is what Hubba's own saved level and gain make (8192,
high: what its patterns show at), and 800 % is all the panel's chips can do at that gain
(Kevin, the same evening: "it should go higher than that"; and no page that asks first).
Where Brightness times boost is past the chips' range, the boost is what gives. The saved
settings are never changed, and Hubba's patterns, once the Hubba app has the panel, are at
them as they always were. A desktop lights the whole panel, and the panel's supply sagged
at three times the default brightness (HANDOFF.md): **a mostly white screen draws as much
more as the figure says, and nothing over 67 % has been seen.** The start-up picture is
held to 4096 whatever the setting.

**The knob is the Brightness too** (2026-12-26; Kevin: "the setting should follow the knob
unless I override it in the menu"; `../desk.h`: `knob_room()`). The brightness knob's whole
turn is the setting's whole range, 1024 to 196608, and **whichever of the two was moved last
has the say**: a turn of the knob takes it, a change of Brightness in Settings takes it back.
**At a start the knob has it** (2026-12-30; Kevin: "on boot we should always take the
brightness from the knob"): for eight seconds the knob is not listened to (its reading
settles), and from then the brightness is where the knob stands, so a knob left at its top
is 800 % from the start. The level the desktop hands over as it starts is not a change of
the setting and does not take the say back. (Until that day the setting had it at a start.) With no knob wired
(the reading is believed gone only after three seconds of it) the setting stands. Hubba
writes what it shows and who has the say to `/run/hubba/level` ("LEVEL knob" or "LEVEL
setting"), and Settings' Brightness row shows that, to the nearest step; Settings tells
Hubba a change at once with `level N` in the `say` file. The knob's two ends are dead
zones (`../board/Arduino.h`: `knob_low`, `knob_high`, or `HUBBA_KNOB_ENDS="LOW HIGH"`), so
both ends are reached; the top was read at the knob (about 4000 of 4095), **the bottom is a
guess**: Hubba's status line "knob" says what it reads there. **Checked by `../check_desk`,
and seen in the status file with the knob at rest (two starts, the knob at 3989 and at 2510
of 4095: the setting's 49152 stood both times). A turn by hand while it runs has not been
watched.**

**Dim colours.** Under the budget the picture's darker colours come out weaker on the LEDs
than on a screen: seen through the desk camera at 4096, the mark's purple and blue stripes
and anything dark grey nearly went under while white text was plain. `contrast` under 100
lifts them; the apps' own text is black or white for that reason.

**Which way up.** `top=left` is how the panel stands on Kevin's desk (he said so; his desk
camera shows it upside down).

## USB host

**Not tried with a real keyboard or mouse: nothing was plugged in.** What is known:

- The USB-C socket is the board's device port (the Mac's serial port and network): it cannot
  be the host while the Mac is on it. The device tree gives it `dr_mode = peripheral`.
- **The second USB port, on header P1, is already a host port** (`dr_mode = host`; Linux shows
  its root hub as bus 1). A USB-A socket wired to it should take a keyboard, a mouse, or a
  hub with both. From BeagleBoard's expansion tables for the PocketBeagle 2:

  | USB-A socket | Header pin | BeagleBoard's name |
  |---|---|---|
  | D− | P1.09 | USB1.D− |
  | D+ | P1.11 | USB1.D+ |
  | GND | P1.15 | GND |
  | 5 V | see below | |

  BeagleBoard's pages do not say where the socket's 5 V should come from, and show no ID
  pin. The candidates are P1.07 (`VIN.USB`, on the original PocketBeagle the USB-C socket's
  5 V) and P1.05 (`USB1_VBUS`); P1.03 is `USB1_DRVVBUS`. **Look at the PocketBeagle 2
  schematic before wiring the 5 V.**
- The parts inventory lists no USB-A socket or breakout.
- Whatever keyboard or mouse Linux finds is passed on: `deskd.py` reads every
  `/dev/input/event*` as it appears. This was tried with a keyboard and mouse made of
  software (`check_usb.py`).

## How fast it answers

Measured on the board with [latency.py](latency.py) (a pretend probe's lines into `deskd.py`,
each stage timed on the board's one clock; the panel stage is Hubba's stamp of the picture it
has sent) on 2026-12-12, the board otherwise idle, the Light skin, Kevin's 20,000 kbit/s
(a picture is 11.7 ms of sending), `fps` 90:

| What | the X picture | on the panel |
|---|---|---|
| the pointer to another row of an app's list (Settings, Files): the row's colours | 8 to 10 ms | 23 ms (worst 37) |
| the same on the home list | 14 ms | 27 ms |
| a touch on a row: its bar | 2 to 8 ms | 19 to 23 ms |
| a touch on a word of the home list: its bar | 8 to 9 ms (was 51: the app was started first) | 22 ms |
| a tap that opens a page of Settings (Tracking: Hubba is asked for its list) | 58 ms | 72 ms |
| a tap that opens an item's editor | 30 ms | 46 ms |
| a tap on the title's "<": the app gone | 23 to 57 ms | 37 to 66 ms |
| an app started from the home list | 0.65 to 0.75 s; 0.20 to 0.31 s with `warm.py` (a test display) | |

Of the 23 ms: `deskd.py` has the pointer there in 4, the list has drawn in 4 to 5 more, and
Hubba takes 13 to 14 (its look at the screen every 4 ms, and the sending). Hubba's own part
does not go under the sending time; a higher data rate is the only lever on it.
`fps` holds how many pictures a second go out when the screen keeps changing (counted:
30.2 a second at `fps` 30 with the pointer moved a hundred times a second, 1 a second with
the screen still), and one turn is always kept back, so the first change after a pause goes
out at once whatever `fps` is. Diagnostics' Panel page shows the pictures counted in the
last second ("frames 30/s (most 30)"); it showed 1000 over the last gap, "76.9/s", before.

Not measured: anything with the real probe in the hand (its lines come 60 a second, so up
to 17 ms more before the first stage), the Mac skin, and a slider's step on the panel (on a
test display 19 to 37 ms, most of it the settings file written and read again).

## How it is built

```
 USB keyboard, mouse ─┐                                   ┌─ mlvwm (the Mac skin's windows, menu bar)
 (/dev/input/event*)  ├─► deskd.py ──XTEST──►  Xvfb :0  ◄─┼─ apps
 Mac: tools/desk.py ──┘   + probe.py           135×160    └─ deskd.py (icons or the Light skin's list,
   │ serial: "hid ..."       ▲                    │                     the on-screen keyboard)
   ▼                         │ /run/hubba/input   │ /run/hubba/x/Xvfb_screen0
 Hubba (hubba.cpp + ../desk.h) ───────────────────┘ ──► dimmed, then turned with every picture ──► the panel
   ▲        └─ the magnet's place, "f X Y Z OK ERROR", sixty times a second
 16 TMAG sensors ─► ../fit.cpp
```

| Piece | What |
|---|---|
| `Xvfb` | the X server. It has no screen of its own: it keeps its picture in a file, `/run/hubba/x/Xvfb_screen0` |
| [../desk.h](../desk.h) | Hubba's part. While the file `/run/hubba/desk` exists, Hubba shows that picture in place of a pattern: copied into its own upright picture, dimmed to the budget, sent whenever it changes (about 80 frames a second at the most). It also hands the Mac's `hid` lines to `deskd.py`. `../../src/main.cpp` has one hook for it, compiled out everywhere else |
| [deskd.py](deskd.py) | the mouse and keys into X, from USB devices, the Mac and the magnet probe; the on-screen keyboard; the Mac skin's icons; the whole of the Light skin |
| [calibrate.py](calibrate.py) | the calibration: crosses to rest the probe on, the map, the glass and the strength solved from the holds. `python3 calibrate.py --check` |
| [latency.py](latency.py) | how long the desktop takes to answer the probe, stage by stage: a pretend probe moved or touched down, and the X pointer, the X picture and the panel timed on the board's clock (`python3 latency.py hover 40,33 40,59`) |
| [warm.py](warm.py) | the Python apps (Settings, Files, Diagnostics) started as copies of one process that has Python, the X library and its fifteen extension modules loaded already. `deskd.py` starts it and writes it an app's name. A start was 0.65 to 0.75 s from the touch to the window, of which 0.21 s Python, 0.47 s `import Xlib.display`, 0.22 s the extension modules it loads at every connection; warm it is 0.20 to 0.31 s (the test display, 2026-12-12). A changed `.py` in this folder is seen at the next start: that app comes the slow way and the process begins itself again. `python3 warm.py --check` |
| [testolomew.menu](testolomew.menu) | Testolomew's whole Settings menu, a line an item: page, label, kind, least, most, step, unit, the choices' names, the help text. NOT written by hand: `make menu` in [../testolomew/](../testolomew/) builds Testolomew's own `settingsMenuBuild` and prints its table (`menudump.cpp`). `settings.py` makes its Tracking, LEDs, Colors and Tools pages of it. Run `make menu` on the board again when Testolomew's menu changes |
| [probe.py](probe.py) | what makes a mouse of the magnet's place: where the pointer goes, the steadying, the touch and the dwell. `python3 probe.py` checks it |
| [diag.py](diag.py) | the Diagnostics app |
| [listapp.py](listapp.py), [settings.py](settings.py), [files.py](files.py) | a list of rows in a window, and the two apps made of it. Each has `--check` |
| [art.py](art.py), [art/](art/) | on the Mac: the logo pictures and `boot.bin`, from the two logos in `art/` |
| [set](set) | writes a setting |
| [mlvwm-src/](mlvwm-src/) | [mlvwm](https://github.com/morgant/mlvwm), the Macintosh-Like Virtual Window Manager, as fetched on 2026-12-11. Two headers changed so the build can name a lower title bar (11 pixels, not 20); the menu bar is its own 20. Debian has no package of it. The Mac skin only |
| [mlvwmrc](mlvwmrc) | its settings: the Mac OS 9 theme of [mlvwmrc](https://github.com/morgant/mlvwmrc), with small fonts. `pixmap/` has that project's window-list pictures and the Jumperless mark |
| [session](session) | starts all of it, and the start-up app. It reads the settings file a line at a time for the eight names it goes by (it used to run it as shell: a bracket in a value stopped every start), takes `probe=off` out of it, goes at once if an X server already answers, and watches the input program: when that ends, the X server is stopped, the script fails, and systemd starts all of it again. After a failure the panel keeps the last picture (the file `desk` stays, `desk-failed` beside it); told to stop, it goes back to Hubba's patterns. Begun again (a failure, or a setting that needs it) it holds the panel dark, the `desk` file's brightness at 16, until the new desktop is ready: the window manager paints the whole screen in a black and white weave first |
| [guyghtos.service](guyghtos.service) | runs `session` at every start of the board, as the board's user, on cores 0 and 2 (Hubba's frame and scan threads keep 1 and 3), and again whenever it ends (`Restart=always`) |
| [../../tools/desk.py](../../tools/desk.py) | the Mac's end |

The files in `/run/hubba` are the whole interface, so each can be tried by hand:

| File | |
|---|---|
| `desk` | exists: the panel shows the desktop. Gone: Hubba's patterns. Its text is `<level> <left or right> <contrast>`, read ten times a second |
| `say` | lines for Hubba from the board: `next`, `osd j` (a key of the on-panel menu: `j k J K l L h`), `boot over`, `reboot` (the board, begun again: Settings' Reboot; Hubba is root and the desktop is not), or `name=value` as `knob.py` sends |
| `input` | `deskd.py`'s socket: the Mac's events (`m X Y`, `r DX DY`, `b N 1`, `k NAME 1`, `kbd`), from Hubba the magnet's place, `f X Y Z OK ERROR` in mm, sixty times a second while there is a fit (ten without one: `../desk.h`, `probe()`), while a sensor answers, and the controls' (`roll U D L R`: the steps of each of the ball's four lines, `home`, and the same `b` and `k`) |
| `pointer` | what `deskd.py` makes of the probe, ten times a second: `x y z ok px py down` |
| `tmag` | the sixteen sensors, as Hubba reads them |
| `controls` | every control, a line each, a tab between: its name, pins, what it reads now, how often it has moved (`../toy.h`) |
| `tilt` | `X Y Z N`: which way things fall, in g, in the picture's axes (x right, y down, z out of the panel), and the shakes counted; 25 times a second while a tilt chip answers, gone when none does |
| `x.pid`, `again` | the X server's process; `set ... again` makes `again` and stops that process, and `session` begins anew |

Choosing a pattern any other way (`knob.py pattern=life`) also ends the desktop; `desk on`
brings it back.

## Setting it up again

On the board, in `~/Hubba/Beagle` (after `make push` from the Mac):

```
sudo make desk-packages        Xvfb, fonts, xterm, python3-xlib, the X headers (needs the internet)
make desk                      builds mlvwm (half a minute)
make                           Hubba itself
nice make -C testolomew        the Testolomew app (some three minutes; `make push-testolomew` on the Mac first)
sudo make service              Hubba at every start (as before)
sudo make desk-service         the desktop at every start
sudo make no-desk-service      ...and not: the panel is Hubba's alone again
```

**The internet for the board, through the Mac.** The board has no network of its own. On
the Mac: `ssh -N -R 1080 GuyghtPhone@<board>`, which gives the board a proxy on its port 1080. Then
on the board: `sudo apt-get -o Acquire::http::Proxy=socks5h://127.0.0.1:1080 -o
Acquire::https::Proxy=socks5h://127.0.0.1:1080 update` and the same options on `install`.

## What is checked

| Check | Where | What it shows |
|---|---|---|
| `make check` (`check_desk`) | Mac and board | on the model of the PRUs: the upright picture reaches every chip output it should, with its top at either edge (the fast encoder against the slow reference one and a formula written out in the check); the picture read back is the panel's shape; Hubba starts in the start-up pictures and not a pattern, they are no brighter than the budget, and their timetable is right; a made-up screen file is shown and dimmed to the budget; the contrast lifts a quarter blue to a half and leaves full red full; the level and gain are untouched; a `hid` line from the computer reaches the input socket and is answered; `desk off`, `next`, the menu keys (`osd l`, `osd h`) and a pattern chosen by other means each do what the tables above say; a made-up magnet over sensors made of software reaches the input socket at the right mm |
| `python3 desk/probe.py` | Mac and board | the pixel under the magnet for both tops and the flips; a touch, a slide that stays put, a drag, the lift; one click for a stay; the button let go when the fit or Hubba goes quiet |
| by hand on a second, unseen X screen on the board (2026-12-12) | board | both skins, grabbed as pictures: the tall bar with the Jumperless mark and its menus; the keyboard typed into the terminal (letters, Shift, digits, punctuation, Enter, Ctrl then c); the Light skin's list, its hover colours, the terminal, Diagnostics and Testolomew started by a tap and closed by the line; its Settings; the skin changed both ways. With `fake_probe.py`: the pointer hovered where the pretend magnet was and a touch opened the terminal |
| the same on the real desktop (2026-12-12) | board | the Mac skin's X screen and the picture Hubba holds for the panel, both grabbed and alike; a pretend probe's double tap on the terminal icon opened it; the input program took 6 % of a core for a probe's fifty lines a second; the ring ran dry 0 times |
| the start-up pictures on the Mac's model | Mac | Hubba run with `HUBBA_BOOT=desk/boot.bin`, pictures grabbed through the zoom and the loading picture as it filled, stopping short of full with no desktop; `boot over` in the `say` file, and a minute with no desktop, each handed the panel to a pattern |
| the start rehearsed on the board (2026-12-12) | board | Hubba and the desktop stopped, Hubba started with `HUBBA_BOOT` set, the picture it holds grabbed over the serial port thirteen times: the zoom, the loading picture filling, the sweep when the desktop was started, the desktop |
| two restarts of the board (2026-12-12) | board | Hubba's log: the picture up at 4.9 and 5.0 s, the start-up pictures from then to 24.8 and 25.4 s, "the desktop came"; the second paced by the first's 24 s. The saved settings (`data/eeprom`, `knobs`, `preset1` to `4`) byte for byte as before, `~/.guyghtos` untouched. Stopping the desktop at shutdown took no time (it had taken 90 s) |
| Diagnostics on the real desktop (2026-12-12) | board | started from its icon, its four pages grabbed; the Magnets page showed a pretend probe's mm and pixel as `deskd.py` wrote them; `q` closed it |
| `../test/check_encode.cpp`, `../test/sim_main.cpp` | Mac | the RP2350's build of the same source (no `HUBBA_UPRIGHT`) still passes both, after the changes to `pixels.h`, `automata.h` and `main.cpp` |
| by eye, through the desk camera and `desk.py --grab` | board and panel | Hubba's orientation pattern upright (the F, red top left, green top right, blue bottom left); its on-panel menu opened with Enter, moved with ↓, closed with Backspace, all readable the right way up; Escape brought the desktop back. Colour bars, life with the menu, and rainbow were looked at on the Mac's model only |
| `sudo DISPLAY=:0 python3 desk/check_usb.py` | board | a keyboard and mouse made of software (uinput) move the pointer by the right amount, click, and type |
| by hand, from the Mac over USB serial | board and panel | `tools/desk.py --send`: the pointer moved, text typed into the terminal (with Shift), the apple menu opened, the Hubba icon double-clicked (patterns took the panel), a click (the next pattern), Escape (the desktop back). `--grab` read the picture back. The page's two addresses answered (a picture in 12 ms, an event in 1 ms). The page itself, loaded in a headless Chrome, painted the panel's picture. The icons were tried again after the last change to `deskd.py`: the terminal (a pipeline ran in it) and Testolomew, nothing left behind |
| the page's picture fetched flat out for 30 s (1249 times) | board and panel | the ring ran dry 0 times; one scan stop logged in that half minute; the longest park 0.7 ms |
| by eye, through the desk camera | panel | the desktop on the real panel, colours right |
| by eye, through the desk camera, beside a grab of the X screen (2026-12-12, 08:00 to 08:10) | panel | at level 4096: the Mac skin's icons, labels, pointer and keyboard tab; the Light skin's list with a word in its hover colours and the mark; its terminal with `ls /` typed and the keyboard up; Diagnostics' first page. Each where the grab has it, not mirrored. The top 20 rows of the panel were outside the camera's picture both times: **the menu bar and the Light skin's line were not seen** |
| the wheel (2026-12-12) | board | on the real desktop: wheel and right-button events over the Light skin's Terminal word and its back arrow started and closed nothing; a left click started one terminal and a left click on the line closed it. Before the fix a scroll had started some 55 |
| Settings and Files on a second X screen (2026-12-12) | board | both skins, grabbed: the bar whole with one menu, six icons in two columns; Settings stepped brightness, contrast, the colour and hold-to-click, the file and the `desk` file's text following at once (`6144 left 80`) and the desktop turning teal; Files went up, into folders, paged, and opened a file in `less`, which `q` left |
| `python3 desk/listapp.py --check`, `settings.py --check`, `files.py --check` | Mac and board | the paging passes every row once; a tap is a press and its release on one thing, and a press that left it is nothing; the editor's things are a row high and its buttons 40 across; the slider's sums (a quarter of the track a quarter of the range, a pixel of jitter nothing); a setting steps, holds at its ends or is turned over; hold-to-click's values; which editor each setting has; every line of `testolomew.menu` is nine things and every item of the four pages is a lever of Hubba's, made by hand, or not on Hubba, and only one of them; a folder lists folders first, without dot names, with sizes |
| by hand | board | `startup=terminal` and a restart of the service: the terminal came up with the desktop. The Start menu's items, picked from the Mac, wrote the setting |
| two restarts of the board | board and panel | the desktop came up by itself both times: Hubba's pattern 4.8 s into Linux's start, the desktop's service at 15 s (37 s the first time, when it still waited for the rest of the system), the desktop seen on the panel through the camera |
| by hand, from the Mac | board and panel | the Testolomew icon double-clicked: its View with the made-up probe going round at 28 to 29 frames a second, B held (Home), Escape (the desktop back), each read back with `--grab` |
| `/tmp/hubba-status` over a quiet minute | board and panel | with the desktop showing: the ring ran dry 0 times, the scan parked 73 µs at the most, a frame every 14 ms when the screen changes |

| Paint, Sand, Bricks and the quiet picture on the panel (2026-12-13) | board and panel, a pretend pointer, the desk camera | each started from its icon (Sand, Bricks and the dream as copies of `warm.py`), drawn or played into by lines sent to the input program, and seen on the LEDs: Paint's bar and a rainbow face; three striped piles of sand; Bricks with bricks gone and the score counting; the dream's three comets and stars five minutes after the last touch, gone at the next move. Paint left by one tap on the corner's arrow under the real window manager, the toys by Escape. The dream takes 7 % of a core |
| the controls' lines, the corner arrow, the start script (2026-12-13) | board, a second X screen | `ball`, `b`, `k` and `home` lines sent to the input program: the pointer moved by the ball's steps, turned and scaled by `ball_turn` and `ball_speed`; a press, a wheel click and a key reached the window under the pointer; a probe held still clicked, and did not over a window with `_HUBBA_NO_DWELL`; `home` cut off the app in front (Light), the app with the whole screen (Mac, no window manager running), and nothing when there was none; a full-screen window got the corner arrow and a tap on it ended the app. `session` with a settings file holding a bracket, `colour=zz`, `mouse=x` and `probe=off`: the desktop came up and `probe=off` was gone; a second `session` went at once; `set fps 60 again` began it afresh; the input program killed: the X server stopped, status 1, the `desk` file kept; started again: the file there throughout; told to stop: the file gone |
| the plug pulled (2026-12-13) | Mac | the settings file's writers (`settings.py`, `calibrate.py`, `set`, `session`) put the new file on the card before it takes the old one's place (`settings.py --check` puts, changes and takes out a setting and finds nothing left beside the file); Paint's reader fed 1093 pictures cut short or damaged: each "not a picture" (a black canvas, an empty tile in the gallery), none an error. **The plug itself was not pulled.** |
| the input program killed, and "home" with nothing open (2026-12-13) | board, the real desktop | killed once: systemd started the desktop again (restart counter 0 to 1), `/run/hubba/desk` there in all of 100 looks over 20 s, no `desk-failed` left; "home" at the bare desktop left the window manager running |
| two starts of the board filmed by the desk camera, six frames a second (2026-12-13) | board and panel | the first, 150 s: no frame brighter than the desktop, and nothing to see of the set-up written again every ten seconds; the loading picture all but dark for 18 s (paced for a desktop at 67 s, which a desktop begun afresh a minute into the start before had written; `session` no longer does). The second: paced for 24 s, the picture filling over the ten seconds before the desktop came at 26 s; a desktop begun afresh 59 s in left `boot.seconds` at 25 |
| the board left alone for twelve minutes after a start (2026-12-13) | board and panel | Hubba's log: the scan stood still 16 times in the first 28 s, as at every start, and **0 times from 150 to 750 s** (the quiet picture came on in that time); the ring ran dry 0 times; of 81 set-ups written again, the data clock stood still a moment in 10 |
| the desktop begun afresh, filmed at eighteen frames a second (2026-12-13) | board and panel | before: one frame of the window manager's weave, half the panel white at the desktop's brightness. After the change to `session`: dark for 4.6 s (`desk` says 8192, 16, 8192), no frame brighter than the desktop; the same three figures with the input program killed |
| the main loop kept out of the frame lock (2026-12-13, after Kevin: "the clicks don't always register") | Mac and board; board and panel | `check_desk`, "the frame lock": a thread that takes the lock again and again without a pause, another that asks once: 2.9 s before the lock was made fair, 2 ms after. On the board with the picture changing back to back (79 a second, the rate at 90, no probe): the old program's main loop stood for the whole minute, the mended one never for 1.6 s. With his probe, a minute of taps recorded: no wait of 300 ms between the fit's lines (there had been holes of 14 to 30 s); 48 of 58 landings pressed, nine did not, all nine bottoming at 2 to 3 mm (the height: Limits) |
| the picture's jump every ten seconds (2026-12-13) | board and panel, the desk camera at 18 frames a second | with the set-up written again every ten seconds: a scrambled frame at 12.9 s and 22.6 s of a still picture. With that taken out: 42 s, no frame differing from its neighbours |
| the start-up screen on the panel (2026-12-13, 11:23) | board and panel, the desk camera | a restart of the board filmed at nine frames a second: the log in coloured letters from Hubba's first picture, the mark growing with it, the view through the mark, the desktop; no frame brighter than the desktop. Hubba's log: the picture from 5.2 s to 25.1 s, 330 lines counted. **The camera does not resolve the 4 x 6 letters: how they read is for the eye** |
| the new Sand (2026-12-13) | Mac and board; board, a second X screen; board and panel | `make -C sand check`: twenty checks of the world's rules, the light and the picture. On an unseen screen, driven by xdotool: every material poured, the chooser, the wheel and F3, clear, a shake by F2 and by the tilt file, down turned by the tilt file, Escape (status 0), the no-hold-to-click property; 0.5 to 0.8 ms a step. On the panel, started from its word in the list and drawn in by a pretend pointer, photographed beside a grab of the screen: with the first colours the rock was not there at all and oil and ice were ghosts; with the present ones every material shows |
| the three-body dream (2026-12-13) | Mac and board; board, a second X screen; board and panel | `dream.py --check`; 23 minutes on an unseen screen (200 to 225 pixels lit, 4 % of a core); motion, a key and a button each end it with status 0 and a second copy goes at once; photographed on the panel after it came on by itself |
| Tools (2026-12-13) | Mac and board; board, a second X screen | `tools.py --check` (a tool made, read, found, installed from a folder and from the SDK's `tool/` layout, a version no higher refused, started in its folder with its environment, removed; a wrong `lighttool.toml` said to be wrong, five ways) and `lightsdk.py --check` (the screens' stack with results, the rows, the hooks, the kept store). The desktop itself on an unseen screen, Light skin: Tools in the list of ten, its list (Hello, htop, Manage, How to add one), Hello started from it, its counter tapped from 2 to 4 and kept. **Not tried: `install` from a real git URL (the board has no network here), htop's tool, the Mac skin's two columns of five with it, and any of it with the wand** |
| Sand's icons, names and sources; the list's folders; three columns of icons; 3 Body and its settings; the light app by app; Settings' boost and Reboot (2026-12-13, afternoon) | Mac and board; board, unseen X screens with pretend run folders; board and panel, the desk camera | `make -C sand check`: 22 checks (the icons' cells, the names, the sources and a drain, the light: the worst picture 237 thousandths at the most by the sum, column, bar and the longest name 26). `dream.py --check`: two to six bodies bound, closed edges keep every body on the screen under the heaviest probe, the pull round the edge, the discs, the settings read. Sand by xdotool: every icon, sources, a drain, the eraser taking a source, shake, the bin, F3, Escape (status 0), the names on hover. The desktop itself, both skins: the first list, both folders and back; 3 Body from Games; its corner opening its page, Edges to loop, Bodies to 5, the app following within a second, New system; the `fit` file while Sand (set to dim) had the screen `glow bright=0.1`, after it `0.95` again, with 3 Body `glow on=off`; eleven icons in three columns, every name whole; Settings: LEDs with "boost 1 x", "+" sending `fit glow boost=1.5`, Reboot's Yes sending `reboot`. `check_desk`: Hubba runs the reboot's command at that line. **On the board for real:** `reboot` written to the `say` file as Settings writes it: the board went down that second and was back with Hubba and the desktop up. On the panel: the new list; Sand started from Games by a pretend pointer and photographed, every icon and every thing showing. The same desktop under the Mac skin with its window manager, as `session` starts it: 3 Body from its icon (two taps), `glow on=off`, its corner's page on top, New system tapped twice (the file written twice), "< Back" and the app on top again, left by the corner's arrow, `glow on=on`. 3 Body's pace, counted: 123 frames in five seconds with the pointer still and 124 with it swept (before the frame's time was waited out: 124 and 199). 3 Body on the panel by a pretend pointer, photographed: three discs, their tails, the corner's bars. **Not tried: any of it with the wand** (so not: how well the icons take a tap, the names on a real hover, the probe's pull in 3 Body, the light dim or off under a real probe and whether 0.2 is the right dim, boost raised), **nor the Mac skin on the panel itself** |
| Sand's new things and machines; 3 Body's reset, masses and figures; the arrow that went; Settings' one page; the start's white letters; what the board's time goes on (2026-12-13, evening) | Mac and board; board, unseen X screens | `make -C sand check`: 32 checks, a line each for the wood's fuse, gunpowder along a trail, acid in rock and in glass, lava's glass, gas under a roof, a pulse along a wire, sensor to igniter to gunpowder through a thick crooked wire, a gate opened and shut, a mesh, the belts, a fan's fountain, a pump from pool to tray, the heater and the cooler; the worst picture 223 thousandths at the most. `dream.py --check`: the three reset rules (not while two are on the screen; as soon as one is off it; never), no end by time in the app, the masses' spread and discs by mass, the figures written from the start-up font. On an unseen Light desktop: the first list with Diagnostics; 3 Body with its figures; its corner's page there 0.6 s after the tap (begun as a copy of the app; from its file it was two seconds), closed again, **and the arrow still there two seconds on** (it was not, until `deskd.py` kept its line on top: Kevin could not leave); Settings' first page with no "more" (ten categories at first, which under the Mac skin's window frame was nine and "more": Colors went under LEDs, and it is nine), Panel beginning with Brightness, Contrast and Frames. On an unseen Mac desktop with the window manager: Paint from the menu under the mark is the same `paint.py` with the same bar as Paint from its icon (what Kevin saw as "the old paint" from there was not found). `check_desk`: the start's letters are white. **Not tried: any of it with the wand; the new Sand on the panel** |
| Brightness as the panel's; the top menu; Glow; the picker; Paint's columns and soft brush (2026-12-13, late) | Mac and board; board, unseen X screens; board and panel, the desk camera | `make check`: 138, with the frames' level at the budget, at four times it with the boost at 4 (and the picture at a quarter: the screen's white as before), and a budget of five times the menu's level held to the menu's. `paint.py --check`: what the soft brush follows, a dab's shape, colour laid over colour (toward it and never past it, however faint and however often), the columns' cells; `picker.py --check`: the field, the chips, where a touch lands, 192 thousandths of a white screen's light at the most; `glow.py --check`. On an unseen Light desktop: Paint with its columns; a tool and a colour chosen in them; a soft stroke under a pretend probe that comes down from 30 mm to the glass and up again, faint at its ends and full in the middle; the Feel screen; the picker from "any colour", a colour taken from its field and back in Paint; a replay with the soft stroke in it; Glow black, its X in the corner the pointer came to, left by a touch on it, the desktop's arrow not over it; Settings' Top menu, Bricks put on top. A pretend probe at 10 mm slid from the canvas into Paint's left column and held there: the bar and columns stay, a tap chooses the pen, the picture is written while it still hovers, one undo takes the stroke. Under the Mac skin with its window manager: twelve icons in three columns, Glow in and out by its X, Settings' first page whole, Desktop → Any colour → the picker → the colour kept. **On the panel:** the new `hubba` started with the same list showing before and after, photographed: the picture as bright as before to the camera (mean 66.8 and 65.9), Hubba saying "the frames at level 20480: the probe's light up to 7.5 times the screen's white"; the board begun again by the `say` file's line and filmed: the log's letters white (152, 156, 157 of 255 to the camera), the mark growing over them. The ADC's interrupts: 1,121 a second (2,522 before). **Not tried: any of it with the wand** (so not: the soft brush under a real probe, how the columns' 12 by 11 cells take a tap, the light really at 7.5 times the screen's white, Brightness above 33 %) |
| The sparkles as Hubba's own, their page; Paint's folders and feel; Sand's brush over what is there (2026-12-13, 21:43 on) | Mac and board; Mac, pictures of the light; board, an unseen X screen | `make check`: 141 on the Mac, `check_desk` and `check_tmag` passed on the board for each of three builds; `settings.py --check`, `paint.py --check`, `make -C sand check` on both. The sparkles as pictures made by `glow_round` with a made-up probe (his levers; sparkle 5; every lever at its end, where two faults of the first try showed and were mended), and timed on the board with nobody there. Paint on an unseen screen with pretend folders: each folder opened by the pointer, a tool, a colour, a size and a feel chosen, the names on the top line, the panel closed by moving off, four soft strokes under a pretend wand that differ as the feel says. **Not tried:** any of it with the real wand; the sparkles on the panel by anyone but Kevin; Sand's two changes on a screen (its check only); the Sparkles page of Settings on a screen (its rows by `--check`, the levers through the `say` file) |
| One LEDs page; Glow's corners to it; the light's speed scale and wider ranges (2026-12-13, 17:43 on) | Mac and board; board, unseen X screens; board and panel | `make check`: 138. `settings.py --check`: every lever of Testolomew's two pages of the light is in the page's order with Hubba's three, and the order holds whatever order they come in; a range of 401 values listed as 83, what is set found in it, a shorter range whole; `glow.py --check`: a way out and a way to the settings on each side, each mark inside its box. `check_desk` and `check_tmag` on the board. On an unseen Light desktop: Glow, the sliders in its top right corner, a touch on them, the LEDs page (all four screens of it read: the order above, "In apps", "10 not on Hubba", "Defaults" at its end), its Back to Glow; again from the bottom right corner and back by the line's arrow, Glow still there; the X at the bottom left, the list. Under the Mac skin with its window manager: Glow from its icon, the sliders, the page in its frame under the menu bar, Back, Glow over all of the screen again, the X at the top left, the desktop. **On the panel:** Hubba started on the new build with the wand away; its list of the light says `spot_by_height` and `spot_by_speed` 0 to 40, `speed_scale=1` 0.1 to 20, `sparkle` 0 to 30, his own values as they were, the frames' level as before; `speed_scale` set to 2 and back through the `say` file, listed so each time. On an unseen Light desktop once more, after the page's opener moved to `probe.py`: 3 Body's corner to its settings and Back to it; "spot by speed" opened from the LEDs page, 3.4 on its slider. The LEDs page's reading of Hubba's list, 28 times as the page does it each second: 519 ms on the board before it was kept, 15 after. **Not tried: any of it with the wand, nor any of the new range on the LEDs, nor a speed scale kept in the settings over a start of Hubba (a line of the kept levers is made for it, as for the others)** (what a sparkle of 30 or a spot by speed of 40 looks like, and what the supply makes of it) |
| Circuit (2026-12-25) | Mac and board; board, an unseen X screen; his page in a headless Chrome on the Mac | `make -C circuit check`: `check_kit` (a white screen through the governor is 248 thousandths, all of it alike; the numbers as written; a tap is a press and its release on one tile, row or button; every tile on a page once; every row of a paged list shown) and `check_circuit`, 31 lines: **the sum against answers known beforehand** (a divider, 7.5 V; a capacitor through a resistor, 3.156 V at one time constant for 3.161; a coil and a capacitor ringing at 1591.2 Hz for 1591.5 and not dying; a coil's current; a sine's peak and rate; a diode on its curve and the resistor's line at once, a zener holding 5.61 V; an NPN at a hundred times its base current; a MOSFET in its three regions; an op-amp's gain of two and its rail; a NAND latch that sets, holds and resets; switches, a potentiometer; twelve unknowns with rows to swap, to 1e-15), the 555's 13.83 Hz for 13.85, a counter and a flip-flop that halves its clock, a transformer's 4.99 V of 5, a lamp cold and hot, a spark gap, a sweep, named nodes; **the file** (numbers as a browser writes them; twelve lines of his read and written back the same, a part not known among them); **the app driven as a pointer drives it** (a resistor drawn a pixel off the grid; undo, redo; the circuit on the card and there at the next start; the mover, the remover; a switch thrown; a value set through the list and the editor; a scope added, in the file, removed; all 60 kinds on the screen of parts, each written and read back the same; the view's rows are the file's flags; save, the link page beside it, open, delete with a second tap; **all 41 examples: every part known, no post joined to nothing, 5000 steps without an error**; an unsolvable circuit said in orange on the bottom line; Escape; the pointer swept while it runs; **400 spoilt files** (letters changed, words dropped, numbers of eleven figures) each read, run, drawn and written back the same twice, **and 6000 events of a pointer gone mad**: run under the memory checker when written, 4000 files and 60,000 events, which found a number too large for an int, a two-way switch thrown to a third way and a step halved for ever, all mended); **his XML**: what his page exported for the sheet of all 60 kinds and for a sheet of changed values (`circuit/his-page/`), read back as sent. The worst picture of any screen: 91 thousandths of a white screen. On the board the same check passes (a transistor amplifier's step 6.5 microseconds for the Mac's 0.5). **On an unseen X screen on the board** ([../first-run/try_app.sh](../first-run/try_app.sh), with a folder of its own): started, swept, the menu, Examples, Transistors, the astable with its two scopes, a resistor drawn, the screen of parts, a name beside the column, left by Escape with status 0 and the circuit kept. **In his page**: `https://www.falstad.com/circuit/circuitjs.html?cct=` and an example, loaded in a headless Chrome with a profile of its own and photographed (`circuit/shots/in-his-page *.png`): the astable (its two scopes' square waves there too), the relaxation oscillator (oscillating, both scopes drawn), the CMOS inverter, the gates, the rectifier, the 555 (oscillating), the counter, the flip-flop, the transformer (4.995 V there, 4.99 here), the lamp. **And asked, not only photographed**: his page taken through a relay on this Mac so that a test page may look into its frame, a sheet of all 60 kinds sent in and its own `CircuitJS1.exportCircuit()` read back: **60 parts for 60 lines, each the kind and the values that were sent** (so every kind's line is one his reader takes), and **what it gave back was XML**: his page no longer writes the lines of words. **Not tried:** (his own example files: the next row;) a file saved by a person from his page's menu (the XML read here is what its export call gives, which is what his menu's Save and Export use by his source); the JK and T flip-flops' pins beyond their places in that sheet; any of it with the wand or on the LEDs |
| Semi (2026-12-25) | Mac; board (built, its bench, an unseen X screen); his page in a headless Chrome on the Mac | `make -C semi check` on the Mac, 45 lines, about a minute: **the step against known answers** (a ring of metal: twice the source, twice the current, and the current the conductivity and the field make it; doped silicon as painted: n p = ni squared to 2e-13; **a PN junction at rest: 0.4378 V for the formula's 0.4376**, the field from N to P; a wave at 1.0011 of c in vacuum and c / 5.006 in a dielectric of 25; the absorbing boundary leaves 3e-6 of a packet, the conducting one 0.93; charge kept in a closed box; four worlds of random boxes of every material for 3000 steps: every number a number); **the file** (a world of 256 written and read back, every cell and all fourteen arrays the same; a world of 128 in the middle of his 256; a file made by hand with Java's numbers, nulls and unknown keys; all 21 kept examples bit for bit what their builders make); **every example held to its name from its kept file with no step of rest** (the diode 0.0198 A forward and 2.5e-8 A back; the NPN's collector 5.8 times its base current and the PNP's only 1.6; the MOSFETs on and off by their gates; the JFET 11 times less when pinched; the LED's light at its junction; the rectifier's load current one way for both; the shield's 7 V/m inside for 27,500 without it); **the app** (every icon chooses what it says and is named on hover; strokes, fill, line, replace, eraser, select and move, the probes, text; a switch opened and a source's strength set; pause, a frame's step, every view a number in every cell; the menu; save, open, delete by a second tap; the design kept by a child and on leaving; the light: every material's colour has a part of 120 or more, the worst picture 147 thousandths before the governor; nothing to tap under the desktop's arrow or its keyboard tab). **On the board** (2026-12-25, 04:15, final build): `semi --bench` on the desktop's two cores: a step 3.1 ms empty, 6.5 ms the diode, 10.8 ms the MOSFET, 16.1 ms the diode at 256; the potential 5.5 ms; a picture 3.6 ms with a view, 0.4 ms when only the pointer moved; the app 102 steps a second with the diode (40 before the helper's second round: one sweep for the fields, constants not read in empty space, the picture kept between frames). On an unseen X screen there ([../first-run/try_app.sh](../first-run/try_app.sh) `semi`): a picture at once at the start, the menu, Examples, RC Circuit running with its probes reading (70 mV rising to 239 mV, 436 mA falling to 315 mA), a view from the tiles, a stroke of metal, a name beside the right column, the design kept, left by Escape 1.7 s after it. **Hubba's status over 75 s of it running there: the ring ran dry 0 times (11 before and after), the fit 97 rounds a second, the timer 0.10 ms late**: it is the compiles that starve the LEDs, not the app. `-O3 -mcpu=native` made a step 7 % quicker: not taken. **In his page**: a file written here served to this Mac alone and given to `brandonli.net/semisim/simulation.html?file=`: the PN diode (in the middle of his grid, I = 27.43 mA, the ground, V = 466 mV, the description, the views and step size as saved, running), and after the second round the kept N-MOSFET example (its two voltage probes, I = 93 mA, running) (`semi/shots/in-his-page *.png`). **Not tried:** a file of HIS read here (none was fetched; the reader was tried on this program's own files and on one made by hand); his page's own Save file opened here; the whole of the check on the board: begun there at 04:22 and not over at 04:50 (`/tmp/check_semi.txt` there, gone at the next start of the board; a watcher stops it the moment the wand comes back): 24 lines had passed and **two had failed that are no fault**: its bar for a step's time is sized for the Mac (7.3 ms there), and only 4 of the 21 kept example files are TO THE LAST BIT what the board's own compiler works out (all 21 load at rest, which is what matters): the Mac's clang and the board's g++ fuse multiply-and-add differently, and the check built on the Mac with `-ffp-contract=off` fails that one line alone, 0 of 21; 256 on the board beyond the bench; any of it with the wand or on the LEDs. **Known to be off:** the PNP's gain is poor (1.6); the JFET does not pinch off fully; a lightly doped junction in a thin bar reads 0.25 V for the formula's 0.36; plain metal on doped silicon is a barrier, not a contact (his model: low-W metal on N, high-W on P); an open switch written here loads closed in his page (his loader's rule); a guard of the helper's in the step (no edge passes more than a quarter of a cell's carriers in a step), without which a high-W metal on P+ ran away at his full step size |
| the drum's mark and push (2026-12-25) | Mac; board, an unseen X screen | On the Mac, a line in each check (`check_kit`, `check_circuit`, `check_semi`, `check_sand`, `paint.py --check`, `probe.py --check`: all pass): the mark two clicks on from the tapped icon, shown at 0.4 s and gone at 0.6, the push taking the marked icon also once the mark has gone, OK still doing its own thing, the lists' and tiles' marks, and `drum_push` (a tap of KP_Enter in an app that asks, the A button anywhere else). On the board, `first-run/try_drum.sh` on an unseen screen, each of the four apps through its launcher with a folder of its own: three clicks ring an icon (42 pixels of the mark's yellow; Paint a box of 74), gone 0.9 s later, shown again by the push with the icon taken, five clicks back on a bar's icon, left by Escape with status 0; and Circuit worked with the drum and its push alone from its menu to one of Falstad's examples | **the push from the real button (Hubba does not read it: its pin is not known), and so `deskd.py`'s part of it on the device**; whether X repeats a key that is held (the desktop sends a tap, so it does not matter there; a keyboard's keypad Enter held would); the drum on a list while a wand moves the pointer (both move the list's mark); Circuit's bar has eight icons now, 15 pixels each where they were 20; nothing of it with the wand or on the LEDs |
| Circuit, his examples (2026-12-25, later) | Mac; his page (falstad.com) in a headless Chrome on the Mac, through `circuit/his-page/relay.py` | **Every example of his menu whose parts are known here, run in his page for 1000 of the file's steps and here to the same time, the voltage at every post of every part compared**: 243 within 2 % of the circuit's largest (the furthest 1.9 %, the AM detector; most to nine figures) and, in every simple two-ended part, the current within 2 % of the largest: those are the ones the app carries. **Drawn whole on the panel's screen, 140 of the 243 come out at under three eighths of his size (the smallest at an eighth): they are his drawings, made for a monitor; the bar's plus and minus make the circuit larger and smaller (the drum did until later that day: it moves the mark now) and the hand moves it.** The brightest picture of them is 44 thousandths. `make -C circuit check` (32 lines now, all pass on the Mac) holds each of the 243 to his page's answers (`his-page/answers.txt`) with no network, and opens the folder of folders in the list. **What his page showed wrong here, put right** (each then agreeing with his page): a slider's rail run as noise in 20 of his examples (his older files' wave 6), the slider's hundred places, three-level logic inputs, the 555 (the state a file gives it, its ground pin, its output's one ohm), the two-way analog switch's control post on the wrong side and both switches' pulldown, his 1 pS across a transistor's junctions, saturating cores, a transformer's reversed winding, his page's loss of a grounded transformer's stored currents | pushed and built on the board later that morning, where the drum alone opened his LRC Circuit on an unseen screen and it ran; the check there was started and not waited for; **nothing of it on the panel**; the 123 left out (109 for parts not here; a MOSFET's body diode and terminal, his transistor models, MOSFET capacitance are not here; three whose voltages are his page's and a current is not); a counter keeps a file's count in his newest source and not in his page, and this goes by his page; the list of 44 folders is four pages on the panel and has not been seen there |
| Semi, his files (2026-12-25, later) | Mac; his page (the copy in `reference`, served to this machine alone) in a headless Chrome on the Mac | **His 24 example files read here**: every cell what painting its material makes it here (68 dielectric cells of his DRAM cell hold his older permittivity of 5: kept), and **the probes read here what each file says they read in his page when he saved it** (34 voltages within 1.6 mV, most to a microvolt; 16 currents to seven figures): two lines of `make -C semi check` (47 lines now, all pass on the Mac). **His page and this program stepped 3000 steps on each of his files**: where there is current, voltages agree to a microvolt or so (33 uV at the worst; the ring oscillator to 1.6 mV of 1 V) and currents to half a percent or better; his maze, the one that is all transient, to five parts in a thousand at the worst on the way and one in ten thousand after 3000 steps (`semi/his-page/`). In the app each opens from the list in his view at his brightness (21 as worlds of 256, three that fit as worlds of 128), the brightest picture of them 131 thousandths before the governor. One of this program's own example files opened in his page: read, and after 1500 steps 0.04 and 0.3 mV and 0.6 % from this program | pushed and built on the board later that morning; on an unseen screen there his NPN transistor ran at **22 steps a second** (a step 24 ms; the potential the probes ask for is 177 ms at 256 and now gets a quarter of the time: before that, 7) and read 594 mV and 497 uA, as his file says; **not seen on the panel**: how his worlds of 256 look two cells to a pixel on the LEDs; the brightness each view now comes with is worked out from the old pictures' scales, not looked at view by view |
| the night of 2026-12-26: the knob as Brightness, held A, the colour wheel, Bricks for two, four games, Sand's tilt and more things, the arrow that goes, four columns of icons | Mac; board; board, a second X screen | On the Mac: `check_desk` 61 lines, `check_tmag`, `check_semi` 48, `check_circuit` 33, `check_kit`, `check_sand` 50; on the board as well: `check_desk`, `check_tmag` and `check_sand` (there a step of a world full of one thing is 4.9 ms at the worst kind's mean, 7.4 ms the worst single step, of a frame of 33), and, with both machines' Python, `--check` of `settings.py`, `listapp.py`, `paint.py`, `bricks.py`, `swarm.py`, `crawl.py`, `fence.py`, `wrangle.py`. **On a second X screen on the board, each app with folders of its own:** Semi and Circuit take a side icon at a touch that is let go elsewhere; Sand leans, lies flat and is twisted by made-up tilt and motion files, forty clicks of the drum with a push at each never clear it, and its more things poured beside each other do what the list says (seed and water a plant, bugs eat it, soda turns acid to water under steam, nitro poured from high goes off, a lit rocket climbs and bursts, sand lies on mercury, lava bakes clay: 22 cells of brick's colour where there were none; fire takes wax away), half a millisecond a step; Settings makes and unmakes a favorite with Return held, and the wheel and Up and Down change an editor's value; Paint's wheel comes up at the ball's keys and the next stroke has its colour; the four games and Bricks for two run at 51 frames a second, write their clicks to a `say` file of their own and leave at Escape; `deskd.py` itself, sent the lines Hubba sends: the arrow is in the picture 2 s after a move and out of it at 4.5 s, a click of the drum leaves the pointer to the probe over Bricks and takes it over Swarm, and twenty icons stand in four columns with every name whole. **On the panel, by the desk camera, the board begun again (04:13):** the start-up picture lies the same way as the desktop that follows it (the round mark, against the same mark small at the list's foot), which is what the change to the start's rotation was for; which way is up in a hand the camera cannot say. The arrow is there in the list's first second and gone in the next. **Not with a hand on anything:** no wand, drum, ball, knob or tilt of the device itself was used for any of it, no click was felt, and nothing else of it was looked at on the LEDs |


**Not checked:**

- **The drum, the buttons, the trackball, the tilt sensor: no real part.**
- **The real probe on anything of 2026-12-13:** the sensors' new places (`../tmag_pins.h`: it
  wants a new Calibrate), Paint, Sand, Bricks, the corner arrow, the quiet picture. Kevin had
  the probe on the desktop on 2026-12-12 (his calibration of 19:32); all of the 13th was a
  pretend pointer through the input socket.
- **Anything of 2026-12-12 on the LEDs themselves:** the panel lay face down that night.
- Every key of the on-screen keyboard: Tab, Esc and the arrows were not tried.
- A real USB keyboard, mouse or hub on the host port, and its wiring.
- The page with a person at it: its mouse and key handling in the browser has only been
  read and parsed, not used (Chrome could not be driven from here on the day). What it
  sends was tried by hand with `--send`.
- Hours of running.

## Limits

- **A window over the icons hides them**: the terminal is nearly as wide as the screen. Close
  or drag it, or use the apple menu.
- **The menus are click, then click.** Press, move and release leaves the menu open with
  nothing picked (mlvwm's `OneClickMenu`, which the Mac OS 9 theme sets).
- **An app that takes the whole screen** (Testolomew, Calibrate, Paint, the toys) is left by
  the arrow in its top left corner, in both skins (the Mac skin had none until 2026-12-13:
  its one way out was `esc` on the on-screen keyboard), by Escape, or by Back. The arrow cuts
  the app off: it is not asked.
- **A stay of 1.2 s clicks** (`probe_dwell`, "Hold to click" in Settings): a probe left hovering over a button presses it.
- **A panel powered after Hubba started stays dark,** or shows its first change smeared and
  too bright, until Hubba is started again (or a setting of the Panel page is stepped): its
  chips forget their set-up when the panel's power goes, and Hubba writes it once, at its
  start. (For the night of 2026-12-13 it wrote it again every ten seconds. Taken out: the
  picture jumped for a frame each time, and the main loop stood still waiting to do it.)
- **A touch is the tip under 2 mm over the calibrated glass, and the glass is not that well
  known.** Where the tip lands reads from 2.6 mm under it to 3 mm over it by place (the nine
  rests make a smooth bowl of what dips over each row of sensors, and beyond the crosses the
  map is held flat): of 58 times Kevin's tip came down on 2026-12-13, nine made no press. The
  "surface" row of Settings, Tracking moves all of it up or down.
- **An app takes a second or three to show itself.** A second start of the same app within
  four seconds is ignored, so impatient taps do not stack copies of it.
- **The mac skin's bar holds one menu** beside the mark: 135 pixels cut a second one off.
- **Internet** in Settings only says whether there is any. The board has no Wi-Fi of its own
  and its USB link to the Mac carries none unless the Mac shares it.
- **The Light skin closes an app by cutting it off**, as the terminal's close box does: an
  app with something to save is not asked.
- **Testolomew's `--tty /dev/ttyS7` and Hubba's own fit thread both read the magnetometer
  board's port.** Nothing is wired to it yet. When it is, one of them has to let go
  (`hubba --fit none`).
- **The Hubba app's patterns are at Hubba's saved brightness**, which on 2026-12-11 was level
  8192 with the gain high: brighter than the desktop is allowed to be.
- **While programs are being started** (ssh commands, builds) the ring runs dry and the scan
  stops for milliseconds, as before the desktop (../README.md). The desktop itself is kept
  to cores 0 and 2.
- **The case's one button is the board's power key, and the desktop's own** (2026-12-26; Kevin: "the button is the
  only power button"). It never reaches X. **A press sleeps the panel, the next wakes it; held two seconds it is
  the full shut down** (the clicker says when the hold is taken; `probe.py`'s `button`, `HELD_OFF_S`), clean, as
  Settings' Power off. **Off, the button held a bit over half a second starts the board.** Held eight seconds it
  is the power chip's own cut, whatever any program does: for a board that is stuck. A power-off is a real one
  only with [../first-run/pmic-off](../first-run/pmic-off) installed on the card (the firmware cannot switch the
  chip off: the board halts with its P light lit, and then the button does nothing).
- **What comes over the wire is still the panel's shape, 160 × 135**: a video sent with
  `send_video.py` or `monitor.sh`, and the stored start-up picture, show on their side on
  the upright panel, and `grab.py` saves the picture on its side (`desk.py --grab` saves it
  upright). Hubba's patterns and its on-panel menu are upright (../README.md).
- The orientation pattern's cyan ticks and magenta staircase no longer count bands and
  chips: they were drawn for a panel lying down.
