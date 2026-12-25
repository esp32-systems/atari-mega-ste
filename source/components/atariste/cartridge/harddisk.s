; *******************************************************************************************
;
;       Name :      harddisk.s
;       Purpose :   The hard disk's driver, in the cartridge port. The emulator does the work.
;       Date :      25th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
;
;       "make" here makes ../src/harddisk_rom.h from it.
;
;       TOS runs a cartridge's program before it starts from a disk, if bit 27 of its address is set. This puts
;       the emulator's three vectors in place of TOS's, for reading and writing drives. Reading a word at
;       "magic" calls the emulator (atariste_harddisk.c), which looks at the registers and stack. It reads as 0
;       if it has answered, in D0. If not, the drive is a floppy, so what was there before is used.
;
base    equ     $fa0000
magic   equ     $fa0800
before  equ     $fa0900                     ; What the vectors were

        dc.l    $abcdef42                   ; A cartridge with programs on it
        dc.l    0                           ; No more after this
        dc.l    $08000000+base+start
        dc.l    0
        dc.w    0,0
        dc.l    0
        dc.b    "HARDDISK.PRG",0
        even
start   tst.w   magic                       ; D0 is how much memory it needs, if any
        tst.l   d0
        beq     .none
        move.l  d0,-(sp)                    ; Malloc
        move.w  #$48,-(sp)
        trap    #1
        addq.l  #6,sp
.none   tst.w   magic+2                     ; Here it is. D0 is the drive to start from
        move.w  d0,-(sp)                    ; Dsetdrv : AUTO is looked for on GEMDOS's drive.
        move.w  #$0e,-(sp)
        trap    #1
        addq.l  #4,sp
        rts
;
;       The addresses of these three are looked for by the emulator, at "table".
;
table   dc.l    base+bpb,base+rw,base+change
bpb     tst.w   magic+4
        bne     .obpb
        rts
.obpb   move.l  before,-(sp)
        rts
rw      tst.w   magic+6
        bne     .orw
        rts
.orw    move.l  before+4,-(sp)
        rts
change  tst.w   magic+8
        bne     .ochange
        rts
.ochange move.l before+8,-(sp)
        rts
