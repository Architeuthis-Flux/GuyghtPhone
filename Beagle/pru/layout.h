// Where things are in the PRUs' shared RAM. Read by the Linux program (board/link.h), by its
// model of the PRUs, and by both firmwares: the assembler takes this file too, so there is
// nothing in it but #defines.
#ifndef HUBBA_LAYOUT_H
#define HUBBA_LAYOUT_H

#define HB_SHARED_PRU 0x00010000   // the shared RAM as a PRU sees it
#define HB_SHARED_LINUX 0x30050000 // ...and as Linux does, through /dev/mem
#define HB_SHARED_SIZE 0x8000      // 32 KB of it holds what is written (measured 2026-12-10)

// ---- PRU0: the data stream (pru/data.asm) ----
#define HB_D_GEN 0x00  // Linux adds one after changing RUN, T, N1 or N2...
#define HB_D_ACK 0x04  // ...and PRU0 copies it here once it has taken them
#define HB_D_RUN 0x08  // 0: hold, nothing is clocked out
#define HB_D_T 0x0C    // PRU cycles a symbol. 9 to 16: a loop made for that number. Anything else: the counted loop
#define HB_D_N1 0x10   // the counted loop: from a data write to its clock edge is 5 + N1 cycles (N1 >= 1)
#define HB_D_N2 0x14   // ...and from the edge to the next data write 10 + N2 (N2 >= 1)
#define HB_D_HEAD 0x18 // Linux: the ring index it will write next
#define HB_D_TAIL 0x1C // PRU0: the index it had reached when it last looked. Equal to HEAD: everything is out

// The ring: one byte for each DCLK edge. Bits 0 to 4 DATA1 to 5 and bit 5 LAT, as in
// src/mbi5353.h; bit 6 the level DCLK is to keep while those are put out (Linux fills it in:
// see link.h). PRU0 writes the byte to its pins, waits, and turns DCLK over.
#define HB_RING 0x4000
#define HB_RING_SIZE 0x4000
#define HB_CHUNK 2048 // PRU0 says where it is at least this often (in bytes)
#define HB_DCLK 0x40  // DCLK in a ring byte, and in the second byte of PRU0's r30
// LAT, bit 5 of a ring byte, goes out a second time: the byte shifted right this far is
// written to the third byte of PRU0's r30, which puts LAT on bit 16 (P2.35). That is what
// lets LAT be on P2: the second byte's seven pins are six on P2 and one on P1.
#define HB_LAT_SHIFT 5

// ---- PRU1: the row scan (pru/scan.asm) ----
#define HB_S_GEN 0x40     // as for PRU0: Linux adds one after changing RUN to N16 or the row table
#define HB_S_ACK 0x44
#define HB_S_RUN 0x48     // 0: stopped, GCLK low
#define HB_S_ROWS1 0x4C   // rows - 1
#define HB_S_PULSES 0x50  // short GCLK pulses a row; the stretched one follows them
#define HB_S_NHI 0x54     // a short pulse is high for 2 + NHI cycles (NHI >= 1)
#define HB_S_NLO 0x58     // ...and low for 4 + NLO (NLO >= 1)
#define HB_S_N16 0x5C     // sixteen half periods of GCLK, in cycles, less one
#define HB_S_PARKED 0x60  // PRU1: how many passes it has finished. It parks after each, GCLK low...
#define HB_S_RELEASE 0x64 // ...until Linux writes that number here
#define HB_S_WAITED 0x68  // PRU1: how long the last park was, in turns of its wait loop (HB_WAIT_CYCLES each)
#define HB_S_WAITMAX 0x6C // ...and the longest since Linux last wrote 0 here
#define HB_S_ROWTAB 0x80  // 32 words: what r30 is to be for each row address (GCLK's bit clear)
#define HB_WAIT_CYCLES 9
#define HB_GCLK_BIT 14    // GCLK in PRU1's r30 (P2.34; board/link.h checks this against its pin table)

#endif
