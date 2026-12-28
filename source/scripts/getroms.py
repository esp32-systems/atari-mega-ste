#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      getroms.py
#       Purpose :   Fetch EmuTOS, the free ROM, into build/roms/atari-mega-ste.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       From EmuTOS's own downloads. Each is checked. documents/roms.md has the rest.
#
# *******************************************************************************************
# *******************************************************************************************

import hashlib,io,os,sys,urllib.request,zipfile

SITE = "https://downloads.sourceforge.net/project/emutos/emutos/1.4/"
ROMS = [ ("emutos-256k-1.4.zip","etos256uk.img","3bfdc561eb193a8f65aa772169aa2aca241015a2bad9388a2fea3326b1b0aeb0"),
         ("emutos-192k-1.4.zip","etos192uk.img","2d6f3f6f304c9ba340aff8d47ba72b274ae29b8fbe6214138846dada97edf0f3") ]

target = os.path.join(os.path.dirname(os.path.abspath(__file__)),"..","..","build","roms","atari-mega-ste")
os.makedirs(target,exist_ok = True)
for archive,name,sha in ROMS:
    path = os.path.join(target,name)
    if os.path.exists(path) and hashlib.sha256(open(path,"rb").read()).hexdigest() == sha:
        print("{0} is there already".format(name))
        continue
    request = urllib.request.Request(SITE + archive,headers = { "User-Agent":"Wget/1.21" })
    with zipfile.ZipFile(io.BytesIO(urllib.request.urlopen(request,timeout = 60).read())) as z:
        data = [ z.read(n) for n in z.namelist() if os.path.basename(n) == name ]
    if len(data) != 1 or hashlib.sha256(data[0]).hexdigest() != sha:
        sys.exit("{0} isn't what it should be, so it wasn't kept".format(name))
    with open(path,"wb") as f: f.write(data[0])
    print("{0} : {1} bytes".format(name,len(data[0])))
