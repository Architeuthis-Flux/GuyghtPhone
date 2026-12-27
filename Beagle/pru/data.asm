; PRU0: the panel's data stream. What mbi_data in ../../src/panel.pio does on the RP2350.
;
; Linux puts one byte for each DCLK edge into a ring in the shared RAM (layout.h). For each
; byte this writes it to r30's second byte (DATA1-5 on bits 8-12, DCLK on 14), then, shifted,
; to the third byte (LAT on bit 16: see HB_LAT_SHIFT), waits, and turns DCLK over: that edge
; clocks the byte into the chips. Bit 6 of the byte is the level DCLK already has (Linux
; fills it in), so a data write never moves the clock. LAT moves one cycle after the data.
;
; Timing is counted in PRU cycles (4 ns at 250 MHz). T is the cycles from one data write to
; the next:
;   T = 9 to 16   a loop made for that number: 27.8 down to 15.6 Mbit/s. 10 is 25 Mbit/s
;   otherwise     the counted loop, 17 cycles and up, with delays N1 and N2 from Linux
; Every HB_CHUNK bytes, and whenever the ring runs out, the loop is left for `dry`, which
; says how far it has got and looks for new settings. That costs about 20 cycles between
; two symbols, DCLK standing still meanwhile.
    .cdecls C, NOLIST, "layout.h"
    .retain
    .retainrefs
    .global main
    .sect ".text"

    .asg r1, tmp
    .asg r2, byte       ; the next byte to put out
    .asg r3, at         ; ring index of that byte
    .asg r4, stop       ; ring index to run to
    .asg r5, gen        ; the settings taken
    .asg r6, mask
    .asg r7, ring
    .asg r8, shared
    .asg r9, entry      ; the loop in use (a code address)
    .asg r10, n1
    .asg r11, n2
    .asg r12, run
    .asg r13, chunk

nops .macro n
    .loop n
    nop
    .endloop
    .endm

; One symbol, with d1 spare cycles before the edge and d2 after: 9 + d1 + d2 cycles a turn.
; Data to edge is 4 + d1 cycles, edge to the next data 5 + d2.
fast .macro name, d1, d2
name:
    mov  r30.b1, byte.b0            ; data, and DCLK as it was
    lsr  r30.b2, byte.b0, HB_LAT_SHIFT ; LAT
    add  at, at, 1
    and  at, at, mask
    nops d1
    xor  r30.b1, r30.b1, HB_DCLK    ; the edge
    lbbo &byte.b0, ring, at, 1      ; (3 cycles; past the end it reads a byte nobody uses)
    nops d2
    qbne name, at, stop
    jmp  dry
    .endm

; if T is this number, use that loop
pick .macro number, name
    ldi  entry, $CODE(name)
    qbeq picked, tmp, number
    .endm

main:
    ldi   r30, 0
    ldi32 shared, HB_SHARED_PRU
    ldi32 ring, HB_SHARED_PRU + HB_RING
    ldi   mask, HB_RING_SIZE - 1
    ldi   chunk, HB_CHUNK
    ldi   at, 0
    ldi   gen, 0                    ; (Linux starts at 1)
    ldi   run, 0

dry:
    sbbo &at, shared, HB_D_TAIL, 4
look:
    lbbo &tmp, shared, HB_D_GEN, 4
    qbne settings, tmp, gen
    qbeq look, run, 0
    lbbo &stop, shared, HB_D_HEAD, 4
    qbeq look, stop, at             ; nothing waiting
    sub  tmp, stop, at
    and  tmp, tmp, mask             ; bytes waiting
    qbge go, tmp, chunk             ; (branches if chunk >= tmp)
    add  stop, at, chunk
    and  stop, stop, mask
go:
    lbbo &byte.b0, ring, at, 1
    jmp  entry

settings:
    mov  gen, tmp
    lbbo &run, shared, HB_D_RUN, 4
    lbbo &n1, shared, HB_D_N1, 4
    lbbo &n2, shared, HB_D_N2, 4
    lbbo &tmp, shared, HB_D_T, 4
    pick 9, fast9
    pick 10, fast10
    pick 11, fast11
    pick 12, fast12
    pick 13, fast13
    pick 14, fast14
    pick 15, fast15
    pick 16, fast16
    ldi  entry, $CODE(slow)
picked:
    sbbo &gen, shared, HB_D_ACK, 4
    jmp  dry

    fast fast9, 0, 0                ; data to edge 4 cycles, edge to data 5
    fast fast10, 1, 0               ; 5, 5: 25 Mbit/s
    fast fast11, 1, 1
    fast fast12, 2, 1
    fast fast13, 2, 2
    fast fast14, 3, 2
    fast fast15, 3, 3
    fast fast16, 4, 3

; The counted loop: data to edge 5 + N1 cycles, edge to data 10 + N2. It looks for new
; settings after every symbol, so a change at 10 kbit/s does not wait for the ring to empty.
slow:
    mov  r30.b1, byte.b0
    lsr  r30.b2, byte.b0, HB_LAT_SHIFT
    add  at, at, 1
    and  at, at, mask
    loop slow1, n1.w0
    nop
slow1:
    xor  r30.b1, r30.b1, HB_DCLK
    lbbo &byte.b0, ring, at, 1
    lbbo &tmp, shared, HB_D_GEN, 4
    loop slow2, n2.w0
    nop
slow2:
    qbne dry, tmp, gen
    qbne slow, at, stop
    jmp  dry
