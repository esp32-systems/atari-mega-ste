#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      asm68k.py
#       Purpose :   A small 68000 assembler, for the test programs.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 asm68k.py <source> <program.tos>
#
#       It makes a TOS program that is position independent : an absolute address of a label isn't
#       changed when it is loaded, so use label(pc) and lea. Labels start in column 0. A comment starts
#       with ; and numbers are $hex, %binary or decimal. There are dc.b/w/l, ds.b/w/l, even, equ, and
#       rept/endr. Branches are words unless .s is given. It has the usual instructions, but not all.
#
# *******************************************************************************************
# *******************************************************************************************

import re,struct,sys

class AsmError(Exception): pass

SIZES = { "b":0,"w":1,"l":2 }
CONDITIONS = "t f hi ls cc cs ne eq vc vs pl mi ge lt gt le".split()
IMPLIED = { "nop":0x4E71,"rts":0x4E75,"rte":0x4E73,"rtr":0x4E77,"reset":0x4E70,"trapv":0x4E76,"illegal":0x4AFC }
SHIFTS = { "as":0,"ls":1,"rox":2,"ro":3 }

class Assembler:
    def __init__(self):
        self.labels,self.final = {},False

    def Value(self,text):
        text = re.sub(r"\$([0-9A-Fa-f]+)",r"0x\1",text.strip())
        text = re.sub(r"%([01]+)",r"0b\1",text)
        text = re.sub(r"'(.)'",lambda m:str(ord(m.group(1))),text)
        def Label(m):
            if m.group(0) in self.labels: return str(self.labels[m.group(0)])
            if self.final: raise AsmError("no label " + m.group(0))
            return "0"
        text = re.sub(r"(?<![0-9A-Za-z_])[A-Za-z_.][A-Za-z0-9_.]*",Label,text).replace("*","*")
        return int(eval(text.replace("/","//"),{ "__builtins__":{} }))

    def Out(self,*words):
        for w in words: self.code += struct.pack(">H",w & 0xFFFF)

    #
    #       An operand : its mode and register, and its extra words.
    #
    def Operand(self,text,size,at):
        t = text.strip().lower()
        if re.fullmatch(r"d[0-7]",t): return 0,int(t[1]),[]
        if re.fullmatch(r"a[0-7]|sp",t): return 1,self.Register(t),[]
        m = re.fullmatch(r"\((a[0-7]|sp)\)(\+?)",t)
        if m: return (3 if m.group(2) else 2),self.Register(m.group(1)),[]
        m = re.fullmatch(r"-\((a[0-7]|sp)\)",t)
        if m: return 4,self.Register(m.group(1)),[]
        m = re.fullmatch(r"(.*)\((a[0-7]|sp|pc)(?:,([ad][0-7])(?:\.([wl]))?)?\)",t)
        if m:
            value,pc = self.Value(re.match(r"(.*)\(",text.strip()).group(1) or "0"),m.group(2) == "pc"
            if pc: value -= at
            if m.group(3):
                if self.final and not -128 <= value <= 127: raise AsmError("too far")
                extra = ((m.group(3)[0] == "a") << 15) | (int(m.group(3)[1]) << 12) | ((m.group(4) == "l") << 11) | (value & 0xFF)
                return (7,3,[extra]) if pc else (6,self.Register(m.group(2)),[extra])
            if self.final and not -32768 <= value <= 32767: raise AsmError("too far")
            return (7,2,[value]) if pc else (5,self.Register(m.group(2)),[value])
        if t.startswith("#"):
            value = self.Value(text.strip()[1:])
            return 7,4,([value >> 16,value] if size == 2 else [value & 0xFF if size == 0 else value])
        if t.endswith(".w"): return 7,0,[self.Value(text.strip()[:-2])]
        value = self.Value(re.sub(r"\.l$","",text.strip()))
        return 7,1,[value >> 16,value]

    def Register(self,t): return 7 if t.lower() == "sp" else int(t[1])

    def EA(self,op,text,size,before = 0):                                       # An instruction with one operand
        mode,reg,extra = self.Operand(text,size,len(self.code) + 2 + before * 2)
        return op | (mode << 3) | reg,extra

    def List(self,text,reverse):
        mask = 0
        for part in text.lower().replace("sp","a7").split("/"):
            ends = [ (8 if r[0] == "a" else 0) + int(r[1]) for r in part.split("-") ]
            for r in range(ends[0],ends[-1] + 1): mask |= 1 << ((15 - r) if reverse else r)
        return mask

    def Instruction(self,name,ops):
        name,_,suffix = name.partition(".")
        size = SIZES.get(suffix,1)
        if name in IMPLIED: return self.Out(IMPLIED[name])
        IsD = lambda t:re.fullmatch(r"[dD][0-7]",t) is not None
        IsA = lambda t:re.fullmatch(r"[aA][0-7]|sp",t) is not None
        IsList = lambda t:re.fullmatch(r"([adAD][0-7]|sp)([-/]([adAD][0-7]|sp))*",t) is not None
        if name == "moveq": return self.Out(0x7000 | (int(ops[1][1]) << 9) | (self.Value(ops[0][1:]) & 0xFF))
        if name in ("move","movea"):
            for special,to,frm in (("sr",0x46C0,0x40C0),("ccr",0x44C0,None)):
                if ops[1].lower() == special: op,extra = self.EA(to,ops[0],1);return self.Out(op,*extra)
                if ops[0].lower() == special: op,extra = self.EA(frm,ops[1],1);return self.Out(op,*extra)
            if ops[1].lower() == "usp": return self.Out(0x4E60 | self.Register(ops[0]))
            if ops[0].lower() == "usp": return self.Out(0x4E68 | self.Register(ops[1]))
            sm,sr,se = self.Operand(ops[0],size,len(self.code) + 2)
            dm,dr,de = self.Operand(ops[1],size,len(self.code) + 2 + len(se) * 2)
            return self.Out((((1,3,2)[size]) << 12) | (dr << 9) | (dm << 6) | (sm << 3) | sr,*se,*de)
        if name == "movem":
            store = IsList(ops[0]) and not (IsList(ops[1]) and not ops[1].startswith("("))
            ea = ops[1] if store else ops[0]
            op,extra = self.EA((0x4880 if store else 0x4C80) | ((size == 2) << 6),ea,size,1)
            return self.Out(op,self.List(ops[0] if store else ops[1],ea.startswith("-")),*extra)
        if name == "movep":
            load = IsD(ops[1]);d,ea = (ops[1],ops[0]) if load else (ops[0],ops[1])
            _,reg,extra = self.Operand(ea,1,0)
            return self.Out(0x0108 | (int(d[1]) << 9) | ((0 if load else 2) << 6) | ((size == 2) << 6) | reg,*extra)
        if name == "cmpm": return self.Out(0xB108 | (self.Register(ops[1][1:3]) << 9) | (size << 6) | self.Register(ops[0][1:3]))
        if name == "lea": op,extra = self.EA(0x41C0 | (self.Register(ops[1]) << 9),ops[0],2);return self.Out(op,*extra)
        if name in ("pea","jsr","jmp"):
            op,extra = self.EA({ "pea":0x4840,"jsr":0x4E80,"jmp":0x4EC0 }[name],ops[0],2);return self.Out(op,*extra)
        if name in ("clr","tst","neg","not","negx"):
            op,extra = self.EA({ "clr":0x4200,"tst":0x4A00,"neg":0x4400,"not":0x4600,"negx":0x4000 }[name] | (size << 6),ops[0],size);return self.Out(op,*extra)
        if name == "swap": return self.Out(0x4840 | int(ops[0][1]))
        if name == "ext": return self.Out((0x48C0 if size == 2 else 0x4880) | int(ops[0][1]))
        if name == "exg":
            a,b = ops;x,y = self.Register(a),self.Register(b)
            return self.Out(0xC100 | (x << 9) | y | (0x40 if IsD(a) and IsD(b) else 0x48 if IsA(a) and IsA(b) else 0x88))
        if name == "trap": return self.Out(0x4E40 | self.Value(ops[0][1:]))
        if name == "stop": return self.Out(0x4E72,self.Value(ops[0][1:]))
        if name in ("addq","subq"):
            op,extra = self.EA(0x5000 | ((self.Value(ops[0][1:]) & 7) << 9) | ((name == "subq") << 8) | (size << 6),ops[1],size);return self.Out(op,*extra)
        if name in ("addi","subi","cmpi","andi","ori","eori") or (ops[0].startswith("#") and name in ("add","sub","cmp","and","or","eor") and not IsA(ops[1])):
            base = { "or":0x0000,"an":0x0200,"su":0x0400,"ad":0x0600,"eo":0x0A00,"cm":0x0C00 }[name[:2]]
            _,_,data = self.Operand(ops[0],size,0)
            if ops[1].lower() == "sr": return self.Out(base | 0x7C,*data)
            if ops[1].lower() == "ccr": return self.Out(base | 0x3C,*data)
            op,extra = self.EA(base | (size << 6),ops[1],size,len(data));return self.Out(op,*data,*extra)
        if name in ("btst","bchg","bclr","bset"):
            kind = ("btst","bchg","bclr","bset").index(name) << 6
            if ops[0].startswith("#"):
                op,extra = self.EA(0x0800 | kind,ops[1],0,1);return self.Out(op,self.Value(ops[0][1:]),*extra)
            op,extra = self.EA(0x0100 | kind | (int(ops[0][1]) << 9),ops[1],0);return self.Out(op,*extra)
        if name in ("add","sub","cmp","and","or","eor","adda","suba","cmpa","mulu","muls","divu","divs"):
            line = { "ad":0xD000,"su":0x9000,"cm":0xB000,"an":0xC000,"or":0x8000,"eo":0xB000,"mu":0xC000,"di":0x8000 }[name[:2]]
            if name[:2] in ("mu","di"):
                op,extra = self.EA(line | (int(ops[1][1]) << 9) | (0x1C0 if name[3] == "s" else 0xC0),ops[0],1);return self.Out(op,*extra)
            if IsA(ops[1]):
                op,extra = self.EA(line | (self.Register(ops[1]) << 9) | (0x1C0 if size == 2 else 0xC0),ops[0],size);return self.Out(op,*extra)
            if IsD(ops[1]) and name != "eor":
                op,extra = self.EA(line | (int(ops[1][1]) << 9) | (size << 6),ops[0],size);return self.Out(op,*extra)
            op,extra = self.EA(line | (int(ops[0][1]) << 9) | 0x100 | (size << 6),ops[1],size);return self.Out(op,*extra)
        if name[:-1] in SHIFTS and name[-1] in "lr":
            kind,left = SHIFTS[name[:-1]],(name[-1] == "l") << 8
            if len(ops) == 1: op,extra = self.EA(0xE0C0 | (kind << 9) | left,ops[0],1);return self.Out(op,*extra)
            count = (self.Value(ops[0][1:]) & 7) if ops[0].startswith("#") else int(ops[0][1]) | 0x10
            return self.Out(0xE000 | ((count & 7) << 9) | left | (size << 6) | ((count & 0x10) << 1) | (kind << 3) | int(ops[1][1]))
        if name.startswith("db"):
            c = "f" if name == "dbra" else name[2:]
            return self.Out(0x50C8 | (CONDITIONS.index(c) << 8) | int(ops[0][1]),self.Distance(ops[1]))
        if name[0] == "b" and (name in ("bra","bsr") or name[1:] in CONDITIONS):
            c = { "bra":0,"bsr":1 }.get(name,CONDITIONS.index(name[1:]) if name[1:] in CONDITIONS else 0)
            distance = self.Distance(ops[0])
            if suffix == "s":
                if self.final and (distance == 0 or not -128 <= distance <= 127): raise AsmError("too far")
                return self.Out(0x6000 | (c << 8) | (distance & 0xFF))
            return self.Out(0x6000 | (c << 8),distance)
        if name[0] == "s" and name[1:] in CONDITIONS:
            op,extra = self.EA(0x50C0 | (CONDITIONS.index(name[1:]) << 8),ops[0],0);return self.Out(op,*extra)
        raise AsmError("no instruction " + name)

    def Distance(self,label): return self.Value(label) - len(self.code) - 2

    def Line(self,line):
        text = re.sub(r";.*","",line).rstrip()
        m = re.match(r"([A-Za-z_.][A-Za-z0-9_.]*):?",text)
        if m:
            rest = text[m.end():].strip()
            if rest.lower().startswith("equ "): self.labels[m.group(1)] = self.Value(rest[4:]);return
            self.labels[m.group(1)] = len(self.code)
            text = rest
        text = text.strip()
        if text == "": return
        name,_,rest = text.partition(" ")
        name = name.lower()
        ops = [ o.strip() for o in re.split(r",(?![^(]*\))",rest) ] if rest.strip() else []
        if name.startswith("dc."):
            for o in re.findall(r'"[^"]*"|[^,]+',rest):
                o = o.strip()
                if o.startswith('"'): self.code += o[1:-1].encode("latin-1");continue
                self.code += (self.Value(o) & (0xFF,0xFFFF,0xFFFFFFFF)[SIZES[name[3]]]).to_bytes((1,2,4)[SIZES[name[3]]],"big")
        elif name.startswith("ds."): self.code += bytes(self.Value(rest) * (1,2,4)[SIZES[name[3]]])
        elif name == "even": self.code += bytes(len(self.code) & 1)
        else: self.Instruction(name,ops)

    def Assemble(self,source):
        lines,i = [],0
        def Expand(from_,depth):                                                # rept and endr
            out = [];n = from_
            while n < len(source):
                word = re.sub(r";.*","",source[n]).split()
                if len(word) > 1 and word[1] == "rept":                         # A label before it
                    out.append((n + 1,word[0]));word = word[1:]
                if word[:1] == [ "rept" ]:
                    inside,n2 = Expand(n + 1,depth + 1)
                    out += inside * int(word[1]);n = n2
                elif word[:1] == [ "endr" ]: return out,n + 1
                else: out.append((n + 1,source[n]));n += 1
            return out,n
        lines,_ = Expand(0,0)
        for self.final in (False,False,True):
            self.code = bytearray()
            for number,line in lines:
                try: self.Line(line)
                except Exception as e: raise SystemExit("Line {0} : {1} : {2}".format(number,line.strip(),e))
        return bytes(self.code)

def Program(code):                                                              # As a TOS program, with nothing to relocate
    code += bytes(len(code) & 1)
    return struct.pack(">HIIIIIIH",0x601A,len(code),0,0x8000,0,0,0,1) + code

if __name__ == "__main__":
    if len(sys.argv) != 3: raise SystemExit("asm68k.py <source> <program.tos>")
    open(sys.argv[2],"wb").write(Program(Assembler().Assemble(open(sys.argv[1]).read().split("\n"))))
