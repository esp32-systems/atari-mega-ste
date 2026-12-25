; *******************************************************************************************
;
;       Name :      keys.s
;       Purpose :   Writes a file on A:, and then keeps what the keyboard sends.
;       Date :      25th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
;
;       $70000 is "KEYS", $70004 what each file call gave (longs : create, write, close, open, read, close),
;       $70020 what was read back, $70040 how many bytes the keyboard has sent, and $70080 on the bytes.
;       The joysticks are asked to say when they change, and STE joypads are at $70044.
;
        clr.l   -(sp)                       ; Supervisor
        move.w  #$20,-(sp)
        trap    #1
        addq.l  #6,sp
        lea     $70000,a6
        move.l  a6,a0
        move.w  #255,d0
.clear  clr.l   (a0)+
        dbra    d0,.clear
        lea     $70004,a5
        clr.w   -(sp)                       ; Create
        pea     name(pc)
        move.w  #$3c,-(sp)
        trap    #1
        addq.l  #8,sp
        move.l  d0,(a5)+
        move.w  d0,d7
        pea     text(pc)                    ; Write
        move.l  #20,-(sp)
        move.w  d7,-(sp)
        move.w  #$40,-(sp)
        trap    #1
        lea     12(sp),sp
        move.l  d0,(a5)+
        bsr     close
        clr.w   -(sp)                       ; Open
        pea     name(pc)
        move.w  #$3d,-(sp)
        trap    #1
        addq.l  #8,sp
        move.l  d0,(a5)+
        move.w  d0,d7
        pea     $70020                      ; Read
        move.l  #20,-(sp)
        move.w  d7,-(sp)
        move.w  #$3f,-(sp)
        trap    #1
        lea     12(sp),sp
        move.l  d0,(a5)+
        bsr     close
        move.w  #$2700,sr
        lea     $70080,a5
        moveq   #$14,d0                     ; Joysticks say when they change
        bsr     send
        move.l  #$4b455953,(a6)
.poll   btst    #0,$fffffc00.w
        beq     .no
        move.b  $fffffc02.w,(a5)+
        addq.l  #1,$70040
.no     bra     .poll
send    btst    #1,$fffffc00.w
        beq     send
        move.b  d0,$fffffc02.w
        rts
close   move.w  d7,-(sp)
        move.w  #$3e,-(sp)
        trap    #1
        addq.l  #4,sp
        move.l  d0,(a5)+
        rts
name    dc.b    "A:\WRITTEN.TXT",0
text    dc.b    "Written by keys.s ok",0
        even
