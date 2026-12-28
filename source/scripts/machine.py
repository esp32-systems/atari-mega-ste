#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the Atari STE in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

from control import *

NAME = "the Atari STE"
GREETING = "STECONTROL"
ROMS = "atari-mega-ste"
HAS = "sound network profile regs type joy mouse"
FRAME_RATE = 8021248 / (313 * 512)   # 50.05 frames a second
REGISTERS = [ "D{0}".format(i) for i in range(8) ] + [ "A{0}".format(i) for i in range(8) ] + [ "PC","SR","USP","SSP" ]
REGISTER_ROW = [8,8,4]
FLAGS = ("SR","T-S--III---XNZVC")
ADDRESS_DIGITS = 6
JOYSTICK = { "up":1,"down":2,"left":4,"right":8,"fire":128 }
PLAYERS = { "1":"1","2":"0" }
DRIVES = { "a":"0","b":"1","c":"2" }
TYPING = (5,0)

MODELS = [ "st","ste","megaste" ]
PAD = { name:1 << n for n,name in enumerate("up down left right * 7 4 1 0 8 5 2 # 9 6 3 pause a b c option".split()) }

@Command("model [st | ste | megaste]","which it is, or change it from the next reset",words = (0,1))
def Model(link,storage,words,args):
    if words and words[0] not in MODELS:
        raise ControlError("model [st | ste | megaste]")
    print(MODELS[int(link.Command("MODEL",*[ MODELS.index(w) for w in words ]),16)])

def Number1(name,text):
    @Command(name + " [n]",text,words = (0,1))
    def Change(link,storage,words,args):
        print(int(link.Command(name.upper(),*[ "{0:X}".format(int(w)) for w in words ]),16))

Number1("memory","how much there is, in K, from the next reset")
Number1("mono","a mono monitor (0 or 1), from the next reset")
Number1("fastdisk","the drives as fast as they can be (0 or 1)")
Number1("borders","the borders shown (0 or 1)")

@Command("video","where the picture is being made","memory")
def Video(link,storage,words,args):
    line,cycle,hertz,mode,address,base = link.Command("VIDEO").split()
    print("Line {0}, cycle {1}, {2}Hz, resolution {3}, at ${4}, frame at ${5}".format(int(line,16),int(cycle,16),int(hertz,16),mode,address,base))

@Command("reset [cold]","reset ; cold, as if it had been off",words = (0,1))
def ResetCommand(link,storage,words,args):
    link.Command("RESET","1" if words == [ "cold" ] else "0")

@Command("pad <0 | 1> [buttons ...]","hold these on an STE joypad, or none : up down left right a b c option pause, 0 to 9, * and #","input",words = (1,MANY))
def PadCommand(link,storage,words,args):
    for name in words[1:]:
        if name.lower() not in PAD: raise ControlError("No button {0} : {1}".format(name," ".join(PAD)))
    link.Command("PAD",words[0],"{0:X}".format(sum({ PAD[name.lower()] for name in words[1:] })))

@Command("turbo [0|1]","the CPU as fast as it will go",words = (0,1))
def TurboCommand(link,storage,words,args):
    on,times = link.Command("TURBO",*words).split()
    print("Turbo : {0:.1f} times".format(int(times,16) / 16) if on == "1" else "8MHz")

@Command("io <address> [value]","read a chip's register, or write it","memory",words = (1,2))
def IoCommand(link,storage,words,args):
    print(link.Command("IO",*[ "{0:X}".format(Number(w)) for w in words ]))
