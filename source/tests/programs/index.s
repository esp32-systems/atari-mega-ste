; *******************************************************************************************
;
;       Name :      index.s
;       Purpose :   The disk controller's $D4 command : an interrupt each time the disk goes round.
;       Date :      28th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
;
;       At $70004 : three words, each how long one turn took in 50ths of a second (10, as a disk goes round 5 times in one), then how
;       many interrupts came in the half second after $D0, which stops them (0).
;
        clr.l   -(sp)                       ; Supervisor
        move.w  #$20,-(sp)
        trap    #1
        addq.l  #6,sp
        move.w  #1,$43e.w                   ; TOS isn't to touch the drive
        lea     $70000,a6
        move.l  #$494e4458,(a6)+            ; INDX
        lea     $ffff8606.w,a3
        lea     $ffff8604.w,a4
        lea     $fffffa01.w,a5
        move.b  #14,$ffff8800.w             ; Drive A, side 0
        move.b  $ffff8800.w,d0
        and.b   #$f8,d0
        or.b    #5,d0
        move.b  d0,$ffff8802.w
        move.w  #$80,(a3)
        moveq   #3,d0                       ; To track 0, which starts it turning
        bsr     .command
        bsr     .interrupt
        move.w  #$d4,d0
        bsr     .command
        bsr     .interrupt                  ; The first is part of a turn
        moveq   #2,d5
.turn   move.l  $4ba.w,d6
        bsr     .interrupt
        move.l  $4ba.w,d0
        sub.l   d6,d0
        addq.l  #2,d0
        lsr.l   #2,d0
        move.w  d0,(a6)+
        dbra    d5,.turn
        move.w  #$d0,d0
        bsr     .command
        moveq   #0,d3
        move.l  $4ba.w,d6
        add.l   #100,d6
.none   move.b  (a5),d0
        and.b   #$20,d0
        bne     .on
        addq.w  #1,d3
        move.w  (a4),d0
.on     cmp.l   $4ba.w,d6
        bgt     .none
        move.w  d3,(a6)+
        move.l  #$444f4e45,(a6)+
.end    bra     .end

.command
        move.w  d0,(a4)
        moveq   #60,d1
.pause  dbra    d1,.pause
        rts
.interrupt                                  ; Wait for one, at most 2 seconds, and read the status, which clears it
        move.l  $4ba.w,d7
        add.l   #400,d7
.look   move.b  (a5),d0
        and.b   #$20,d0
        beq     .came
        cmp.l   $4ba.w,d7
        bgt     .look
.came   move.w  (a4),d0
        rts
