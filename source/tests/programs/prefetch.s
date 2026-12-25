; *******************************************************************************************
;
;       Name :      prefetch.s
;       Purpose :   Instructions that write over the ones after them, which may have been fetched already.
;       Date :      25th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
;
;       Each in the table is copied to memory, followed by 0, 1 or 2 NOPs, and MOVEQ #1,D0, which it writes over.
;       The result is D0 : 1 if the old one was done. Results are bytes at $70000, after "PREF", and "DONE" follows.
;
        clr.l   -(sp)                       ; Supervisor
        move.w  #$20,-(sp)
        trap    #1
        addq.l  #6,sp
        move.w  #$2700,sr
        lea     stack(pc),a7
        lea     $70000,a6
        move.l  #$50524546,(a6)+
        lea     table(pc),a5
next    move.w  (a5)+,d7                    ; Its words
        beq     done
        moveq   #0,d4                       ; NOPs
again   lea     $60000,a3
        move.l  a5,a0
        move.w  d7,d0
        subq.w  #1,d0
.copy   move.w  (a0)+,(a3)+
        dbra    d0,.copy
        move.w  d4,d0
        beq     .none
        subq.w  #1,d0
.nop    move.w  #$4e71,(a3)+
        dbra    d0,.nop
.none   move.l  a3,a2                       ; Where it writes
        lea     1(a3),a4
        lea     2(a3),a1
        move.l  #$70014e71,(a3)+
        move.l  #$4e714e75,(a3)+
        lea     word(pc),a0
        moveq   #0,d0
        move.w  #$7002,d1
        moveq   #3,d2
        move.l  #$70024e71,d3
        moveq   #1,d6
        jsr     $60000
        move.b  d0,(a6)+
        addq.w  #1,d4
        cmp.w   #3,d4
        bne     again
        add.w   d7,d7
        add.w   d7,a5
        bra     next
done    move.l  #$444f4e45,d0               ; Done
        moveq   #3,d1
.out    rol.l   #8,d0
        move.b  d0,(a6)+
        dbra    d1,.out
stay    bra     stay

word    dc.w    $7002
table   dc.w    1
        eor.w   d2,(a2)
        dc.w    1
        add.w   d6,(a2)
        dc.w    1
        addq.w  #1,(a2)
        dc.w    1
        clr.w   (a2)
        dc.w    1
        bset    d6,(a4)
        dc.w    1
        st      (a4)
        dc.w    1
        move.w  d1,(a2)
        dc.w    1
        move.w  d1,-(a1)
        dc.w    1
        move.w  (a0),(a2)
        dc.w    1
        move.b  d1,(a4)
        dc.w    1
        move.l  d3,(a2)
        dc.w    2
        move.w  d1,0(a2)
        dc.w    2
        movem.w d1,(a2)
        dc.w    0
        ds.b    512
stack   dc.l 0
