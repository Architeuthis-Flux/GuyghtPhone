; cycle costs on this PRU, read from its own cycle counter
    .retain
    .retainrefs
    .global main
    .sect ".text"

N   .set 1000

begin .macro
    lbbo &r2, r10, 0xC, 4
    ldi r1, N
    .endm
finish .macro slot
    lbbo &r3, r10, 0xC, 4
    sub r3, r3, r2
    sbbo &r3, r12, slot*4, 4
    .endm

main:
    ldi32 r10, 0x00022000      ; PRU0 control block
    ldi32 r11, 0x00010000      ; shared RAM
    ldi32 r12, 0x00000000      ; own data RAM
    ldi32 r13, 0x00000100
    lbbo &r4, r10, 0, 4
    set r4, r4, 3              ; the cycle counter on
    sbbo &r4, r10, 0, 4
    ldi r30, 0

    begin                      ; 0: nothing between the two reads but the ldi
    finish 0

    begin                      ; 1: sub + qbne
t1: sub r1, r1, 1
    qbne t1, r1, 0
    finish 1

    begin                      ; 2: hardware loop, one instruction
    loop e2, r1
    or r0, r0, r0
e2:
    finish 2

    begin                      ; 3: + 1 byte from shared RAM
t3: lbbo &r5.b0, r11, 0, 1
    sub r1, r1, 1
    qbne t3, r1, 0
    finish 3

    begin                      ; 4: + 4 bytes from shared RAM
t4: lbbo &r5, r11, 0, 4
    sub r1, r1, 1
    qbne t4, r1, 0
    finish 4

    begin                      ; 5: + 1 byte from own data RAM
t5: lbbo &r5.b0, r13, 0, 1
    sub r1, r1, 1
    qbne t5, r1, 0
    finish 5

    begin                      ; 6: + 4 bytes to shared RAM
t6: sbbo &r5, r11, 8, 4
    sub r1, r1, 1
    qbne t6, r1, 0
    finish 6

    begin                      ; 7: + xor on r30's own byte
t7: xor r30.b0, r30.b0, 2
    sub r1, r1, 1
    qbne t7, r1, 0
    finish 7

    begin                      ; 8: hardware loop with a jump inside (jmp, 1 skipped, 1 run)
    loop e8, r1
    jmp j8
    or r0, r0, r0
j8: or r0, r0, r0
e8:
    finish 8

    begin                      ; 9: + 1 byte from shared RAM at a moving address
    mov r6, r11
t9: lbbo &r5.b0, r6, 0, 1
    add r6, r6, 1
    sub r1, r1, 1
    qbne t9, r1, 0
    finish 9

    begin                      ; 10: hardware loop: load byte, add, out
    mov r6, r11
    loop e10, r1
    lbbo &r5.b1, r6, 0, 1
    add r6, r6, 1
    mov r30.b1, r5.b1
e10:
    finish 10

    begin                      ; 11: computed jump into a sled
    ldi r7, $CODE(s11)
t11: jmp r7
    or r0, r0, r0
s11: sub r1, r1, 1
    qbne t11, r1, 0
    finish 11

    sbbo &r30, r12, 12*4, 4    ; what r30 reads back as (7 left bit 1 set or clear)
    ldi32 r3, 0xC0FFEE
    sbbo &r3, r12, 15*4, 4
spin:
    add r8, r8, 1
    jmp spin
