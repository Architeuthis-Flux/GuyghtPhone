// The sixteen TMAG5273 Hall sensors on the back of the panel: which header pin each is on, and
// where each sits. tmag_wiring.py draws tmag-wiring.html from this table, and tmag.h reads the
// sensors through it, so a wire moved here moves in both.
//
// One clock for all of them, a data line each: every sensor answers at its own factory address
// on its own line, so all sixteen are read in one go and none has to be given a new address.
// The lines are plain GPIOs on the pads' own pull-ups. Every pin here was tried on the board on
// 2026-12-11 with nothing wired (probe/pins_p1.py): its pull-up and pull-down each win, and it
// drives both ways. Where a header pin has two balls of the chip on it, `other` is the one
// that is not used: it is put to rest without a pull, or its pull-down would fight the pull-up.
#pragma once
#include <stdint.h>

namespace tmag {
struct Line {
  const char *header;  // where it is on P1
  uint8_t bank, line;  // GPIO0 or GPIO1, and the line
  uint16_t pad, other; // the pad registers, from 0xF4000: this ball's, and the unused ball's on the same pin (0: none)
};
constexpr int N = 16;
constexpr Line SCL = {"P1.02", 0, 87, 0x164, 0x1A0}; // driven both ways: the sensors never hold the clock (its other ball is ADC input 6)
constexpr Line SDA[N] = {
    {"P1.04", 0, 89, 0x16C, 0x1A8}, // S1
    {"P1.06", 0, 78, 0x140, 0x1AC}, // S2
    {"P1.10", 1, 7, 0x194, 0x1F0},  // S3
    {"P1.12", 0, 77, 0x13C, 0x198}, // S4
    {"P1.13", 0, 36, 0x094, 0},     // S5
    {"P1.20", 0, 50, 0x0CC, 0},     // S6
    {"P1.23", 1, 5, 0x18C, 0},      // S7  (also ADC input 2)
    {"P1.25", 1, 4, 0x188, 0},      // S8  (also ADC input 3)
    {"P1.26", 0, 44, 0x0B4, 0},     // S9  (the kernel's I2C bus 2 rests here: its pad is taken over)
    {"P1.28", 0, 43, 0x0B0, 0},     // S10 (I2C bus 2, likewise)
    {"P1.30", 1, 21, 0x1CC, 0},     // S11 (the UART's TX: hubba's --fit must not be that port)
    {"P1.27", 1, 3, 0x184, 0},      // S12 (also ADC input 4)
    {"P1.31", 0, 59, 0x0F0, 0},     // S13
    {"P1.32", 1, 20, 0x1C8, 0},     // S14 (the UART's RX)
    {"P1.33", 0, 56, 0x0E4, 0x1EC}, // S15 (its other ball is a TechLab PWM)
    {"P1.36", 0, 55, 0x0E0, 0x1E8}, // S16 (its other ball is a PWM output: put to rest before anything else)
};
// AS SOLDERED, not as first drawn: S10, S11 and S12 were drawn on P1.27, P1.28 and P1.30 in that
// order, and their three wires went on one place round. Found on 2026-12-12 from a magnet
// passed along the lower row three times: the lines peaked in the order S9, P1.28, P1.30,
// P1.27, S13, S14, S15, S16 each time, and with the table as it is now the same passes fit a
// magnet to 10 % where they fitted to 29 %. S1 to S6 and S13 to S16 peaked in the order
// drawn; nothing was passed by S7 and S8.
constexpr char SUPPLY[] = "P1.14", GROUND[] = "P1.16";

// Where each sensor is, in millimetres from the middle of the panel. Measured on 2026-12-12 from a desk camera
// picture of the back as it now is (the boards fixed down, the PocketBeagle on the panel): the lens's bulge taken
// out (1.5 % at the far side; the panel's own straight edges say how much), squared to the white rim's OUTER
// corners (200 x 168.75 mm: the black board inside the rim is 194.65 x 163.5), each part's red top found, and
// brought down from the height it stands at by its own board's hole grid (2.54 mm a hole: the boards read 0.45 to
// 0.7 % big, being 4 to 6 mm nearer the lens than the rim). The four footprints come out on the same rows of all
// four boards to 0.25 mm and within 0.5 mm of each board's middle line; a place is good to about 0.3 mm on its
// board and 0.5 mm from board to board. All sixteen are taken to stand at one height: the recording below reads
// the glass flattest that way.
//
// THE VIEW: the panel face down, the PocketBeagle's USB socket pointing away from you, the green breakout with
// the white FPC socket (it shows "FPC-40P 0.5MM") at your left. x runs to your right. y runs TOWARDS you, so
// this is the back's MIRROR IMAGE, not the back: sensors 1 to 8 are the two boards nearer you, left to right, and
// 9 to 16 the two by the USB socket, left to right. In tmag-map.jpg (the first picture, the breakout lying loose
// at the left) that makes 1 to 8 the parts ringed 9 to 16, and 9 to 16 the ones ringed 1 to 8: the wiring guide's
// two rows the other way round, each still left to right.
//
// OR all of that turned half round: 1 to 8 the boards by the USB socket, each row numbered from its other end
// (in tmag-map.jpg: 1 to 8 the parts ringed 8 down to 1, 9 to 16 those ringed 16 down to 9). The fit cannot tell
// the two apart: the boards are so nearly the same turned half round that the two tables are one table to 0.4 mm,
// moved 3.3 mm along x, which a calibration takes up. What the fit does say is that the lines are NOT on the
// parts as the guide rings them (see the end of this comment). Which of the two it is: facing the picture the
// right way up, the USB socket is behind its right edge (the first, as written here) or its left (the second).
// A frame of the front from 18:17 has the supply's lead at the right edge, so probably the first. No wire has
// been traced.
//
// Why a mirror: to_array (tmag.h) reads the parts' y the other way from the datasheet, a sign found by trial
// against the first table, which had the rows the guide's way. That sign and this mirror are one thing: negate
// every x here and give to_array the datasheet's y, and the same recording fits the same to the last digit with
// the magnet's x the other way (tried). So the fit is right, and it has lived in the mirror all along; the
// calibration's map turns it back. Taking the mirror out moves the saved map, the lean and the desktop's
// flipped probe x with it, so it is left in.
//
// The first table (from a picture of 2026-12-11, the boards lying loose) had the two rows 89.1 mm apart where
// they are now 96.7, and each row's uneven spacing running the wrong way for the lines that read it. The 19:32
// calibration of 2026-12-12 through both, the strength left free at its nine rests: strengths
// 17,249 to 19,716 here (14 % apart) against 6,908 to 37,656; heights within 0.34 mm rms of a plane against
// 2.24; places within 0.52 px of a straight map of the crosses against 2.29. These same places numbered the
// guide's way fit no better than the first table, whichever way the parts' y is read.
constexpr float PLACE[N][2] = {
    {-69.1f, 47.9f}, {-47.2f, 48.2f}, {-26.2f, 47.9f}, {-9.9f, 48.5f}, {13.0f, 47.9f}, {35.2f, 47.6f}, {56.0f, 48.1f}, {72.6f, 48.1f},
    {-69.5f, -48.6f}, {-53.2f, -49.1f}, {-32.0f, -48.6f}, {-10.0f, -48.4f}, {13.0f, -49.1f}, {29.7f, -48.4f}, {50.4f, -48.7f}, {72.7f, -48.2f},
};
// Which way each part is turned: the way its pin 1-2-3 side faces, in degrees from +x towards +y in the table's
// own frame above (Testolomew's rotationDeg). Sensors 1 to 8 are 270 and 9 to 16 (the same boards turned half
// round) 90: every part's marked side, where Kevin's yellow dots are, faces the panel's middle line. Tried with
// a magnet on 2026-12-12 against every other turn of each board: 10 to 11 % misfit by each board as here, 16 to
// 34 % any other way. (With it goes the sign of the parts' y, which is tmag.h's to_array's: see the mirror above.)
constexpr float TURN[N] = {270, 270, 270, 270, 270, 270, 270, 270, 90, 90, 90, 90, 90, 90, 90, 90};
} // namespace tmag
