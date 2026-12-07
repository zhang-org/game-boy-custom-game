@ Restarting the game (sb_restart.h). In assembly because it empties the stack and clears the memory it's in.
@
@ It lives in EWRAM, uses nothing in the ROM and calls no BIOS function. So it also works when an emulator has loaded a
@ save state made by another version of the ROM: the memory, this code included, is then the old version's, and every
@ address it has of something in the ROM is wrong.

    .section .ewram, "ax", %progbits
    .arm
    .align 2

    .set RECORD, 0x03007FE0             @ the counters: see restart_record in sb_restart.cpp
    .set RECORD_KEY, 0x58504B31
    .set CRASHES_BEFORE_WAIT, 3         @ this many crashes in a row: wait before the next start
    .set WAIT_FRAMES, 5 * 60

@ [[noreturn]] void sb_restart_entry(int reason): 0 crash, 1 SRAM, 2 another version's save state.
    .global sb_restart_entry
    .type sb_restart_entry, %function
sb_restart_entry:
    mov r4, r0
    mov r10, #0x04000000
    mov r11, #0
    str r11, [r10, #0x208]              @ IME: no interrupts from here on
    msr cpsr_c, #0xD3                   @ supervisor mode: an empty stack for the BIOS
    ldr sp, =0x03007FE0
    msr cpsr_c, #0xDF                   @ system mode (the startup code sets the other stacks)

    @ DMA, timers, sound, interrupts, keypad interrupt, serial port
    add r0, r10, #0xB0
    strh r11, [r0, #0x0A]
    strh r11, [r0, #0x16]
    strh r11, [r0, #0x22]
    strh r11, [r0, #0x2E]
    add r0, r10, #0x100
    strh r11, [r0, #0x02]
    strh r11, [r0, #0x06]
    strh r11, [r0, #0x0A]
    strh r11, [r0, #0x0E]
    strh r11, [r0, #0x28]
    strh r11, [r0, #0x32]
    mov r1, #0x8000
    strh r1, [r0, #0x34]
    str r11, [r10, #0x80]               @ (both volume registers)
    strh r11, [r10, #0x84]
    mov r1, #0xFF00
    orr r1, r1, #0xFF
    mov r1, r1, lsl #16
    str r1, [r10, #0x200]               @ IE = 0, IF: all of them answered

    @ The display: no layers, so a black screen. (VCOUNT is read only. A power-on leaves 1.0 in the affine scales.)
    mov r0, #0
1:  strh r11, [r10, r0]
    add r0, r0, #2
    cmp r0, #0x56
    blo 1b
    mov r1, #0x100
    strh r1, [r10, #0x20]
    strh r1, [r10, #0x26]
    strh r1, [r10, #0x30]
    strh r1, [r10, #0x36]

    mov r0, #0x05000000                 @ palettes
    mov r1, #0x400
    bl clear
    mov r0, #0x07000000                 @ sprites
    mov r1, #0x400
    bl clear
    mov r0, #0x06000000                 @ VRAM
    mov r1, #0x18000
    bl clear

    @ Count it (a byte per reason, up to 255)
    ldr r5, =RECORD
    ldr r6, =RECORD_KEY
    ldmia r5, {r0, r1}
    eor r2, r0, r6
    cmp r2, r1
    movne r0, #0
    mov r4, r4, lsl #3
    mov r1, r0, lsr r4
    and r1, r1, #0xFF
    cmp r1, #0xFF
    movlo r2, #1
    addlo r0, r0, r2, lsl r4
    addlo r1, r1, #1
    eor r2, r0, r6
    stmia r5, {r0, r2}

    cmp r4, #0                          @ crash after crash: wait
    cmpeq r1, #CRASHES_BEFORE_WAIT
    blo 5f
    cmp r4, #0
    bne 5f
    mov r2, #WAIT_FRAMES
3:  ldrh r0, [r10, #6]
    cmp r0, #160
    bhs 3b
4:  ldrh r0, [r10, #6]
    cmp r0, #160
    blo 4b
    subs r2, r2, #1
    bne 3b

5:  mov r0, #0x03000000                 @ IWRAM, all but the counters
    ldr r1, =RECORD - 0x03000000
    bl clear
    str r11, [r5, #0x18]                @ the BIOS's interrupt flags ...
    str r11, [r5, #0x1C]                @ ... and handler
    add r0, r10, #0x200
    strh r11, [r0, #4]                  @ WAITCNT, as after a power-on
    mov r0, #0x08000000                 @ The ROM's first instruction. The startup code (gba_crt0.s) clears EWRAM.
    bx r0

clear:
    str r11, [r0], #4
    subs r1, r1, #4
    bne clear
    bx lr

@ unsigned sb_rom_stamp(): differs between versions of the ROM. The startup code's table of addresses, which is at the same
@ place in every ROM: where the code and data end moves with every change of their size.
    .global sb_rom_stamp
    .type sb_rom_stamp, %function
sb_rom_stamp:
    ldr r1, =0x080001D0
    ldmia r1, {r0, r1, r2, r3, r12}     @ up to 0x80001E3: where .data and IWRAM's contents are
    add r0, r0, r1, ror #7
    add r0, r0, r2, ror #11
    add r0, r0, r3, ror #17
    add r0, r0, r12, ror #23
    bx lr

@ void sb_watchdog_vblank(): the gift ROM's V-Blank interrupt (restart_watchdog_start()).
    .global sb_watchdog_vblank
    .type sb_watchdog_vblank, %function
sb_watchdog_vblank:
    push {r4, lr}
    bl sb_rom_stamp
    ldr r4, =sb_watchdog
    ldmia r4, {r1, r2, r3, r12}         @ the stamp, frames stuck, the longest allowed, where the stack ends
    cmp r0, r1
    movne r0, #2
    bne sb_restart_entry
    cmp sp, r12                         @ the stack runs over the variables: a crash, before they get saved
    movlo r0, #0
    blo sb_restart_entry
    add r2, r2, #1
    str r2, [r4, #4]
    cmp r2, r3
    movhi r0, #0
    bhi sb_restart_entry
    ldr r0, [r4, #16]                   @ Butano's own handler
    pop {r4, lr}
    bx r0

    .ltorg
