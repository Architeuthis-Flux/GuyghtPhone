// Testolomew's console, as far as its locator goes (found before Testolomew's own Console.h: its Console.cpp needs
// the service scheduler, whose micros64 is a name of Hubba's too). Nobody types at Hubba's fit: the commands the
// locator offers at its start (d, l, o, k, :probe, :audit...) are taken and never run; Hubba's own levers
// (fit.h: fit_say) reach the same things. What the locator prints by itself goes to the log (Arduino.h: Stream).
#pragma once
#include <Arduino.h>

typedef void (*ConsoleHandler)(Stream *out);
typedef void (*ConsoleVerbHandler)(int argc, char **argv, Stream *out);
#define CONSOLE_READS 1
#define CONSOLE_CHANGES 2
inline bool consoleAddCommand(char, const char *, ConsoleHandler) { return true; }
inline bool consoleAddVerb(const char *, const char *, const char *, int, ConsoleVerbHandler) { return true; }
inline long consoleReadNumber(Stream *, const char *, uint32_t) { return -1; } // (no number was typed)
inline void consoleOk(Stream *, const char *) {}
inline void consoleErr(Stream *, const char *) {}
struct Console {
  Stream *port() const {
    static Stream log;
    return &log;
  }
};
inline Console console;
