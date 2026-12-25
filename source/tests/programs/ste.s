; *******************************************************************************************
;
;       Name :      ste.s
;       Purpose :   The STE's scrolling, line offset, video address and colours. And medium resolution.
;       Date :      25th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
;
;       Bands of 16 lines, each with something else set in the line before it. The counter after each
;       is at $70004.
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
        lea     $60000,a0                   ; A pattern that differs along the memory
        moveq   #0,d0
.fill   move.w  d0,d1
        lsr.w   #3,d1
        move.w  d1,(a0)+
        move.w  d0,d2
        lsl.w   #5,d2
        move.w  d2,(a0)+
        move.w  #$f0f0,(a0)+
        move.w  #$00ff,(a0)+
        addq.w  #8,d0
        cmp.l   #$6ffe0,a0
        blt     .fill
        lea     palette(pc),a0
        lea     $ffff8240.w,a1
        moveq   #15,d0
.pal    move.w  (a0)+,(a1)+
        dbra    d0,.pal
        lea     nothing(pc),a0
        move.l  a0,$68.w
        move.l  a0,$70.w
        stop    #$2300
        stop    #$2300
        lea     vertical(pc),a0
        move.l  a0,$70.w
wait    stop    #$2300
        bra     wait
nothing rte

vertical
        move.w  #$2700,sr
        clr.b   $ffff8264.w
        clr.b   $ffff8265.w
        clr.b   $ffff820f.w
        clr.b   $ffff8260.w
        lea     $ffff8209.w,a5
        lea     $70000,a6
        move.l  #$53544520,(a6)+
        lea     bands(pc),a4
.wait   move.b  (a5),d0                     ; For the picture : its low byte is 2 until then
        cmp.b   #2,d0
        beq     .wait
        moveq   #42,d1
        sub.b   d0,d1
        lsl.l   d1,d1
        rept 72                             ; To after the picture's end
        nop
        endr
;
;       A band : the registers are set after the line's end, then 16 lines pass.
;
.band   move.w  (a4)+,d0                    ; 8     Which register, or 0 for the end
        beq     .done                       ; 12
        move.w  d0,a0                       ; 4
        move.b  (a4)+,(a0)                  ; 12
        move.b  (a4)+,$ffff820f.w           ; 16    The offset
        move.w  #14,d7                      ; 8
.line   rept 125
        nop
        endr
        dbra    d7,.line                    ; 12 (16 at the end)
        rept 88
        nop
        endr
        move.b  $ffff8205.w,(a6)+           ; 16 each
        move.b  $ffff8207.w,(a6)+
        move.b  $ffff8209.w,(a6)+
        nop
        nop
        bra     .band                       ; 12
.done   clr.b   (a6)+
        move.l  #$444f4e45,(a6)+
        rte

bands   dc.w    $8265,$0000                 ; Nothing
        dc.w    $8265,$0100                 ; Scrolled by 1, 7 and 15
        dc.w    $8265,$0700
        dc.w    $8265,$0f00
        dc.w    $8265,$0510                 ; With an offset too
        dc.w    $8264,$0000                 ; No scroll, only the offset
        dc.w    $8265,$0050
        dc.w    $8264,$0500                 ; Without the prefetch
        dc.w    $8264,$0000
        dc.w    $8207,$8000                 ; The address changed
        dc.w    $8260,$0100                 ; Medium
        dc.w    0
palette dc.w    $000,$800,$100,$900,$080,$010,$090,$008,$001,$009,$fff,$777,$888,$f0f,$0ff,$ff0
