// Verdict logic for the bench continuity tester (wiring.html step 1):
//   probe A = a wire on GP26 (internal pull-up), probe B = a wire on GP27 (internal pull-down)
// Copper between the probes pulls both pins to the same voltage, somewhere mid-rail.
// Pure C++ so test/check_encode.cpp can run it on the host.
//
// ponytail: instant verdict from one reading, no steadiness check. The internal pulls are
// roughly 50-80 k (tens of microamps), so anything under a few hundred ohms reads as
// connected, and a discharged supply rail reads as connected until its capacitors charge
// past NEAR_MV. Across supply rails, hold the probes on and watch whether the number
// climbs. For a sharper test add 1 k from 3V3 to GP26 and 1 k from GND to GP27.
#pragma once
#include <stdlib.h>

namespace meter {

enum Verdict { CONNECTED, NOT_CONNECTED, FAULT };

constexpr int MID_LO_MV = 500, MID_HI_MV = 2800; // joined probes sit in here; outside it something else is driving them
constexpr int NEAR_MV = 15; // copper reads 0 with a few mV of noise; a diode inside a chip reads 200+

// a, b: the two probe voltages in mV.
inline Verdict judge(int a, int b) {
  if (abs(a - b) > NEAR_MV) return NOT_CONNECTED;
  return a < MID_LO_MV || a > MID_HI_MV ? FAULT : CONNECTED; // equal but stuck at a rail: not floating
}

} // namespace meter
