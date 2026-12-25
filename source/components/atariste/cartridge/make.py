#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      make.py
#       Purpose :   Make ../src/harddisk_rom.h from harddisk.s.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

import os,sys
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,os.path.join(HERE,"..","..","..","tests","programs"))
import asm68k

a = asm68k.Assembler()
code = a.Assemble(open(os.path.join(HERE,"harddisk.s")).read().split("\n"))
words = [ "0x{0:04X}".format(code[i] << 8 | code[i + 1]) for i in range(0,len(code),2) ]
with open(os.path.join(HERE,"..","src","harddisk_rom.h"),"w") as f:
    f.write("// Made from ../cartridge/harddisk.s by make.py. Don't change it here.\n\n")
    f.write("#define HARDDISK_TABLE  ({0})\n\nstatic const uint16_t harddiskROM[] = {{\n".format(a.labels["table"]))
    f.write(",\n".join("    " + ",".join(words[i:i + 12]) for i in range(0,len(words),12)) + "\n};\n")
