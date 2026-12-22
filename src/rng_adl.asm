; SPDX-License-Identifier: GPL-3.0-or-later
; Two-word xorshift with sum output. See rng.c for the recurrence.
; agondev ADL: 3-byte argument slots, uint16_t result in HL, IX preserved.
        .assume adl=1
        .section .text
        .global _av_rng_seed
        .global _av_rng_next
        .global _av_rng_bounded

_av_rng_seed:
        ld iy,0
        add iy,sp
        ld de,(iy+6)
        ld iy,(iy+3)
        ld (iy),de              ; third byte overlaps y, set below
        ld (iy+2),0x37
        ld (iy+3),0x9e
        ld b,7
.Lwarm:
        push bc
        call .Lstep
        pop bc
        djnz .Lwarm
        ret

_av_rng_next:
        ld iy,0
        add iy,sp
        ld iy,(iy+3)
.Lstep:
        ld de,(iy)              ; DE = x, HL = y
        ld l,(iy+2)
        ld h,(iy+3)
        ld (iy),hl              ; x' = y, third byte overwritten below
        ld a,h
        srl a                   ; low byte of y >> 9
        xor l
        xor e
        ld c,a
        ld a,d
        xor e
        ld d,a                  ; DE = t = x ^ (x << 8)
        xor h                   ; A:C = y ^ (y >> 9) ^ t
        srl d
        rr e
        srl d
        rr e
        srl d
        rr e
        xor d
        ld d,a
        ld (iy+3),a
        ld a,c
        xor e
        ld e,a
        ld (iy+2),a             ; y' = DE
        add hl,de               ; return y + y' modulo 65536
        ret

_av_rng_bounded:
        ld iy,0
        add iy,sp
        ld bc,(iy+6)
        ld iy,(iy+3)
        push bc
        call .Lstep
        pop bc
        ; High half of HL * BC. Start with DE = (HL * C) >> 8.
        ld d,l
        ld e,c
        mlt de
        ld a,d
        ld d,h
        ld e,c
        mlt de
        add a,e
        ld e,a
        ld a,d
        adc a,0
        inc b
        dec b
        jr nz,.Lwide
        ld l,a                  ; limit < 256
        ld h,0
        ret
.Lwide:
        ld d,a
        ld c,l
        ld l,b
        mlt hl                  ; H * B
        mlt bc                  ; L * B
        ld a,c
        add a,e
        ld a,b
        adc a,d
        ld e,a
        ld a,0
        adc a,0
        ld d,a                  ; DE = (L * B + old DE) >> 8, including carry
        add hl,de
        ret
