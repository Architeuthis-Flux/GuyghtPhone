# The build as a film

[<img src="../media/timelapse/poster.jpg" width="480" alt="The lit panel propped on a box on a crowded workbench">](../media/timelapse/30s.mp4)

*Real footage. (The films of the screen elsewhere in these pages are simulations.) The picture is a link to the
thirty-second film.*

A camera over the workbench takes a frame whenever the picture changes, quickly while hands are moving and
hardly at all while nothing is. It first has the panel on 2026-12-11, already lit; from then to midday on
2026-12-26 that came to some 260,000 frames: two hours and twenty-four minutes if played straight through. (The camera's recordings of
the first eight days of December show other work on the same bench; the panel first appears on the 11th.)
The last days were added afterwards: 2026-12-27 from 09:49 and on past midnight to 02:01 on the 28th, another
6,451 frames, in which the case is opened up again, the back is fitted and the finished thing is played with;
and then the rest of the 28th, 3,746 frames more, in which the compass is tried against a north arrow drawn on
the bench and the case is opened yet again.

| Film | Length | What it is |
|---|---|---|
| [30 seconds](../media/timelapse/30s.mp4) | 0:28 | the liveliest stretches only |
| [1 minute](../media/timelapse/1min.mp4) | 0:59 | the same, with more of each day |
| [3 minutes](../media/timelapse/3min.mp4) | 3:06 | the whole build, a day mark in the corner |
| every frame | 2:24:29 | everything the camera took to midday on 2026-12-26, in order: 260,073 frames, counted against the recordings. Not in this repo and not looked through: see below |

The copies here are small ones for the web (1280 x 720, and 960 x 540 for the long one). Full-size copies
(1920 x 1080) are kept with the device.

Each shorter film is made of frames chosen for the 3 minutes. All three were then trimmed by hand (below): a
frame that went from the 3 minutes is in neither of the shorter two.

## How the frames were chosen

Nobody sat and edited the first version. Each frame got a weight:

- more where the picture was changing (somebody working);
- less where it is mostly the top of a head close to the lens;
- nothing where the camera saw nothing: a black frame as it started, or the still picture a virtual camera shows
  when it has no input;
- days balanced, so that the three long days of soldering sensors do not drown the days of an hour's work;
- and a handful of stretches marked by hand after looking at one picture of each day: the panel's first
  patterns, the desktop's first appearance, an old JVC video camera coming apart on the bench, the morning
  after it.

The 3-minute film takes frames at equal steps of weight along the whole build. The shorter two keep its
liveliest stretches, each day keeping about its share.

Then the builder watched the 3 minutes and asked for two trims, which is all the editing by eye there has
been: the meals eaten at the bench cut down to a few frames each, and a stretch left out in which the camera
was taken off its arm to film close-ups of a joystick. The two shorter films got the same trims after it.

**The last day (days 17 and 18 in the corner) was added once the films had been watched,** and so without
choosing the others again: a new day chosen together with the old ones would have moved every frame of them.
It was chosen by the same rules as if it had been there: its share of the film is what its weight would have
earned it among the other days (228 frames of the 27th and 81 of the small hours of the 28th: ten seconds of
the 3 minutes, four of the 1 minute, a second and a half of the 30 seconds), its frames are at equal steps of
weight along it, and the shorter films take its liveliest stretches. Every frame of it was then looked at,
which is more than the other days got: see what was left out, below. That is why the films now run a little
over or under their names.

**The rest of the 28th was added the same way a day later:** what the whole day would have earned (230 frames
of the 3 minutes) less the 81 it already had, so 149 more, five seconds; the shorter two films take its
liveliest stretch, 14 frames each.

**The day mark was missing from a quarter of the 3 minutes until 2026-12-29.** The camera's recordings change
their colour tags from one to the next; at such a change the program that draws the mark began afresh without
it, and the mark was gone until the next day began (1,405 of 5,474 frames, most of days 1, 11, 13, 14 and 17).
The films were made again from the same frames with the recordings grouped by their tags as well, and the
mark was then looked for by program on every frame of every film: it is on all of them.

The scripts are in [media/make/timelapse/](../media/make/timelapse/): `sparse.py` (reads one frame in twenty
of every recording, by seeking, because the drive the recordings are on is slow), `sheets.py` (a day as one
picture), `cut.py` (the weights and the choice), `render.py` (the films), `labels.py` (the day marks), `finish.py` (the
films to keep, and the trims by hand), `add_day.py` (a day more at the end, with nothing before it moved),
`more.py` (the masters made again with the mark on every frame, the rest of a day added, the 10 minutes),
`look.py` (every frame of a film laid out to be looked at before it goes anywhere).

## What is not in it

- **47 frames of the films as they were first published.** Until 2026-12-29 the 3-minute film had been looked
  at one frame in ten. That day every frame of all three films was looked at, and eight places showed things
  that are not for a film: a phone's or a computer's screen lit and readable, a handwritten note, the camera
  turned away from the bench, a face. They were in the 3 minutes (one of them in the shorter two as well) from
  2026-12-27 until then, and are out now.
- **2026-12-20.** The recorder was on a camera that showed nothing all that day, and the one real frame it took
  was not of the bench: day 10 is not in the films.
- **Of 2026-12-28,** by hand, after every sampled frame and then every chosen frame had been looked at: a
  stretch of the morning in which a phone lay beside the panel with its screen lit (it was there to compare
  compasses), and an hour of the afternoon with printed labels and papers on the bench. Its meal is one frame.
- **From 12:36 on 2026-12-26 to 09:49 on 2026-12-27.** The recorder had fallen onto a camera that
  showed nothing, and nobody noticed until this film was made. The second clicker and the cutoff switch are
  not on film.
- **Of the last day** (2026-12-27 and the first two hours of the 28th), by hand, after every sampled frame
  and then every chosen frame had been looked at: a stretch of the evening in which a phone lay on the bench
  with a conversation on its screen; a few frames with a pencilled number on a sheet under a circuit board;
  and three hours of the afternoon thinned to a third, when the open case lay still and the work was at the
  computer. Its two meals are one frame and two.
- **2026-12-15 and 2026-12-20:** almost nothing was recorded.
- **The first hours of 2026-12-22:** the same dead camera, for a while.
- **The first 36 minutes of 2026-12-24:** the camera was being moved and was looking at the builder, not the
  bench. Left out of the three cuts; it is in the every-frame film.
- **Two and a half hours of the night of 2026-12-16:** the bench was used for something else. Left out of the
  three cuts after the finished film was looked through, which with the trims by hand is why they run a few
  seconds short of their names.
- **Early afternoon of 2026-12-23:** the camera was off its arm, filming close-ups of a joystick (and, for a
  few frames, a circuit board with a clock display, which looks like the Jeep radio's, and the PocketBeagle).
  Left out of all three films.
- **Meals:** three eaten at the bench (2026-12-13, 17 and 22) are three to five frames each in the 3-minute
  film. The 1 minute has two frames of the second and five of the third, the 30 seconds two and three; the
  first was in neither.
- **2026-12-10,** the day the PocketBeagle work began: no recording exists.
- **November.** The panel was first driven on 2026-11-14, from a microcontroller. The recorder was not running
  in the second half of November: none of that is on film.

The every-frame film has not been looked through. It shows a working desk for sixteen days, whatever lay on
it, and for that reason it is not published and is not on the device: it stays with the builder until he has
watched it. The last day is not in it.
