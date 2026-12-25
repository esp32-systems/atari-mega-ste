; *******************************************************************************************
;
;       Name :      harddisk.s
;       Purpose :   Writes files on the hard disk, and reads them back. It runs from C:'s AUTO folder.
;       Date :      25th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
;
;       From $70000 : "HARD", then longs. The drive that it started from, the drives there are, what making a directory
;       gave, creating a file in it, writing 100,000 bytes, closing, opening, reading, how many bytes were wrong,
;       and closing. If it can't be created, they are left out. Then what opening C:\README.TXT gave, and its first 16 bytes.
;
size    equ     100000
        clr.l   -(sp)                       ; Supervisor
        move.w  #$20,-(sp)
        trap    #1
        addq.l  #6,sp
        lea     $70000,a5
        move.l  #$48415244,(a5)+
        move.w  #$19,-(sp)                  ; The drive
        trap    #1
        addq.l  #2,sp
        move.l  d0,(a5)+
        move.l  $4c2.w,(a5)+
        pea     folder(pc)                  ; Dcreate
        move.w  #$39,-(sp)
        trap    #1
        addq.l  #6,sp
        move.l  d0,(a5)+
        lea     $80000,a0                   ; Something to write
        move.w  #24999,d0
        move.l  #$12345678,d1
.fill   move.l  d1,(a0)+
        add.l   #$01030507,d1
        rol.l   #1,d1
        dbra    d0,.fill
        clr.w   -(sp)                       ; Create
        pea     name(pc)
        move.w  #$3c,-(sp)
        trap    #1
        addq.l  #8,sp
        move.l  d0,(a5)+
        move.w  d0,d7
        tst.l   d0                          ; It can't be written to, if it is a directory
        bmi     .read
        pea     $80000                      ; Write
        move.l  #size,-(sp)
        move.w  d7,-(sp)
        move.w  #$40,-(sp)
        trap    #1
        lea     12(sp),sp
        move.l  d0,(a5)+
        bsr     close
        pea     name(pc)
        bsr     open
        pea     $a0000                      ; Read
        move.l  #size,-(sp)
        move.w  d7,-(sp)
        move.w  #$3f,-(sp)
        trap    #1
        lea     12(sp),sp
        move.l  d0,(a5)+
        lea     $80000,a0
        lea     $a0000,a1
        move.l  #size,d0
        moveq   #0,d1
.same   cmpm.b  (a0)+,(a1)+
        beq     .right
        addq.l  #1,d1
.right  subq.l  #1,d0
        bne     .same
        move.l  d1,(a5)+
        bsr     close
.read   pea     readme(pc)
        bsr     open
        pea     (a5)
        move.l  #16,-(sp)
        move.w  d7,-(sp)
        move.w  #$3f,-(sp)
        trap    #1
        lea     12(sp),sp
        move.w  d7,-(sp)
        move.w  #$3e,-(sp)
        trap    #1
        addq.l  #4,sp
        clr.w   -(sp)                       ; To the desktop
        trap    #1
open    move.l  (sp)+,a4
        move.l  (sp)+,a3
        clr.w   -(sp)
        move.l  a3,-(sp)
        move.w  #$3d,-(sp)
        trap    #1
        addq.l  #8,sp
        move.l  d0,(a5)+
        move.w  d0,d7
        jmp     (a4)
close   move.w  d7,-(sp)
        move.w  #$3e,-(sp)
        trap    #1
        addq.l  #4,sp
        move.l  d0,(a5)+
        rts
folder  dc.b    "C:\NEW",0
name    dc.b    "C:\NEW\WRITTEN.DAT",0
readme  dc.b    "C:\README.TXT",0
        even
