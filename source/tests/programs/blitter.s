; *******************************************************************************************
;
;       Name :      blitter.s
;       Purpose :   Blits with any registers, and a sum of the memory after each.
;       Date :      25th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
;
;       224 sums of 32 bits at $70004, each of memory, and the registers afterwards. Then the time that
;       one takes, in the two ways that it can share the bus.
;
        clr.l   -(sp)                       ; Supervisor
        move.w  #$20,-(sp)
        trap    #1
        addq.l  #6,sp
        move.w  #$2700,sr
        clr.b   $fffffa07.w                 ; No MFP
        clr.b   $fffffa09.w
        lea     $60000,a0                   ; Fill the memory
        move.l  #$12345678,d6
        move.w  #$1fff,d0
.fill   bsr     random
        move.l  d6,(a0)+
        dbra    d0,.fill
        lea     $ffff8a00.w,a5
        lea     $70000,a6
        move.l  #$424c4954,(a6)+
        move.w  #223,d7
.blit   lea     (a5),a0                     ; Halftone
        moveq   #7,d0
.half   bsr     random
        move.l  d6,(a0)+
        dbra    d0,.half
        bsr     random
        move.l  d6,d0                       ; Increments, even, -14 to 14
        and.l   #$000e000e,d0
        btst    #20,d6
        beq     .up
        neg.w   d0
.up     btst    #21,d6
        beq     .up2
        swap    d0
        neg.w   d0
        swap    d0
.up2    move.l  d0,$20(a5)                  ; Source x and y
        bsr     random
        move.l  d6,d0
        and.l   #$0ffe,d0
        add.l   #$62000,d0
        move.l  d0,$24(a5)                  ; Source
        bsr     random
        move.l  d6,$28(a5)                  ; End masks
        bsr     random
        move.w  d6,$2c(a5)
        bsr     random
        move.l  d6,d0
        and.l   #$000e001e,d0
        btst    #22,d6
        beq     .down
        neg.w   d0
.down   move.l  d0,$2e(a5)                  ; Destination x and y
        bsr     random
        move.l  d6,d0
        and.l   #$0ffe,d0
        add.l   #$65000,d0
        move.l  d0,$32(a5)                  ; Destination
        bsr     random
        move.l  d6,d0
        and.l   #$0007000f,d0
        add.l   #$00010001,d0
        move.l  d0,$36(a5)                  ; Counts
        bsr     random
        move.w  d6,d0
        and.w   #$030f,d0
        move.w  d0,$3a(a5)                  ; What it does
        bsr     random
        move.b  d6,d0
        and.b   #$cf,d0
        move.b  d0,$3d(a5)                  ; Skew
        move.l  d6,d0
        swap    d0
        and.b   #$2f,d0
        or.b    #$c0,d0
        move.b  d0,$3c(a5)                  ; Go, without sharing
        nop
        nop
        moveq   #0,d5                       ; Sum the memory
        lea     $60000,a0
        move.w  #$1fff,d0
.sum    add.l   (a0)+,d5
        rol.l   #1,d5
        dbra    d0,.sum
        add.l   $24(a5),d5                  ; and the registers
        rol.l   #1,d5
        add.l   $32(a5),d5
        rol.l   #1,d5
        add.l   $36(a5),d5
        rol.l   #1,d5
        moveq   #0,d0
        move.b  $3c(a5),d0
        add.l   d0,d5
        move.l  d5,(a6)+
        dbra    d7,.blit
        move.l  #$444f4e45,(a6)+
;
;       How long : 4000 words, shared, and not. Timer A counts in 1/38400ths of a second.
;
        moveq   #1,d7
        move.b  #$80,d6
.time   clr.l   $20(a5)
        move.l  #$60000,$24(a5)
        move.l  #-1,$28(a5)
        move.w  #-1,$2c(a5)
        clr.l   $2e(a5)
        move.l  #$66000,$32(a5)
        move.l  #$00640028,$36(a5)
        move.w  #$0203,$3a(a5)
        clr.b   $3d(a5)
        clr.b   $fffffa19.w
        clr.b   $fffffa1f.w
        move.b  #5,$fffffa19.w              ; Divided by 64
        move.b  d6,$3c(a5)
        nop
.busy   btst    #7,$3c(a5)
        bne     .busy
        move.b  $fffffa1f.w,(a6)+
        move.b  #$c0,d6
        dbra    d7,.time
        move.w  #$ffff,(a6)+
        move.w  #$070,$ffff8240.w
stay    bra     stay

random  move.l  d6,d1                       ; x ^= x << 13, >> 17, << 5
        moveq   #13,d2
        lsl.l   d2,d1
        eor.l   d1,d6
        move.l  d6,d1
        moveq   #17,d2
        lsr.l   d2,d1
        eor.l   d1,d6
        move.l  d6,d1
        lsl.l   #5,d1
        eor.l   d1,d6
        rts
