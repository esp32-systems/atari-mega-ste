#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      check.py
#       Purpose :   Runs the test programs on the PC's emulator, and checks what they leave in memory.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 check.py                Each program is assembled, put on a disk and run. A few seconds.
#       python3 check.py -keep          Write expected.txt, from what they do now.
#
#       It needs a TOS in build/roms/atari-mega-ste. expected.txt was written when the results had been compared with
#       Hatari's : ../../../documents/validation.md says where they differ.
#
# *******************************************************************************************
# *******************************************************************************************

import hashlib,os,re,shutil,subprocess,sys,tempfile,time
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE,"..","..",".."))
sys.path.insert(0,HERE)
sys.path.insert(0,os.path.join(ROOT,"source","scripts"))
import asm68k,control,harddisk,mkdisk

EXPECTED = os.path.join(HERE,"expected.txt")
#
#       A name, its program, the options, frames to run, and the bytes from $70000 that are looked at. The first bytes
#       are shown, and all of them are in the sum.
#
TESTS = [ ("timing-ste","timing.s",[],900,0x2C),("timing-st","timing.s",[ "-st" ],900,0x2C),
          ("borders-ste","borders.s",[ "-borders" ],900,0x0E),("borders-st","borders.s",[ "-borders","-st" ],900,0x0E),
          ("prefetch","prefetch.s",[],900,0x2F),("mega","mega.s",[ "-megaste" ],1200,0x1C),("ste","ste.s",[],900,0x2A),("wide","wide.s",[],900,0x0E),("index","index.s",[],1200,0x10),("blitter","blitter.s",[],1800,0x388),
          ("keys-st","keys.s",[ "-st" ],1200,0x34),("keys-msa","keys.s",[],1200,0x34),
          ("pads","pads.s",[],900,0x30),("pads-st","pads.s",[ "-st" ],900,0x30),
          ("hard-image","harddisk.s",[],900,0x40),("hard-large","harddisk.s",[ "-st" ],900,0x40),
          ("hard-folder","harddisk.s",[],900,0x40) ]

def Start(n,test,folder):
    name,source,options,_,_ = test
    code = asm68k.Assembler().Assemble(open(os.path.join(HERE,source)).read().split("\n"))
    program = os.path.join(folder,name + ".tos")
    open(program,"wb").write(asm68k.Program(code))
    if name.startswith("hard"): return Run(n,folder,[ "-c",HardDisk(name,code,folder) ] + options)
    disk = mkdisk.Make([],program)
    image = name + (".msa" if name.endswith("msa") else ".st")
    open(os.path.join(folder,image),"wb").write(mkdisk.Pack(disk) if image.endswith("msa") else disk)
    return Run(n,folder,[ "-a","/" + image ] + options)

def HardDisk(name,code,folder):                                                 # A directory, or an image made from it
    files = os.path.join(folder,name)
    os.makedirs(os.path.join(files,"AUTO"))
    open(os.path.join(files,"AUTO","TEST.PRG"),"wb").write(asm68k.Program(code))
    open(os.path.join(files,"README.TXT"),"w").write("Hello from the hard disk\r\n")
    if name == "hard-folder": return "/" + name
    image = harddisk.Image(100 if name == "hard-large" else 16)
    image.Write(files + ".img",image.Add(harddisk.Inside(files),0))
    return "/" + name + ".img"

def Run(n,folder,options):
    port = 7600 + (os.getpid() + n) % 300
    return port,subprocess.Popen([ os.path.join(ROOT,"build","atariste"),"-headless","-fastdisk","-speed","0","-control",str(port),
                                   "-storage",folder ] + options,stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)

def Result(port,test):
    for _ in range(100):
        try: link = control.Link("tcp:localhost:{0}".format(port));break
        except control.ControlError: time.sleep(0.05)
    else: return "It didn't start"
    if test[0].startswith("pads"):                                              # Something in each row, and both pads differ
        control.Run(link,[ "pad","0","up","right","pause","*","1","b","8","#","option" ],None)
        control.Run(link,[ "pad","1","down","a","7","4","0","5","2","c","9","6","3" ],None)
    link.Command("RUN","%X" % test[3])
    control.WaitFrames(link,60)
    data = control.ReadMemory(link,0x70000,test[4])
    link.Close()
    if os.environ.get("SHOW") == test[0]: print(data.hex(" ",2))
    return data[:16].hex() + " " + hashlib.sha256(data).hexdigest()[:16]

def Main():
    with tempfile.TemporaryDirectory() as folder:
        shutil.copytree(os.path.join(ROOT,"build","roms"),os.path.join(folder,"roms"))
        running = [ Start(n,t,folder) for n,t in enumerate(TESTS) ]
        try: results = { t[0]:Result(port,t) for t,(port,_) in zip(TESTS,running) }
        finally:
            for _,p in running: p.kill();p.wait()
    if sys.argv[1:] == [ "-keep" ]:
        open(EXPECTED,"w").write("".join("{0} : {1}\n".format(*r) for r in results.items()))
        print("Written");return 0
    wanted = dict(line.strip().split(" : ") for line in open(EXPECTED))
    bad = [ n for n in results if results[n] != wanted.get(n) ]
    for n in results: print("{0:<14} {1}".format(n,"ok" if n not in bad else "WRONG\n    is        {0}\n    should be {1}".format(results[n],wanted.get(n))))
    return len(bad) != 0

if __name__ == "__main__": sys.exit(Main())
