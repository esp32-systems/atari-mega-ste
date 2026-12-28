#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      tones.py
#       Purpose :   Measures the STE's volume, bass and treble, from the sound that comes out.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 tones.py                About 25 seconds. It needs a TOS in build/roms/atari-mega-ste.
#
#       tones.s plays a sine, and each setting's level is compared with the flat one's. The LMC1992 changes the bass and
#       treble by 2dB a step, up to 12dB, and the volumes by 2dB a step.
#
# *******************************************************************************************
# *******************************************************************************************

import math,os,struct,sys,tempfile,shutil,time
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,HERE)
import check
from check import asm68k,control,mkdisk

RATE,OUT,LENGTH = 50066.0,48000.0,1000
BASS,TREBLE,MASTER,LEFT = 0x440,0x480,0x4C0,0x540                               # Address 2, the command, then the data
FLAT = [ (BASS,6),(TREBLE,6),(MASTER,40),(LEFT,20) ]
#
#       What is set, and the sine's waves in 1000 samples.
#
TESTS = [ ("Bass",BASS,step,waves) for step in (12,9,3,0) for waves in (1,2,4,20) ] + \
        [ ("Treble",TREBLE,step,waves) for step in (12,9,3,0) for waves in (20,100,200,300) ] + \
        [ ("Master",MASTER,30,20),("Left",LEFT,15,20) ]
NEAR = 0.5                                                                      # dB

def Wanted(command,step,hz):                                                    # Its turnovers are 118.3Hz and 8439Hz
    if command == MASTER: return (step - 40) * 2
    if command == LEFT: return (step - 20) * 2
    g = 10 ** (abs(step - 6) * 2 / 20)
    at = lambda f: math.tan(math.pi * f / OUT)                                  # (A filter of samples bends the frequencies)
    s = 1j * at(hz) / at(118.3 if command == BASS else 8439.0)
    boost = (s + g) / (s + 1) if command == BASS else (g * s + 1) / (s + 1)
    return 20 * math.log10(abs(boost)) * (1 if step >= 6 else -1)

def Send(link,command):
    control.WriteMemory(link,0x70004,struct.pack(">H",command[0] | command[1]))
    for _ in range(200):
        if control.ReadMemory(link,0x70004,2) == b"\0\0": return
        time.sleep(0.01)
    raise SystemExit("It wasn't sent")

def Level(link,waves):                                                          # The sine's part of what comes out
    time.sleep(0.25)
    w = 2 * math.pi * waves * RATE / LENGTH / OUT
    found = []
    for _ in range(5):                                                          # (10ms, half a wave at 50Hz : so it is fitted
        data = bytes.fromhex(link.Command("SOUND"))                             # to a sine, a cosine and a steady part)
        y = struct.unpack("<{0}h".format(len(data) // 2),data)[::2]
        found.append(Fit(y,w))
        time.sleep(0.03)
    return sorted(found)[2]

def Fit(y,w):
    rows = [ (math.sin(w * i),math.cos(w * i),1.0) for i in range(len(y)) ]
    m = [ [ sum(r[a] * r[b] for r in rows) for b in range(3) ] + [ sum(r[a] * v for r,v in zip(rows,y)) ] for a in range(3) ]
    for i in range(3):
        for j in range(3):
            if i != j:
                f = m[j][i] / m[i][i]
                m[j] = [ p - f * q for p,q in zip(m[j],m[i]) ]
    return math.hypot(m[0][3] / m[0][0],m[1][3] / m[1][1])

def Main():
    bad = 0
    with tempfile.TemporaryDirectory() as folder:
        shutil.copytree(os.path.join(check.ROOT,"build","roms"),os.path.join(folder,"roms"))
        port,process = check.Start(299,("tones","tones.s",[ "-speed","1" ],0,0),folder)
        try:
            for _ in range(100):
                try: link = control.Link("tcp:localhost:{0}".format(port));break
                except control.ControlError: time.sleep(0.05)
            link.Command("SPEED","0")
            for _ in range(300):
                if control.ReadMemory(link,0x70000,4) == b"TONE": break
                time.sleep(0.05)
            else: raise SystemExit("The program didn't start")
            link.Command("SPEED","1")
            last = None
            for name,command,step,waves in sorted(TESTS,key = lambda t:t[3]):
                if waves != last:                                               # The flat one, once for each sine
                    sine = b"".join(struct.pack("bb",round(24 * math.sin(2 * math.pi * waves * i / LENGTH)),0) for i in range(LENGTH))
                    control.WriteMemory(link,0x60000,sine)
                    for c in FLAT: Send(link,c)
                    flat,last = Level(link,waves),waves
                Send(link,(command,step))
                got = 20 * math.log10(max(Level(link,waves),0.001) / max(flat,0.001))
                Send(link,[ c for c in FLAT if c[0] == command ][0])
                hz = waves * RATE / LENGTH
                wanted = Wanted(command,step,hz)
                ok = abs(got - wanted) <= NEAR
                bad += not ok
                print("{0:<7} {1:2} at {2:5.0f}Hz : {3:6.1f}dB, {4:6.1f}dB wanted  {5}".format(name,step,hz,got,wanted,"ok" if ok else "WRONG"))
            link.Close()
        finally: process.kill();process.wait()
    return bad != 0

if __name__ == "__main__": sys.exit(Main())
