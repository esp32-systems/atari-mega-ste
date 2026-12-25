#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      mkdisk.py
#       Purpose :   Make a disk image that runs a program as it starts (or has files on it).
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 mkdisk.py <disk.st> [-auto <program>] [file ...]        720K, .st or .msa
#
# *******************************************************************************************
# *******************************************************************************************

import os,struct,sys

SECTORS,FATS,ROOT = 1440,5,112
FIRST = 1 + FATS * 2 + ROOT // 16

def Entry(name,kind,cluster,size):
    stem,_,ext = name.upper().partition(".")
    if name.startswith("."): stem,ext = name,""
    return stem[:8].ljust(8).encode() + ext[:3].ljust(3).encode() + bytes([ kind ]) + bytes(10) + struct.pack("<HHHI",0,0x5921,cluster,size)

def Make(files,auto):
    disk,fat,root,after = bytearray(SECTORS * 512),[ 0xFF9,0xFFF ],[],[ 2 ]
    def Store(data):
        first,n = after[0],max(1,(len(data) + 1023) // 1024)
        fat.extend([ first + i + 1 for i in range(n - 1) ] + [ 0xFFF ])
        at = (FIRST + (first - 2) * 2) * 512
        disk[at:at + len(data)] = data
        after[0] += n
        return first
    if auto:
        program = open(auto,"rb").read()
        folder = Store(bytes(1024));start = Store(program)
        at = (FIRST + (folder - 2) * 2) * 512
        inside = Entry(".",0x10,folder,0) + Entry("..",0x10,0,0) + Entry("PROGRAM.PRG",0,start,len(program))
        disk[at:at + len(inside)] = inside
        root.append(Entry("AUTO",0x10,folder,0))
    for name in files:
        data = open(name,"rb").read()
        root.append(Entry(os.path.basename(name),0,Store(data),len(data)))
    disk[0:0x1E] = bytes(8) + b"\x12\x34\x56" + struct.pack("<HBHBHHBHHHH",512,2,1,2,ROOT,SECTORS,0xF9,FATS,9,2,0)
    table = bytearray(FATS * 512)
    for i,v in enumerate(fat):
        at = i * 3 // 2
        if i & 1: table[at] |= (v << 4) & 0xF0;table[at + 1] = v >> 4
        else: table[at] = v & 0xFF;table[at + 1] |= v >> 8
    disk[512:512 + len(table) * 2] = table * 2
    at = (1 + FATS * 2) * 512
    disk[at:at + len(root) * 32] = b"".join(root)
    return bytes(disk)

def Pack(disk):                                                                 # As an .MSA
    out = struct.pack(">HHHHH",0x0E0F,9,1,0,79)
    for t in range(160):
        track,packed,i = disk[t * 4608:(t + 1) * 4608],bytearray(),0
        while i < 4608:
            n = 1
            while i + n < 4608 and track[i + n] == track[i]: n += 1
            if n >= 4 or track[i] == 0xE5: packed += struct.pack(">BBH",0xE5,track[i],n);i += n
            else: packed.append(track[i]);i += 1
        if len(packed) >= 4608: packed = track
        out += struct.pack(">H",len(packed)) + packed
    return out

if __name__ == "__main__":
    args = sys.argv[1:]
    if not args: raise SystemExit("mkdisk.py <disk.st> [-auto <program>] [file ...]")
    target,args,auto = args[0],args[1:],None
    if args[:1] == [ "-auto" ]: auto,args = args[1],args[2:]
    disk = Make(args,auto)
    open(target,"wb").write(Pack(disk) if target.lower().endswith(".msa") else disk)
