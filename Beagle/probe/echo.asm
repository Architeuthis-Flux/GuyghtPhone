; r30 follows a word of the shared RAM (offset OFF), for finding which pin each bit drives
    .retain
    .retainrefs
    .global main
    .sect ".text"
main:
    ldi32 r10, 0x00010000
again:
    lbbo &r1, r10, OFF, 4
    mov r30, r1
    jmp again
