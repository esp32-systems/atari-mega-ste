; *******************************************************************************************
;
;       Name :      pads.s
;       Purpose :   Reads the STE's joypads, a row at a time.
;       Date :      25th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
;
;       $70000 is "PADS". $70004 has $FF9202 and $FF9200 for each of the 8 rows, then for none and for all of
;       them. $7002C is 1 if reading a byte of $FF9200 was a bus error, 2 if it wasn't. check.py holds the
;       buttons, so they are read again and again.
;
        clr.l   -(sp)                       ; Supervisor
        move.w  #$20,-(sp)
        trap    #1
        addq.l  #6,sp
        move.w  #$2700,sr
        clr.l   $7002c
        move.l  #$50414453,$70000
again   lea     rows(pc),a0
        lea     $70004,a1
        moveq   #9,d1
.row    move.w  (a0)+,$ffff9202.w
        move.w  $ffff9202.w,(a1)+
        move.w  $ffff9200.w,(a1)+
        dbra    d1,.row
        tst.l   $7002c                      ; The bus error is only tried once
        bne     again
        lea     failed(pc),a0
        move.l  a0,$8.w
        move.b  $ffff9200.w,d0
        move.l  #2,$7002c
        bra     again
failed  move.l  #1,$7002c
        bra     again
rows    dc.w    $fffe,$fffd,$fffb,$fff7,$ffef,$ffdf,$ffbf,$ff7f,$ffff,$ff00
