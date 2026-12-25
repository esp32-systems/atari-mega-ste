#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      sound.py
#       Purpose :   Checks the YM2149 and the STE's samples, by writing to them and hearing the result.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 sound.py tcp:localhost:<port>
#
#       For the PC's emulator started with -control <port>, an STE at its desktop. It takes about ten seconds.
#
# *******************************************************************************************
# *******************************************************************************************

import os,struct,sys,time
sys.dont_write_bytecode = True
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),"..","..","scripts"))
import control

CLOCK,RATE = 8021248,48000
failed = 0

def Check(name,got,wanted,part):                                                # Is it right, to a part of it ?
    global failed
    ok = abs(got - wanted) <= abs(wanted) * part
    failed += not ok
    print("{0:<44} {1:>9.1f}  should be {2:>9.1f}  {3}".format(name,got,wanted,"ok" if ok else "WRONG"))

def Main():
    link = control.Link(sys.argv[1])
    def IO(a,d): link.Command("IO","%X" % a,"%X" % d)
    def YM(r,d): IO(0xFF8800,r);IO(0xFF8802,d)
    def Quiet():
        for r in range(14): YM(r,0x3F if r == 7 else 0)
    def Hear(wait = 0.25):                                                      # The left and right, after it has settled
        time.sleep(wait)
        d = bytes.fromhex(link.Command("SOUND").split()[-1])
        v = struct.unpack("<{0}h".format(len(d) // 2),d)
        return v[0::2],v[1::2]
    def Size(v): return (max(v) - min(v)) / 2
    def Pitch(v):                                                               # From when it goes up past the middle
        middle,at = (max(v) + min(v)) / 2,[]
        for i in range(1,len(v)):
            if v[i - 1] < middle <= v[i]: at.append(i - 1 + (middle - v[i - 1]) / (v[i] - v[i - 1]))
        return 0 if len(at) < 2 else RATE * (len(at) - 1) / (at[-1] - at[0])
    def Average(f,n = 6): return sorted(f() for _ in range(n))[n // 2]

    Quiet()
    Check("Silence",Size(Hear()[0]) + 1,1,0.5)
    for channel in range(3):
        period = (100,142,250)[channel]
        Quiet();YM(channel * 2,period);YM(7,0x3F & ~(1 << channel));YM(8 + channel,15);Hear(0.3)
        Check("Channel {0}, period {1}".format("ABC"[channel],period),Average(lambda:Pitch(Hear(0.05)[0])),CLOCK / 4 / 16 / period,0.01)
    Quiet();YM(0,100);YM(7,0x3E);Hear(0.8)
    sizes = []
    for volume in range(1,16): YM(8,volume);sizes.append(Size(Hear(0.12)[0]))
    ratios = [ b / max(a,1) for a,b in zip(sizes[7:],sizes[8:]) ]
    Check("Each volume's step, from 8 (x1000)",sum(ratios) / len(ratios) * 1000,1414,0.06)
    failedRise = [ n + 2 for n,(a,b) in enumerate(zip(sizes,sizes[1:])) if b <= a ]
    Check("Volumes that aren't louder than the last",len(failedRise),0,0)
    Quiet();YM(7,0x3F);YM(8,16);YM(11,10);YM(12,0);YM(13,14);Hear(0.3)          # A triangle, from the envelope alone
    Check("Envelope 14, period 10",Average(lambda:Pitch(Hear(0.05)[0])),CLOCK / 4 / 256 / 10 / 2,0.03)
    Quiet();YM(6,1);YM(7,0x37);YM(8,15);v = Hear(0.3)[0]
    Check("Noise crosses the middle often",min(sum((a < 0) != (b < 0) for a,b in zip(v,v[1:])),100),100,0.3)
    Quiet()
    #
    #       The STE's samples : a square wave of 32 on the left, and 64 on the right.
    #
    wave = b"".join(struct.pack(">bb",64 if i & 16 else -64,64 if i & 32 else -64) for i in range(64))
    at,bytesLong = 0x70000,len(wave) * 4
    control.WriteMemory(link,at,wave * 4)
    for i,b in enumerate((at >> 16,at >> 8 & 0xFF,at & 0xFF)): IO(0xFF8903 + i * 2,b)
    for i,b in enumerate(((at + bytesLong) >> 16,(at + bytesLong) >> 8 & 0xFF,(at + bytesLong) & 0xFF)): IO(0xFF890F + i * 2,b)
    for mode,hertz in ((3,50066),(2,25033),(1,12517)):
        IO(0xFF8921,mode);IO(0xFF8901,3);Hear(0.3)
        Check("Samples at {0}, left".format(hertz),Average(lambda:Pitch(Hear(0.05)[0])),hertz * CLOCK / 8010613 / 32,0.03)
        if mode > 1: Check("Samples at {0}, right".format(hertz),Average(lambda:Pitch(Hear(0.05)[1])),hertz * CLOCK / 8010613 / 64,0.03)
        IO(0xFF8901,0)
    Check("Silence again",Size(Hear(0.3)[0]) + 1,1,0.5)
    link.Close()
    print("{0} failed".format(failed) if failed else "All right")
    return failed != 0

if __name__ == "__main__":
    if len(sys.argv) != 2: raise SystemExit("sound.py tcp:localhost:<port>")
    sys.exit(Main())
