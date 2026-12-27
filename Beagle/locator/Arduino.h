// What Testolomew's locator (its src/magfit/MagLocator.cpp, compiled where it lies) asks of Arduino.h, on Hubba:
// the time, and a port to say things on. Found before any other Arduino.h (the Makefile: -Ilocator).
//
// NOT Hubba's own board/Arduino.h, and not Testolomew's host simulator's either: the fit is built without Hubba's
// board layer and then linked beside it, and a name both sides give a meaning to (millis, micros64, Serial, EEPROM,
// String: the simulator's stubs have every one) is one the linker settles by itself, without a word. So the
// functions here are static (each object has its own), and there is no Serial and no String at all.
#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint64_t fit_clock_us(); // the fit's clock (fit.cpp): the board's, or a recording's own when one is replayed, from 0 at the first look
static inline uint32_t millis() { return (uint32_t)(fit_clock_us() / 1000); }
static inline uint32_t micros() { return (uint32_t)fit_clock_us(); }
static inline void delay(uint32_t) {} // (the orientation check's, which nothing here asks for)

// The port. The locator says a few things by itself (the strength it has measured, a zero its audit corrected, a zero
// taken with a magnet near): to standard error, which is the journal on the board, each line marked as its own.
// (Where it says the settings keep something: Testolomew's do. Hubba keeps no zero and no gain from one start to the next.)
struct Stream {
  bool begun = false; // a line is under way
  size_t print(const char *s) {
    for (const char *c = s; *c; c++) print(*c);
    return strlen(s);
  }
  size_t print(char c) {
    if (!begun) fputs("locator: ", stderr);
    begun = c != '\n';
    return fputc(c, stderr), 1;
  }
  size_t println(const char *s = "") { return print(s) + print('\n'); }
};
