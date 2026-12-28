#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      debugger.py
#       Purpose :   Presses each of the debugger's keys, and checks what the 68000 did.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 debugger.py             About 10 seconds. It needs a TOS in build/roms/atari-mega-ste.
#
# *******************************************************************************************
# *******************************************************************************************

import os,shutil,subprocess,sys,tempfile,time
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,HERE)
import check
from check import control

CODE = 0x50000
PROGRAM = bytes.fromhex("7001"                                                  # 50000 MOVEQ #1,D0
                        "610C"                                                  # 50002 BSR 50010
                        "5281"                                                  # 50004 ADDQ.L #1,D1
                        "7002"                                                  # 50006 MOVEQ #2,D0
                        "60F6"                                                  # 50008 BRA 50000
                        "4E714E714E71"
                        "5282"                                                  # 50010 ADDQ.L #1,D2
                        "4E75")                                                 # 50012 RTS
bad = 0

def Check(name,is_,wanted):
    global bad
    bad += is_ != wanted
    show = lambda v: "{0:X}".format(v) if isinstance(v,int) and not isinstance(v,bool) else str(v)
    print("{0:<46} {1}".format(name,"ok" if is_ == wanted else "WRONG : {0}, not {1}".format(show(is_),show(wanted))))

class Machine:
    def __init__(self,link): self.link = link
    def Registers(self): return [ int(v,16) for v in self.link.Command("REGS").split() ]
    def PC(self): return self.Registers()[16]
    def D(self,n): return self.Registers()[n]
    def Key(self,name):
        control.PressKeys(self.link,name,0.06);time.sleep(0.05)
    def Type(self,digits):
        for d in digits: self.Key(d)
    def Begin(self):                                                            # At the start of the program, stopped
        for r,v in (("D0",0),("D1",0),("D2",0),("SR",0x2700),("A7",0x60000),("PC",CODE)): self.link.Command("SETREG",r,"%X" % v)
    def Picture(self):
        time.sleep(0.15)                                                        # (It is drawn ten times a second)
        return control.Picture(self.link)

def Tests(m):
    m.Key("scroll")
    a = m.PC();time.sleep(0.2)
    Check("Scroll Lock stops it",m.PC(),a)
    control.WriteMemory(m.link,CODE,PROGRAM)
    m.Begin()
    for pc in (0x50002,0x50010,0x50012,0x50004): m.Key("f7");Check("F7 steps to {0:X}".format(pc),m.PC(),pc)
    m.Begin();m.Key("f7");m.Key("f8")
    Check("F8 steps over the BSR",(m.PC(),m.D(2)),(0x50004,1))
    m.Key("f8")
    Check("F8 steps, where there is no call",m.PC(),0x50006)
    m.Key("f2");code = m.Picture()
    m.Type("050010")
    Check("Digits change the disassembly",m.Picture() != code,True)
    m.Type("050006")
    m.Key("f9");m.Key("f5")
    Check("F9 is a breakpoint, and F5 runs to it",(m.PC(),m.D(1)),(0x50006,2))
    m.Key("f5")
    Check("F5 leaves it, and comes round again",(m.PC(),m.D(1)),(0x50006,3))
    m.Key("esc")
    Check("Escape runs too",(m.PC(),m.D(1)),(0x50006,4))
    m.Type("050010");away = m.Picture();m.Key("f2");back = m.Picture()
    m.Type("050006");Check("F2 shows the PC again",(away != back,m.Picture() == back),(True,True))
    m.Key("f9");m.Key("f5")                                                     # (The breakpoint is taken off)
    a = m.D(1);time.sleep(0.1);b = m.D(1)
    Check("F9 again takes the breakpoint off",b > a,True)
    m.Key("scroll")
    a = m.D(1);time.sleep(0.1)
    Check("Scroll Lock stops it again",m.D(1),a)
    before = m.Picture()
    for d in "050000": m.Key("shift+" + d)
    memory = m.Picture()
    Check("Shift and digits change the memory",memory != before,True)
    for d in "000000": m.Key("ctrl+" + d)
    Check("So do Ctrl and digits",m.Picture() != memory,True)
    before = m.Picture()
    m.link.Command("KEYS","0","2B");held = m.Picture();m.link.Command("KEYS","0")
    Check("Tab held shows the ST's display",held != before,True)
    Check("and let go, the debugger again",m.Picture() == before,True)
    m.Key("f1")
    Check("F1 restarts, and stays stopped",(m.PC() >> 16) in (0xE0,0xFC),True)
    a = m.PC();time.sleep(0.1);Check("It hasn't run",m.PC(),a)
    m.Key("scroll");time.sleep(0.3)
    Check("Scroll Lock runs it",m.PC() != a,True)

def Main():
    with tempfile.TemporaryDirectory() as folder:
        shutil.copytree(os.path.join(check.ROOT,"build","roms"),os.path.join(folder,"roms"))
        port,process = check.Run(298,folder,[ "-speed","1" ])
        try:
            for _ in range(100):
                try: link = control.Link("tcp:localhost:{0}".format(port));break
                except control.ControlError: time.sleep(0.05)
            time.sleep(1)
            Tests(Machine(link))
            link.Close()
        finally: process.kill();process.wait()
    print("{0} wrong".format(bad))
    return bad != 0

if __name__ == "__main__": sys.exit(Main())
