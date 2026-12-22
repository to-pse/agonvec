; SPDX-License-Identifier: GPL-3.0-or-later
; av_input_read(out, map, raw), agondev ADL: three 3-byte stack slots.
; Preserve IX; use AF, BC, DE, HL. See input.c for the C equivalent.
        .assume adl=1
        .section .text
        .global _av_input_read
_av_input_read:
        push ix
        ld ix,0
        add ix,sp
        ld hl,(ix+6)            ; out: keys, joy1, joy2
        ld de,(ix+12)           ; D = fire, E = directions
        ld ix,(ix+9)            ; live MOS keyboard map

        ; Space and cursor keys. Read each bitmap byte once.
        ld a,(ix+12)
        and 4
        ld b,a
        ld a,(ix+15)
        and 2
        or b
        add a,a
        ld b,a
        ld a,(ix+3)
        and 2
        or b
        add a,a
        ld b,a
        ld a,(ix+5)
        and 2
        or b
        ld b,a
        ld a,(ix+7)
        rrca
        and 1
        or b
        ld (hl),a

        ; Shift pairs from high to low: F2, F1, right, left, down, up.
        ; B collects port 1 (odd bits), C port 2 (even bits).
        ld a,d
        .rept 2
        add a,a
        rl b
        add a,a
        rl c
        .endr
        ld a,e
        .rept 4
        add a,a
        rl b
        add a,a
        rl c
        .endr
        ; Invert active-low signals; discard the two old high bits.
        inc hl
        ld a,b
        cpl
        and 63
        ld (hl),a
        inc hl
        ld a,c
        cpl
        and 63
        ld (hl),a
        pop ix
        ret
