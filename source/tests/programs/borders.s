; *******************************************************************************************
;
;       Name :      borders.s
;       Purpose :   Colour changes in a line, and each border removed.
;       Date :      25th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
;
;       The video counter is stored at $70000 after each part, so that the numbers can be compared.
;
        clr.l   -(sp)                       ; Supervisor
        move.w  #$20,-(sp)
        trap    #1
        addq.l  #6,sp
        move.w  #$2700,sr
        clr.b   $fffffa07.w                 ; No MFP
        clr.b   $fffffa09.w
        move.b  #2,$ffff820a.w              ; 50Hz, low, at $60000
        clr.b   $ffff8260.w
        move.b  #6,$ffff8201.w
        clr.b   $ffff8203.w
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
        lea     nothing(pc),a0              ; The first two blanks do nothing, as one is waiting already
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
        lea     $ffff820a.w,a0
        lea     $ffff8260.w,a1
        lea     $ffff8240.w,a3
        lea     $ffff8209.w,a5
        lea     $70000,a6
        move.l  #$424f5244,(a6)+
        moveq   #0,d3                       ; 60Hz and low
        moveq   #2,d4                       ; 50Hz and high
        move.w  #1415,d0                    ; To near the end of line 33
.top    dbra    d0,.top
        rept 13
        nop
        endr
        move.b  d3,(a0)                     ; The top border
        rept 60
        nop
        endr
        move.b  d4,(a0)
        moveq   #0,d0                       ; To a cycle in the first line
        moveq   #40,d1
.go     move.b  (a5),d0
        beq     .go
        sub.b   d0,d1
        lsl.l   d1,d1
        rept 80                             ; To the end of the line
        nop
        endr
;
;       30 lines, each with 8 changes of colour.
;
        moveq   #29,d7
.colour lea     colours(pc),a2              ; 8
        rept 20
        nop
        endr
        rept 8
        move.w  (a2)+,(a3)                  ; 12 each
        endr
        clr.w   (a3)                        ; 12
        rept 65
        nop
        endr
        bsr     delay                       ; (40)
        nop
        dbra    d7,.colour                  ; 12
        nop                                 ; (It takes 4 more when it ends)
;
;       100 lines with no left or right border.
;
        moveq   #99,d7
.full   move.b  d4,(a1)                     ; High, then low
        move.b  d3,(a1)
        rept 90
        nop
        endr
        move.b  d3,(a0)                     ; 60Hz, then 50Hz
        move.b  d4,(a0)
        rept 13
        nop
        endr
        move.b  d4,(a1)
        move.b  d3,(a1)
        rept 10
        nop
        endr
        dbra    d7,.full
        moveq   #19,d7
;
;       20 with only the right removed, and 20 with only the left.
;
.right  rept 94
        nop
        endr
        move.b  d3,(a0)
        move.b  d4,(a0)
        rept 27
        nop
        endr
        dbra    d7,.right
        moveq   #19,d7
.left   move.b  d4,(a1)
        move.b  d3,(a1)
        rept 121
        nop
        endr
        dbra    d7,.left
        moveq   #56,d7                      ; To line 262
.plain  rept 125
        nop
        endr
        dbra    d7,.plain
        rept 95
        nop
        endr
        move.b  d3,(a0)                     ; The bottom border
        rept 34
        nop
        endr
        move.b  d4,(a0)
        move.w  #800,d0
.after  dbra    d0,.after
        move.b  $ffff8205.w,(a6)+
        move.b  $ffff8207.w,(a6)+
        move.w  #1100,d0
.last   dbra    d0,.last
        move.b  $ffff8205.w,(a6)+           ; All of it
        move.b  $ffff8207.w,(a6)+
        move.b  $ffff8209.w,(a6)+
        clr.b   (a6)+
        move.l  #$444f4e45,(a6)+
        rte
delay   nop
        rts
colours dc.w    $700,$070,$007,$770,$077,$707,$777,$333
palette dc.w    $000,$700,$070,$007,$770,$077,$707,$777,$300,$030,$003,$330,$033,$303,$333,$555
