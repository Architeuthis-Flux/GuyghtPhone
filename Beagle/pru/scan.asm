; PRU1: the row scan. What mbi_scan in ../../src/panel.pio does on the RP2350.
;
; For each row, from rows - 1 down to 0: the row's address on A-E, a wait, the short GCLK
; pulses, then one stretched pulse and the dead time. In the PIO's terms (h = half a GCLK
; period): address, 32 h low, PULSES x (h high, h low), 16 h high, 32 h low.
; After row 0 it parks with GCLK low, adds one to PARKED, and waits for Linux to write that
; number to RELEASE: the only moment a VSYNC may be sent.
;
; All of PRU1's panel pins are in its own r30, so a row is one write: Linux fills the table
; of r30 words (A-E are not neighbouring bits). The delays are numbers of PRU cycles from
; Linux (layout.h); a short pulse takes 6 + NHI + NLO cycles, 10 at 25 MHz.
; New settings are taken between rows and while parked, and the pass starts again.
    .cdecls C, NOLIST, "layout.h"
    .retain
    .retainrefs
    .global main
    .sect ".text"

    .asg r1, tmp
    .asg r2, row
    .asg r3, left       ; short pulses still to make in this row
    .asg r4, word
    .asg r5, gen
    .asg r6, rows1
    .asg r7, pulses
    .asg r8, shared
    .asg r9, table
    .asg r10, nhi
    .asg r11, nlo
    .asg r12, n16
    .asg r13, run
    .asg r14, parks
    .asg r15, waited
    .asg r16, most

; sixteen half periods of GCLK
wait16 .macro
    loop w?, n16.w0
    nop
w?:
    .endm

main:
    ldi   r30, 0
    ldi32 shared, HB_SHARED_PRU
    ldi32 table, HB_SHARED_PRU + HB_S_ROWTAB
    ldi   gen, 0                    ; (Linux starts at 1)
    ldi   run, 0
    lbbo  &parks, shared, HB_S_PARKED, 4 ; carry on counting where the last run stopped

look:
    lbbo &tmp, shared, HB_S_GEN, 4
    qbne settings, tmp, gen
    qbeq look, run, 0

pass:
    mov  row, rows1
next_row:
    lbbo &tmp, shared, HB_S_GEN, 4
    qbne settings, tmp, gen
    lsl  tmp, row, 2
    lbbo &word, table, tmp, 4
    mov  r30, word                  ; the row's address; GCLK low
    wait16
    wait16
    mov  left, pulses
pulse:
    set  r30, r30, HB_GCLK_BIT
    loop high, nhi.w0
    nop
high:
    clr  r30, r30, HB_GCLK_BIT
    loop low, nlo.w0
    nop
low:
    sub  left, left, 1
    qbne pulse, left, 0
    set  r30, r30, HB_GCLK_BIT      ; the stretched pulse
    wait16
    clr  r30, r30, HB_GCLK_BIT
    wait16
    wait16
    qbeq park, row, 0
    sub  row, row, 1
    jmp  next_row

park:
    add  parks, parks, 1
    sbbo &parks, shared, HB_S_PARKED, 4
    ldi  waited, 0
waiting:                            ; HB_WAIT_CYCLES a turn
    add  waited, waited, 1
    lbbo &tmp, shared, HB_S_GEN, 4
    qbne settings, tmp, gen
    lbbo &tmp, shared, HB_S_RELEASE, 4
    qbne waiting, tmp, parks
    sbbo &waited, shared, HB_S_WAITED, 4
    lbbo &most, shared, HB_S_WAITMAX, 4
    qbge pass, waited, most         ; (branches if most >= waited)
    sbbo &waited, shared, HB_S_WAITMAX, 4
    jmp  pass

settings:
    mov  gen, tmp
    clr  r30, r30, HB_GCLK_BIT
    lbbo &run, shared, HB_S_RUN, 4
    lbbo &rows1, shared, HB_S_ROWS1, 4
    lbbo &pulses, shared, HB_S_PULSES, 4
    lbbo &nhi, shared, HB_S_NHI, 4
    lbbo &nlo, shared, HB_S_NLO, 4
    lbbo &n16, shared, HB_S_N16, 4
    sbbo &gen, shared, HB_S_ACK, 4
    jmp  look
