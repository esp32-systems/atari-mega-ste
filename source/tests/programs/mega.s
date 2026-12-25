; *******************************************************************************************
;
;       Name :      mega.s
;       Purpose :   What a Mega STE has : its speeds, interrupt masks, clock and second serial chip.
;       Date :      25th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
;
;       Results are at $70000, after "MEGA", and "DONE" follows.
;
control equ $ffff8e21
        clr.l   -(sp)                       ; Supervisor
        move.w  #$20,-(sp)
        trap    #1
        addq.l  #6,sp
        lea     $70000,a6
        move.l  #$4d454741,(a6)+
        move.w  #$2700,sr
        lea     stack(pc),a7
        clr.b   $fffffa07.w                 ; No MFP
        clr.b   $fffffa09.w
        lea     blank(pc),a0
        move.l  a0,$70.w
        move.w  $ffff9200.w,d0              ; The switches
        lsr.w   #8,d0
        move.b  d0,(a6)+
        move.b  $ffff8e01.w,(a6)+           ; TOS's masks
        move.b  $ffff8e0d.w,(a6)+
        moveq   #0,d6                       ; How much is done in 4 frames, at each setting
.speed  move.b  d6,control.w
        move.b  control.w,(a6)+
        bsr     count
        move.w  d5,d0
        lsr.w   #8,d0
        move.b  d0,(a6)+
        move.b  d5,(a6)+
        addq.w  #1,d6
        cmp.w   #4,d6
        bne     .speed
        clr.b   control.w
;
;       With the vertical blank's bit out of the mask, it doesn't come.
;
        clr.b   $ffff8e01.w
        moveq   #0,d7
        move.w  #$2300,sr
        move.l  #100000,d0
.none   subq.l  #1,d0
        bne     .none
        move.w  #$2700,sr
        move.b  d7,(a6)+
        move.b  #$14,$ffff8e01.w
        bsr     count
        move.b  d7,(a6)+
;
;       The clock : its second bank has a time for an alarm, which can be written.
;
        move.b  #9,$fffffc3b.w
        move.b  #$a,$fffffc25.w
        move.b  #$5,$fffffc27.w
        move.b  $fffffc25.w,d0
        and.b   #15,d0
        move.b  d0,(a6)+
        move.b  $fffffc27.w,d0
        and.b   #15,d0
        move.b  d0,(a6)+
        move.b  #8,$fffffc3b.w
        move.b  $fffffc23.w,d0              ; Tens of seconds are under 6
        and.b   #15,d0
        cmp.b   #6,d0
        scs     (a6)+
;
;       The serial chip : its vector is kept
;
        move.b  $ffff8c81.w,d0
        move.b  #2,$ffff8c81.w
        nop
        move.b  #$5a,$ffff8c81.w
        nop
        move.b  #12,$ffff8c81.w             ; 8 more, and register 4
        nop
        move.b  #$37,$ffff8c81.w
        nop
        move.b  #12,$ffff8c81.w
        nop
        move.b  $ffff8c81.w,(a6)+
        move.l  #$444f4e45,d0               ; Done
        moveq   #3,d1
.out    rol.l   #8,d0
        move.b  d0,(a6)+
        dbra    d1,.out
stay    bra     stay
;
;       Count for 4 frames : reads, writes, and instructions that use the bus less.
;
count   moveq   #0,d7
        moveq   #0,d5
        lea     work(pc),a0
        move.w  #$2300,sr
.start  tst.w   d7
        beq     .start
        moveq   #0,d5
.more   move.w  (a0),d0
        move.w  d0,2(a0)
        mulu    #$5555,d0
        lsl.l   #8,d0
        addq.w  #1,d5
        cmp.w   #5,d7
        bcs     .more
        move.w  #$2700,sr
        rts
blank   addq.w  #1,d7
        rte
work    dc.w    1,2
        even
        ds.b    512
stack   dc.l 0
