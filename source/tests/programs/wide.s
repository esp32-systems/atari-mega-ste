; *******************************************************************************************
;
;       Name :      wide.s
;       Purpose :   The STE's 336 pixel lines : how far the video address goes in four of them.
;       Date :      28th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
;
;       Three pictures. In the first nothing is written. In the second 1 goes to $FF8265 and then 0 to $FF8264 at once, so each
;       line fetches 8 bytes more. In the third there is too long between them, so it doesn't. At $70004, two bytes each : what the
;       low byte of the address went up by in four lines.
;
        clr.l   -(sp)                       ; Supervisor
        move.w  #$20,-(sp)
        trap    #1
        addq.l  #6,sp
        move.w  #$2700,sr
        clr.b   $fffffa07.w                 ; No MFP
        clr.b   $fffffa09.w
        move.b  #2,$ffff820a.w              ; 50Hz, low, at $60002
        clr.b   $ffff8260.w
        move.b  #6,$ffff8201.w
        clr.b   $ffff8203.w
        move.b  #2,$ffff820d.w
        clr.b   $ffff820f.w
        clr.b   $ffff8264.w
        clr.b   $ffff8265.w
        lea     nothing(pc),a0
        move.l  a0,$68.w
        move.l  a0,$70.w
        lea     $70000,a6
        move.l  #$57494445,(a6)+            ; WIDE
        lea     $ffff8264.w,a4
        lea     $ffff8265.w,a3
        stop    #$2300
        stop    #$2300
        bsr     .measure                    ; Nothing written
        move.b  #1,(a3)
        clr.b   (a4)
        stop    #$2300
        bsr     .measure                    ; Wide
        clr.b   (a3)
        clr.b   (a4)
        stop    #$2300
        stop    #$2300
        move.b  #1,(a3)
        rept 20
        nop
        endr
        clr.b   (a4)
        stop    #$2300
        bsr     .measure                    ; Too late
        clr.b   (a3)
        move.l  #$444f4e45,(a6)+
.end    bra     .end
nothing rte
;
;       Wait for the picture, go to about the middle of the border after a line, and see what the address is there, and 4 lines on.
;
.measure
        move.w  #$2700,sr
        lea     $ffff8209.w,a5
.wait   cmp.b   #2,(a5)
        beq     .wait
        rept 116                            ; About 460 cycles
        nop
        endr
        move.b  (a5),d0
        rept 509                            ; 2048 with the two reads
        nop
        endr
        move.b  (a5),d1
        sub.b   d0,d1
        clr.b   (a6)+
        move.b  d1,(a6)+
        rts
