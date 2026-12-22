; SPDX-License-Identifier: GPL-3.0-or-later
; Probe binaries only. Mark 2048 free bytes below our return address.
        .assume adl=1
        .section .bss
.Lbottom:
        .space 3
        .section .text
        .global _mark_stack
_mark_stack:
        ld hl,-2048
        add hl,sp
        ld (.Lbottom),hl
        ld (hl),0xa5
        ex de,hl
        ld hl,(.Lbottom)
        inc de
        ld bc,2047
        ldir
        ret

        .global _stack_used
_stack_used:
        ld hl,(.Lbottom)
        ld bc,2048
        ld a,0xa5
.Lscan:
        cpi
        jr nz,.Lchanged
        jp pe,.Lscan
        ld hl,3
        ret
.Lchanged:
        ld hl,4                 ; include the changed byte and return address
        add hl,bc
        ret
