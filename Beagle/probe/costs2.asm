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
    ldi32 r10, 0x00022000
    ldi32 r11, 0x00010000
    ldi32 r12, 0x00000000
    lbbo &r4, r10, 0, 4
    set r4, r4, 3
    sbbo &r4, r10, 0, 4
    ldi r30, 0
    ldi r20, 0
    ldi r21, 1
    ldi32 r22, 70000
    ldi r23, 3

    begin                      ; 0: empty
    finish 0

    begin                      ; 1: loop of count 0 (register) around one add
t1: loop e1, r20
    add r24, r24, 1
e1: sub r1, r1, 1
    qbne t1, r1, 0
    finish 1
    sbbo &r24, r12, 20*4, 4    ; how many times the body ran with count 0

    begin                      ; 2: loop of count 1
t2: loop e2, r21
    add r25, r25, 1
e2: sub r1, r1, 1
    qbne t2, r1, 0
    finish 2

    begin                      ; 3: loop of count 3
t3: loop e3, r23
    add r25, r25, 1
e3: sub r1, r1, 1
    qbne t3, r1, 0
    finish 3

    lbbo &r2, r10, 0xC, 4      ; 4: one loop of count 70000
    loop e4, r22
    add r26, r26, 1
e4: lbbo &r3, r10, 0xC, 4
    sub r3, r3, r2
    sbbo &r3, r12, 4*4, 4
    sbbo &r26, r12, 21*4, 4

    begin                      ; 5: lbbo 8 bytes
t5: lbbo &r5, r11, 0, 8
    sub r1, r1, 1
    qbne t5, r1, 0
    finish 5

    begin                      ; 6: lbbo 16 bytes
t6: lbbo &r5, r11, 0, 16
    sub r1, r1, 1
    qbne t6, r1, 0
    finish 6

    begin                      ; 7: lbbo 32 bytes
t7: lbbo &r5, r11, 0, 32
    sub r1, r1, 1
    qbne t7, r1, 0
    finish 7

    begin                      ; 8: jal + return
t8: jal r29.w0, sub8
    sub r1, r1, 1
    qbne t8, r1, 0
    finish 8

    begin                      ; 9: sbbo 1 byte own RAM
t9: sbbo &r5.b0, r12, 200, 1
    sub r1, r1, 1
    qbne t9, r1, 0
    finish 9

    ldi32 r30, 0x000A0000      ; byte writes to r30 leave the other bytes alone?
    ldi r5, 0x21
    lsl r30.b1, r5.b0, 1
    xor r30.b2, r30.b2, 2
    sbbo &r30, r12, 22*4, 4    ; expect 0x00084200
    ldi r30, 0

    ldi32 r3, 0xC0FFEE
    sbbo &r3, r12, 15*4, 4
spin:
    jmp spin
sub8:
    jmp r29.w0
