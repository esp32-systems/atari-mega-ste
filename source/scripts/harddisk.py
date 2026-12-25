#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      harddisk.py
#       Purpose :   Make a hard disk image for the ST, with files on it if wanted, or look in one.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 harddisk.py make <image> <megabytes> [file or directory ...]
#       python3 harddisk.py list <image>
#       python3 harddisk.py get <image> <directory>         Copy everything out of it
#
#       A directory is put on it with its name. With a / after it, what is in it is, without its name.
#       "make" makes one Atari partition. Up to 16MB can be used by any TOS, and 32MB by 1.04 onwards. More has
#       larger sectors, and 512MB is the most. 5MB is the least. It won't replace an image that is there.
#       "list" and "get" are for the images that this makes.
#
# *******************************************************************************************
# *******************************************************************************************

import datetime,os,struct,sys

SECTOR,START,ROOT = 512,2,512

def ShortName(name,used):                                                       # As the emulator makes them
    allowed = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!#$%&'()-@^_`{}~"
    stem,dot,ext = name.upper().rpartition(".")
    if not dot or not stem: stem,ext = name.upper(),""
    stem = "".join(c for c in stem if c in allowed)[:8] or "_"
    ext = "".join(c for c in ext if c in allowed)[:3]
    short,n = stem.ljust(8) + ext.ljust(3),1
    while short in used:
        end = "~{0}".format(n)
        short,n = (stem[:8 - len(end)] + end).ljust(8) + ext.ljust(3),n + 1
    used.add(short)
    return short.encode("ascii")

class Image:
    def __init__(self,megabytes):
        sectors = megabytes * 2048 - START
        self.record = SECTOR
        while sectors * SECTOR // self.record > 65535: self.record *= 2         # TOS counts them in a word.
        if self.record > 8192: raise SystemExit("512MB is the most")
        self.sectors,self.count = sectors,sectors * SECTOR // self.record
        self.cluster = self.record * 2
        self.fat = [ 0xFFF8,0xFFFF ]
        self.fatSize = ((self.count // 2 + 2) * 2 + self.record - 1) // self.record
        self.first = 1 + self.fatSize * 2 + ROOT * 32 // self.record
        self.clusters = min((self.count - self.first) // 2,32766)
        if self.clusters < 4085: raise SystemExit("5MB is the least, or a PC would think that it was FAT12")
        self.data = []                                                          # (cluster, what is there)

    def Take(self,count):
        first = len(self.fat)
        if first + count > self.clusters + 2: raise SystemExit("It isn't big enough for these files")
        self.fat += [ first + i + 1 for i in range(count - 1) ] + [ 0xFFFF ]
        return first

    def Store(self,data):
        if not data: return 0
        first = self.Take((len(data) + self.cluster - 1) // self.cluster)
        self.data.append((first,data))
        return first

    def Entry(self,name,kind,path,cluster,size):
        t = datetime.datetime.fromtimestamp(os.path.getmtime(path))
        date = (max(t.year - 1980,0) << 9) | (t.month << 5) | t.day
        return name + bytes([ kind ]) + bytes(10) + struct.pack("<HHHI",(t.hour << 11) | (t.minute << 5) | (t.second // 2),date,cluster,size)

    def Add(self,paths,parent):                                                 # The entries for these
        out,used = b"",set()
        for path in paths:
            name = ShortName(os.path.basename(path),used)
            if os.path.isdir(path):
                inside = Inside(path)
                size = (len(inside) + 2) * 32
                first = self.Take((size + self.cluster - 1) // self.cluster)
                dots = self.Entry(b".          ",0x10,path,first,0) + self.Entry(b"..         ",0x10,path,parent,0)
                self.data.append((first,dots + self.Add(inside,first)))
                out += self.Entry(name,0x10,path,first,0)
            else:
                data = open(path,"rb").read()
                out += self.Entry(name,0,path,self.Store(data),len(data))
        return out

    def Write(self,name,root):
        if len(root) > ROOT * 32: raise SystemExit("There are too many files for one directory")
        with open(name,"xb") as f:
            f.truncate((START + self.sectors) * SECTOR)
            table = bytearray(SECTOR)
            struct.pack_into(">I",table,0x1C2,START + self.sectors)
            struct.pack_into(">B3sII",table,0x1C6,1,b"GEM" if self.sectors < 32768 else b"BGM",START,self.sectors)
            f.write(table)
            boot = bytearray(SECTOR)
            boot[8:11] = os.urandom(3)
            struct.pack_into("<HBHBHHBHHHH",boot,0x0B,self.record,2,1,2,ROOT,self.count,0xF8,self.fatSize,32,16,0)
            f.seek(START * SECTOR);f.write(boot)
            fat = struct.pack("<{0}H".format(len(self.fat)),*self.fat)
            for i in range(2): f.seek(START * SECTOR + (1 + i * self.fatSize) * self.record);f.write(fat)
            f.seek(START * SECTOR + (1 + self.fatSize * 2) * self.record);f.write(root)
            for cluster,data in self.data:
                f.seek(START * SECTOR + (self.first + (cluster - 2) * 2) * self.record);f.write(data)

def Inside(path): return [ os.path.join(path,n) for n in sorted(os.listdir(path)) if not n.startswith(".") ]

def Files(name):                                                                # Each file and directory in an image
    d = open(name,"rb").read()
    if d[0x1C7:0x1CA] not in (b"GEM",b"BGM"): raise SystemExit("It isn't one that this can read")
    at = struct.unpack_from(">I",d,0x1CA)[0] * SECTOR
    record,per,reserved,fats,entries,_,_,size = struct.unpack_from("<HBHBHHBH",d,at + 0x0B)
    fat,root = at + reserved * record,at + (reserved + fats * size) * record
    first = root + entries * 32
    def Chain(c):
        out = b""
        while 2 <= c < 0xFFF0:
            out += d[first + (c - 2) * per * record:first + (c - 1) * per * record]
            c = struct.unpack_from("<H",d,fat + c * 2)[0]
        return out
    def Walk(data,path):
        for i in range(0,len(data),32):
            e = data[i:i + 32]
            if e[0] == 0: break
            if e[0] in (0xE5,0x2E) or e[11] & 8: continue
            short = e[:8].decode("latin-1").rstrip() + ("." + e[8:11].decode("latin-1").rstrip()).rstrip(".")
            cluster,length = struct.unpack_from("<HI",e,26)
            if e[11] & 0x10:
                yield path + short,None
                yield from Walk(Chain(cluster),path + short + "/")
            else: yield path + short,Chain(cluster)[:length]
    yield from Walk(d[root:first],"")

def Main(args):
    if len(args) >= 3 and args[0] == "make" and args[2].isdigit() and int(args[2]) > 0:
        paths = []
        for p in args[3:]: paths += Inside(p) if p.endswith("/") else [ p.rstrip("/") ]
        image = Image(int(args[2]))
        try: image.Write(args[1],image.Add(paths,0))
        except FileExistsError: raise SystemExit("{0} is there already".format(args[1]))
        print("{0} : {1}MB, {2}K used".format(args[1],args[2],(len(image.fat) - 2) * image.cluster // 1024))
    elif len(args) == 2 and args[0] == "list":
        for name,data in Files(args[1]): print("{0:>9}  {1}".format("<dir>" if data is None else len(data),name))
    elif len(args) == 3 and args[0] == "get":
        for name,data in Files(args[1]):
            if ".." in name.split("/"): continue
            path = os.path.join(args[2],name)
            if data is None: os.makedirs(path,exist_ok = True);continue
            os.makedirs(os.path.dirname(path) or ".",exist_ok = True)
            if os.path.exists(path): print("{0} is there already : not copied".format(path));continue
            open(path,"wb").write(data)
    else: raise SystemExit("harddisk.py make <image> <megabytes> [file or directory ...] | list <image> | get <image> <directory>")

if __name__ == "__main__": Main(sys.argv[1:])
