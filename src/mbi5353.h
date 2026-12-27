// MBI5353 chain protocol, as a stream of one byte per DCLK edge:
// bits 0-4 = DATA1-5 (one 27-row band each), bit 5 = LAT.
// Pure C++ so test/check_encode.cpp can run it on the host.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace mbi {

constexpr int LANES = 5, ROWS = 27, CHIPS = 10, CHANNELS = 16;
constexpr uint8_t LAT = 0x20, ALL_LANES = 0x1F;
constexpr size_t CHAIN_BITS = CHIPS * 48;
constexpr size_t FRAME_SYMBOLS = (size_t)ROWS * CHANNELS * CHAIN_BITS;

// One frame: for each scan row, 16 latches (channel 15 first), each loading 48 bits
// {R[15:0], G[15:0], B[15:0]} into every chip, far end of the chain first, MSB first.
// gray(lane, row, chip, channel, colour 0=R 1=G 2=B) -> 16-bit level.
template <typename F> void encode_frame(uint8_t *out, F gray) {
  for (int row = 0; row < ROWS; row++)
    for (int ch = CHANNELS - 1; ch >= 0; ch--) {
      for (int chip = CHIPS - 1; chip >= 0; chip--)
        for (int col = 0; col < 3; col++) {
          uint16_t v[LANES];
          for (int l = 0; l < LANES; l++) v[l] = gray(l, row, chip, ch, col);
          for (int bit = 15; bit >= 0; bit--) {
            uint8_t s = 0;
            for (int l = 0; l < LANES; l++) s |= ((v[l] >> bit) & 1) << l;
            *out++ = s;
          }
        }
      out[-1] |= LAT; // "data latch" = LAT high for the group's last edge
    }
}

// Global config write: {00, reg1[13:0], reg2, reg3} to every chip, LAT high for the last
// 4 edges. Only takes effect straight after a confirm command (LAT high for 14 edges).
inline size_t encode_config(uint8_t *out, uint16_t reg1, uint16_t reg2, uint16_t reg3) {
  const uint64_t word = ((uint64_t)(reg1 & 0x3FFF) << 32) | ((uint64_t)reg2 << 16) | reg3;
  size_t n = 0;
  for (int chip = 0; chip < CHIPS; chip++)
    for (int bit = 47; bit >= 0; bit--) out[n++] = ((word >> bit) & 1) ? ALL_LANES : 0;
  for (int i = 1; i <= 4; i++) out[n - i] |= LAT;
  return n;
}

} // namespace mbi
