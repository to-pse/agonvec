; SPDX-License-Identifier: GPL-3.0-or-later
; MOS 3.0+, ADL, MB=0. Return lookup status in A, store HL via the first argument.
        .assume adl=1
        .include "agon/mos.inc"
        .section .text
        .global _av_mos_lookup_readvar
_av_mos_lookup_readvar:
        push ix
        push iy
        ld bc,0x0a00           ; B=readVarVal, C=0
        ld a,mos_getfunction
        rst.lil 08h
        ld ix,0
        add ix,sp
        ld ix,(ix+9)           ; saved IY, IX, return address
        ld (ix+0),hl
        pop iy
        pop ix
        ret
