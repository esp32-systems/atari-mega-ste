; *******************************************************************************************
;
;       Name :      timing.s
;       Purpose :   How long things take, by reading the video counter afterwards.
;       Date :      25th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
;
;       Each test starts at the same cycle of the frame's first line, does something, then reads the
;       counter's low byte (2 is 4 cycles). Results are bytes at $70000, after "TIME", and "DONE" follows.
;
count   equ $ffff8209
        clr.l   -(sp)                       ; Supervisor
        move.w  #$20,-(sp)
        trap    #1
        addq.l  #6,sp
        move.w  #$2700,sr
        lea     stack(pc),a7
        clr.b   $fffffa07.w                 ; No MFP
        clr.b   $fffffa09.w
        move.b  #2,$ffff820a.w              ; 50Hz, low, at $68000
        clr.b   $ffff8260.w
        move.b  #6,$ffff8201.w
        move.b  #$80,$ffff8203.w
        lea     $70000,a6
        move.l  #$54494d45,(a6)+
        lea     tests(pc),a5
next    move.w  (a5)+,d6
        beq     ints
        lea     tests(pc),a4
        add.w   d6,a4
        bsr     sync
        jsr     (a4)
        move.b  d0,(a6)+
        bra     next
;
;       To a cycle in the first line.
;
sync    lea     count.w,a0
        lea     $ffff8207.w,a1
.end    cmp.b   #$fd,(a1)                   ; The frame's end : $68000 + 32000 = $6FD00
        bne     .end
.top    cmp.b   #$80,(a1)
        bne     .top
        moveq   #0,d0
        moveq   #40,d1
.go     move.b  (a0),d0
        beq     .go
        sub.b   d0,d1
        lsl.l   d1,d1
        moveq   #0,d0
        rts

tests   dc.w t0-tests,t1-tests,t2-tests,t3-tests,t4-tests,t5-tests,t6-tests,t7-tests,t8-tests,t9-tests
        dc.w t10-tests,t11-tests,t12-tests,t13-tests,t14-tests,t15-tests,t16-tests,t17-tests,t18-tests,t19-tests
        dc.w t20-tests,t21-tests,t22-tests,t23-tests,0
t0      move.b  (a0),d0
        rts
t1      nop
        move.b  (a0),d0
        rts
t2      move.b  count.w,d0
        rts
t3      move.b  count,d0
        rts
t4      move.w  $ffff8208.w,d0
        rts
t5      move.b  $fffffa01.w,d1              ; MFP
        move.b  (a0),d0
        rts
t6      move.b  $fffffc00.w,d1              ; ACIA
        move.b  (a0),d0
        rts
t7      move.b  $fffffc00.w,d1
        move.b  $fffffc04.w,d1
        move.b  (a0),d0
        rts
t8      move.b  $ffff8800.w,d1              ; YM2149
        move.b  (a0),d0
        rts
t9      move.w  $ffff8240.w,d1
        move.b  (a0),d0
        rts
t10     move.w  d1,$ffff8242.w
        move.b  (a0),d0
        rts
t11     movem.l d0-d3,$ffff8250.w
        move.b  (a0),d0
        rts
t12     moveq   #3,d1                       ; 6 + 2n cycles
        lsl.w   d1,d2
        move.b  (a0),d0
        rts
t13     exg     d1,d2                       ; 6 and 6 : 8 and 8
        exg     d1,d2
        move.b  (a0),d0
        rts
t14     mulu    #$5555,d1
        move.b  (a0),d0
        rts
t15     move.l  #100000,d1
        divu    #7,d1
        move.b  (a0),d0
        rts
t16     moveq   #5,d1
.loop   dbra    d1,.loop
        move.b  (a0),d0
        rts
t17     nop                                 ; Past the line's end, and into the next
        rept 120
        nop
        endr
        move.b  (a0),d0
        rts
t18
        rept 60
        nop
        endr
        move.b  (a0),d0
        rts
t19     move.b  #$aa,$fffffa1f.w            ; A write to the MFP
        move.b  (a0),d0
        rts
t20     move.b  #14,$ffff8800.w
        move.b  $ffff8800.w,$ffff8802.w
        move.b  (a0),d0
        rts
t21     movep.w -1(a0),d0
        rts
t22     bset    #0,$fffffa1f.w              ; Read, then write
        move.b  (a0),d0
        rts
t23     move.l  $ffff8206.w,d0
        rts
;
;       Interrupts : stopped, then the handler waits, and reads the counter in the next line with a picture.
;
ints    move.b  #$ee,(a6)+
        lea     handler(pc),a1
        move.l  a1,$68.w                    ; The horizontal blank
        move.l  a1,$70.w                    ; and the vertical
        bsr     sync
        stop    #$2100
        move.b  d0,(a6)+
        bsr     sync
        rept 40
        nop
        endr
        stop    #$2100
        move.b  d0,(a6)+
        bsr     sync                        ; While it is running nops
        move.w  #$2100,sr
        rept 200
        nop
        endr
        move.w  #$2700,sr
        move.b  d0,(a6)+
        bsr     sync                        ; Not stopped, in a long instruction
        move.w  #$2100,sr
        moveq   #-1,d1
        rept 10
        mulu    d1,d1
        endr
        rept 80
        nop
        endr
        move.w  #$2700,sr
        move.b  d0,(a6)+
        clr.b   (a6)+                       ; (To an even address)
;
;       The vertical blank : how many loops until the picture starts.
;
        lea     vertical(pc),a1
        move.l  a1,$70.w
        bsr     sync
        stop    #$2300
        move.w  d5,(a6)+
        move.b  #0,$ffff820a.w              ; 60Hz
        bsr     sync
        stop    #$2300
        move.w  d5,(a6)+
        move.b  #2,$ffff820a.w
;
;       The MFP. Timer A is divided by 4, and read after some cycles. Then its interrupt.
;
        move.b  #$48,$fffffa17.w
        bsr     sync
        clr.b   $fffffa19.w
        move.b  #200,$fffffa1f.w
        move.b  #1,$fffffa19.w
        rept 100
        nop
        endr
        move.b  $fffffa1f.w,(a6)+
        rept 100
        nop
        endr
        move.b  $fffffa1f.w,(a6)+
        clr.b   $fffffa19.w
        lea     timer(pc),a1
        move.l  a1,$134.w
        move.l  a1,$120.w
        move.b  #$20,$fffffa07.w
        move.b  #$20,$fffffa13.w
        bsr     sync
        move.b  #40,$fffffa1f.w
        move.b  #1,$fffffa19.w
        stop    #$2500
        move.b  d0,(a6)+
        clr.b   $fffffa19.w
        clr.b   $fffffa07.w
        move.b  #1,$fffffa07.w              ; Timer B : the end of the picture's lines
        move.b  #1,$fffffa13.w
        bsr     sync
        clr.b   $fffffa1b.w
        move.b  #1,$fffffa21.w
        move.b  #8,$fffffa1b.w
        stop    #$2500
        move.b  d0,(a6)+
        clr.b   $fffffa1b.w
        clr.b   $fffffa07.w
        move.b  #$ee,(a6)+
        move.l  a6,d0
        addq.l  #1,d0
        and.b   #$fe,d0
        move.l  d0,a6
        move.l  #$444f4e45,(a6)+            ; Done
        move.w  #$070,$ffff8240.w
stay    bra     stay

handler
        rept 45
        nop
        endr
        move.b  (a0),d0
        rte
timer   move.b  (a0),d0
        clr.b   $fffffa0f.w
        rte
vertical moveq  #0,d5
.wait   addq.w  #1,d5
        tst.b   (a0)
        beq     .wait
        rte
        even
        ds.b    512
stack   dc.l 0
