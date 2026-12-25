#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      desktop.py
#       Purpose :   Is a picture from -screenshot the desktop, and not blank ?
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 desktop.py <picture.ppm>
#
#       A blank display is one colour, with perhaps a border. The desktop is mostly green, with a white menu bar.
#

import sys

data = open(sys.argv[1],"rb").read()
head = data.split(b"\n",3)
if head[0] != b"P6": raise SystemExit("It isn't a PPM")
pixels = head[3]
total = green = white = 0
for i in range(0,len(pixels) - 2,3 * 7):                                        # Some of them are enough.
    r,g,b = pixels[i:i + 3]
    total += 1
    green += g > 200 and r < 60 and b < 60
    white += r > 200 and g > 200 and b > 200
print("{0} : {1}% green, {2}% white".format(sys.argv[1],green * 100 // total,white * 100 // total))
sys.exit(not (green * 5 > total and white * 50 > total))
