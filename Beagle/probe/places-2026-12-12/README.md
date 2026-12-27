# Where the sixteen TMAG sensors are: measured from a picture of the back, 2026-12-12

`panel.jpg` is the desk camera's frame of the panel's back (3840 x 2160, cropped at 1940, 230),
taken with the panel face down. `tmag_pins.h`'s `PLACE` is `table_own.json`'s way "C" (each board brought down by its own holes' pitch).

Run in this folder, in this order (python3 with Pillow; nothing else):

1. `edges.py panel.jpg` – the black board's four edges, roughly (its lines are typed into `edges2.py`).
2. `edges2.py` – edge points of the black board and of the white rim round it → `edges.json`.
3. `lens.py` – the lens's bulge, from how straight those eight edges are → `lens.json` (k and both rectangles' corners).
4. `geo2.py` – pixels to millimetres: the bulge out, the rim's outer corners as 168.75 x 200 mm. Prints where the camera is.
5. `rectify.py` – `flat.png`, the back flattened to 10 px/mm (by the black board, uncorrected: only to find things in).
6. `boards.py` – each board's hole grid (2.54 mm): its pitch says how far the board stands towards the lens.
7. `parts.py` – the sixteen red parts → `parts.json`, and `parts.png` to check them by eye.
8. `places.py` – each part brought down from its height; the table four ways round → `table_one.json`, `table_own.json`.

What told the ways apart was not the picture but a recording: the calibration's nine rests replayed through each
table (`../../HANDOFF.md`, 2026-12-12 22:00). Ways A and B are the wiring guide's numbering; C and D have the two
rows the other way round, and one of those two is how the lines are soldered: A and B fit no better than the old
table. C and D cannot be told apart by a fit (one table to 0.4 mm after a 3.3 mm shift); the table is C, and
which edge of the picture the USB socket is behind says whether that is right (the right edge: C).
