; *******************************************************************************************
;
;       Name :      tones.s
;       Purpose :   Plays samples again and again, and sends what it is told to the volume and tone chip.
;       Date :      25th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
;
;       tones.py puts 1000 samples at $60000, 50066 a second, left only. A word at $70004 that isn't 0 is sent, and
;       made 0. $70000 is "TONE" when it is running.
;
        clr.l   -(sp)                       ; Supervisor
        move.w  #$20,-(sp)
        trap    #1
        addq.l  #6,sp
        move.w  #$2700,sr
        clr.l   $70004
        lea     $60000,a0
        move.w  #499,d0
.clear  clr.l   (a0)+
        dbra    d0,.clear
        move.b  #$06,$ffff8903.w            ; From $60000 to $607D0
        clr.b   $ffff8905.w
        clr.b   $ffff8907.w
        move.b  #$06,$ffff890f.w
        move.b  #$07,$ffff8911.w
        move.b  #$d0,$ffff8913.w
        move.b  #3,$ffff8921.w              ; 50066Hz, stereo
        move.b  #3,$ffff8901.w              ; Again and again
        move.w  #$07ff,$ffff8924.w
        move.l  #$544f4e45,$70000
.wait   move.w  $70004,d0
        beq     .wait
        move.w  d0,$ffff8922.w
.sent   cmp.w   #$07ff,$ffff8924.w          ; It turns until it has been sent
        bne     .sent
        clr.w   $70004
        bra     .wait
