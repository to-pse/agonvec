; SPDX-License-Identifier: GPL-3.0-or-later
; Xorshift16(7,9,8). ADL: pointer at SP+3, uint16_t result in HL.
        .assume adl=1
        .section .text
        .global _av_rng16_next

_av_rng16_next:
        ld hl,3
        add hl,sp
        ld iy,(hl)
        ld l,(iy)
        ld h,(iy+1)

        ; x ^= x << 7: update H, defer the L bit 7 change.
        ld a,h
        rra                     ; carry = H bit 0
        ld a,l
        rra
        xor h
        ld h,a

        ; x ^= x >> 9: combine H >> 1 with the deferred L bit 0 << 7.
        ld a,l
        rra
        ld a,h
        rra
        xor l
        ld l,a
        ld (iy),a
        xor h                   ; x ^= x << 8
        ld h,a
        ld (iy+1),a
        ret
