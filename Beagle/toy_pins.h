// The toy's controls that are not main.cpp's own: a trackball, two more push buttons, and a tilt sensor.
// (main.cpp's own are board/link.h's: the drum on P1.34 and P1.35, read by toy.h since 2026-12-24 as the three-legged
// part with no common leg that it is, and not by main.cpp's encoder, its middle leg held low by P1.29 (hw::DRUM_C); "OK" on P2.10;
// "Back" on P2.19; "Next" on P1.08. With the two here that is five buttons.)
// controls_wiring.py draws controls-wiring.html from this table and link.h's, toy.h reads the lines, and
// tilt.h the sensor: a wire moved here moves in all of them.
//
// Every line is a plain GPIO with its pad's own pull-up, and every control a switch to ground, as main.cpp's
// are: a line with nothing on it reads high, which is nobody touching it. They are pins of P2 that neither the
// panel nor anything else here uses, on the FPC breakout that already carries the panel's wires.
// Where a header pin has two balls of the chip on it, `other` is the one that is not used: it is put to rest.
// P2.05's, P2.07's, P2.09's and P2.11's other balls are in the chip's MCU part, whose pads this program does not
// map: they were found at rest (driver off, no pull) on 2026-12-12 and are left alone.
//
// WHICH PIN TAKES WHICH PART is by what the pin does while Hubba is not running (the first seconds of every start,
// and whenever Hubba is stopped), when the board's boot entry still has it:
//   - P2.03, P2.05, P2.07, P2.09 and P2.11 are inputs then. Three of the trackball's Hall outputs and the tilt
//     sensor are on these: a part that drives its line meets nothing driving back.
//   - P2.25, P2.27 and P2.29 are the board's SPI bus then: its two data lines and its clock (the kernel tries a
//     TechLab chip on that bus nine seconds into every start), and P2.01's other ball is a PWM's output. Which of
//     the two data lines is the output is the kernel driver's choice, and the boot entry does not say, so both are
//     taken as driven. Whatever is on these four has 1 k in series at the pin, so nothing can be shorted even
//     while the kernel wiggles them: the three plain switches, and the ball's fourth Hall output.
//   - P2.31 is that bus's chip select, driven HIGH then: nothing is on it (board/link.h has given it to Back, a
//     button that is not fitted).
//
// AS KEVIN REWIRED THEM ON 2026-12-25 ("I'm rewiring the whole button setup right now, we now have a button on the
// drum encoder"; "there's no ok, back, next"). Found by which line each press moved (20:06, every control line read
// through the registers while he pressed them): A's button is on P2.01, B's on P2.27, the drum's own press on P2.29.
// By his word: the drum's middle leg is on P1.08 (board/link.h: DRUM_C), and "the ball press is actually on 1.29"
// (20:49; "i think ... 2.19" before that). P1.29 was the drum's middle leg's pin until that evening, DRIVEN LOW by
// Hubba: which is why the ball's press, a switch to ground, moved no line at 20:07. It is a pin of P1, the one line
// of this table that is. Back and Next, which no button is fitted for, have P2.19 and P2.31.
// (2026-12-26: Back has no pin any more; P2.19 is the second, softer clicker's: board/link.h, CLICKS.)
// (Before that day: A on P2.29, B on P2.01, the ball's press on P2.27.)
//
// The lines, their GPIO numbers and pads are the kernel's own account (gpioinfo's names for the header pins, and
// the pin controller's ranges: GPIO0's lines 70 to 91 are pads 72 to 93, GPIO1's line n is pad 94 + n), read on
// the board on 2026-12-12. NOTHING WAS WIRED when this was written: no line here has met its part.
#pragma once
#include <stdint.h>

namespace toy {
struct Line {
  const char *name, *header; // what it is; where it is on P2 (the ball's press: on P1)
  uint8_t bank, line;         // GPIO0 or GPIO1, and the line
  uint16_t pad, other;        // the pad registers, from 0xF4000: this ball's, and the unused ball's on the same pin (0: none in reach)
  const char *part;           // the pin of the part it goes to, as the part prints it
};
enum { A, B, BALL_UP, BALL_DOWN, BALL_LEFT, BALL_RIGHT, BALL_PUSH, DRUM_PUSH, N }; // (N is 8: toy.h keeps a bit a line in a byte)
constexpr Line LINES[N] = {
    {"A", "P2.01", 0, 86, 0x160, 0x1A4, "a push button through 1 k, its other leg to ground"},
    {"B", "P2.27", 1, 18, 0x1C0, 0, "a push button through 1 k, its other leg to ground"},
    {"ball up", "P2.03", 0, 85, 0x15C, 0x19C, "the trackball's UP"},
    {"ball down", "P2.05", 1, 24, 0x1D8, 0, "the trackball's DWN"},
    {"ball left", "P2.07", 1, 25, 0x1DC, 0, "the trackball's LFT"},
    {"ball right", "P2.25", 1, 19, 0x1C4, 0, "the trackball's RHT through 1 k"},
    {"ball push", "P1.29", 0, 62, 0x0FC, 0, "the trackball's BTN through 1 k"},
    {"drum push", "P2.29", 1, 17, 0x1BC, 0x0A4, "the drum's own push through 1 k, its other leg to ground"},
};
// The push buttons among them, in the order toy.h keeps them: A, B, the ball's, the drum's.
constexpr int BUTTONS = 4;
constexpr int BUTTON_LINE[BUTTONS] = {A, B, BALL_PUSH, DRUM_PUSH};
static_assert(N <= 8, "toy.h keeps a bit a line in a byte");
// Which of the lines above take their REST LEVEL AS FOUND when Hubba starts. A switch on its normally-closed contact
// rests closed (low) and opens while pressed; toy.h turns such a line over as it reads it, so everything after (the
// keys, the table, the Buttons page) sees a button like the others: open at rest, closed while down. Kevin, 2026-12-19:
// "make A normally closed in software". It is not written here that A IS so, because that night A rested closed in two
// runs and open in three (the last of them after he asked): whatever such a line reads as Hubba starts is "not
// pressed". AND a rest that changes is followed: such a line read as down for REST_AFTER_MS without a break is taken
// to be resting there, and is let go (04:31 that night: A's line was low as Hubba began and high within the minute, so
// "as found" alone had it held down for good). So the longest A can be held is ten seconds; A and B together need five.
// (06:40 that morning, every line read 1,500 times a second while he rolled the ball: A's pin did exactly what P2.05
// did, 294 changes of 294. It was never the switch that rested closed: the pin was on that Hall output's wire, and its
// "rest" was wherever the roller stood. toy.h now takes no press from a button's line that copies one of the ball's.)
constexpr uint8_t REST_AS_FOUND = 1 << A;
constexpr int REST_AFTER_MS = 10000;
// The tilt sensor's two lines: I2C done by hand, as the TMAGs' is (the board's own I2C buses reach no free pin:
// bus 2's pins are two of the TMAGs' data lines, and bus 1's are the TechLab's by the boot entry).
constexpr Line TILT_CLOCK = {"tilt clock", "P2.09", 1, 22, 0x1D0, 0, "the accelerometer's SCL"};
constexpr Line TILT_DATA = {"tilt data", "P2.11", 1, 23, 0x1D4, 0, "the accelerometer's SDA"};
constexpr char SUPPLY[] = "P2.23", GROUND[] = "P2.21"; // 3V3 and ground for the ball and the sensor (P2.15 is ground too)
// What each button is to the desktop, as an X key (desk/deskd.py takes "k NAME 1"): toy.h sends them.
// main.cpp's three while the desktop has the panel (a tap: the key down and up), and the two here always (the
// key down while the button is down: a game holds them).
// The drum's own press is KP_Enter, down while it is down (desk/probe.py: drum_push makes of it the A button, or a
// tap for the app in front that asks for one).
constexpr char KEY_OK[] = "Return", KEY_BACK[] = "Escape", KEY_NEXT[] = "F3", KEY_A[] = "F1", KEY_B[] = "F2", KEY_DRUM[] = "KP_Enter";
} // namespace toy
