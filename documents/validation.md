# Validation

What has been tested, all of it on the **PC** unless it says so. **On the board**, it starts and runs at full speed, and the owner says that it seems to work fine (25th December 2026). "Hatari" is Hatari 2.6.1, in its cycle exact mode, with the same ROM and the same disk.

## Chips

| Test | Against | Result |
| --- | --- | --- |
| The 68000's instructions, each with its cycles | SingleStepTests | 1,000,057 pass. 3 known bad tests are skipped |
| The 68000, random code | Musashi | No difference |
| `prefetch.s` : 13 instructions that write over the ones after them | Hatari | The same |
| `mega.s` : a Mega STE's speeds, interrupt masks, clock chip, serial chip and switches | Hatari | The same, but for 16MHz without the cache : 6258 loops, and 6675 in Hatari |
| `timing.s` : how long 24 things take, with waits for the MFP, ACIA and YM2149, and interrupts | Hatari | The same, except for the two below, some interrupts by up to 12 cycles, and an MFP timer by 1 |
| `borders.s` : colour changes in a line, and the top, left, right and bottom borders removed, on an ST and an STE | Hatari | The address after it is the same. 99% of the pixels are |
| `ste.s` : scrolling, line offset, `$FF8264`, setting the address, 4096 colours, medium | Hatari | 98% of the pixels are the same. One line's address is 8 less : `limits.md` |
| `blitter.s` : 224 blits with random registers | Hatari | Memory and registers are the same after each |
| `pads.s` : each row of both STE joypads, with 21 buttons held between them, and `$FF9200` read as a byte | Worked out from Hatari's source | The same. With several rows at once Hatari gives only the first, and here they are combined |
| `tones.py` : a sine through the STE's bass, treble and volume, at 34 settings and frequencies | The curves of the LMC1992, with the turnovers that Hatari gives | Within 0.5dB |
| `debugger.py` : each of the debugger's keys, with a small program | What the 68000 should have done | All right |
| `harddisk.s` : started from C:'s `AUTO`, then a directory made, and 100,000 bytes written and read back, on 16MB and 100MB images. A directory refuses to be written to, and is read | Worked out. `fsck.fat` finds nothing wrong with the images | Right, with TOS 1.00, 1.02, 1.06, 1.62, 2.06 and EmuTOS. Right on the board, with TOS 1.62 and a 4MB image |
| `keys.s` : a file written and read on `.st` and `.msa`, keys, joysticks, typing | Worked out | Right |
| `sound.py` : pitch, volumes, an envelope, noise, and the STE's samples | Worked out | Right, to 1% |

`EXG` twice and `MULU` look 4 cycles longer than in Hatari in `timing.s`. That is when it reads the counter : with a `NOP` after them they are the same.

## ROMs

| | To the desktop | Opens a disk |
| --- | :---: | :---: |
| TOS 1.00 (US), ST | ✓ | |
| TOS 1.02, ST | ✓ | ✓ |
| TOS 1.06, STE | ✓ | |
| TOS 1.62, STE | ✓ | ✓ |
| TOS 2.06, STE | ✓ | ✓ |
| EmuTOS 1.4, 192K and 256K | ✓ | ✓ |

Mono was tried with 1.62, 2.06 and EmuTOS. 512K, 1MB, 2MB and 4MB were tried with 1.62.

## The rest

- The menu : each item changes what it should, and the settings are there when it starts again.
- The debugger stops, steps, and goes on.
- Turbo gets to the desktop, in colour and mono.

## Games and demos

None yet.

## Games

Free ones, tried on the PC on 25th December 2026 with a script : started, a few seconds played, and the pictures looked at. None is in the repository.

| Game | From | Result |
| --- | --- | --- |
| Chroma Grid 1.07 (STE) | https://github.com/PeyloW/ChromaGrid, MIT | Its title, menu, scrolling message and music. No level was played |
| Lunar Rider, Orbital Patrol, Jump Quest (STE) | https://github.com/geekychris/atari_st_games, MIT | Play, with the joystick and sound |
| Pea Shooter Blast, Orb Hunter, StakAttack, Bullion Dash (STE), Nova Defense, Frank the Frog (ST) | The same | Play, with the keyboard and mouse |
| CORE (ST) | https://github.com/flindholm-lab/CORE, MIT | Starts, and its first level is drawn |
| Rayoid (ST) | https://github.com/gorhill/rayoid | Its menus. No game was played |
| Megastar (ST, `.msa`) | https://www.final-memory.org/?p=88, freeware | Plays, since the fire button is also a mouse button |

The owner's own disks, on the PC, the same way :

- **Obsession** (STE) : its table is played on, and scrolls. **Lethal Xcess** (ST and STE) : to its title picture. Both needed a fault here mended.
- **51 well known ones as an ST** : nearly all get to their title or further, or to a question or the desktop where the script stopped. Not Starglider, which stays black : it looks for a sector numbered 247 as copy protection, which an `.st` image can't have, and it stops at the same place in Hatari. Stardust needs an STE, as it uses its sound, and starts on one. As an ST it stays black, and Hatari has a bus error there.
- **200 more, spread through the alphabet, as an ST** : Chase HQ, Rogue Trooper and Alien Storm failed here and not in Hatari, and are mended, and so is Big Business. Jetsons crashes once its first page is left, at the same instruction and address in Hatari, so that is the disk. Trauma and Resolution 101 crash in Hatari as well, and Live and Let Die stays white in both.
- **63 of those had stopped at the desktop**, and were run as an STE (TOS 1.62) with a `DESKTOP.INF` that starts them. Most get to their title or further. Eleven crashed, and were tried again with the program renamed `G.PRG`, as the name in the first `DESKTOP.INF` was at fault for some : Block Out, Cyberdrome, Flipside, Planet of Lust, The Sentinel and Under the Ice start. Batman - The Movie and Star Raiders crash in Hatari too, at the same places, and Rampage goes back to the desktop in both. Orbiter decodes itself over instructions that the 68000 has already fetched, which is mended, and it asks for a disk in drive B as in Hatari. F1 Manager says `TOS error #35` with the fast disk, and starts without it : that is TOS 1.62's own fault. As the desktop starts it clears memory with so little stack that a vertical blank with a timer interrupt in it writes over the record of a disk buffer. It depends on when they come, and a real STE could do it. 18 more at the desktop couldn't be started that way, and weren't tried.
- **Some want an ST** : Rick Dangerous, Arkanoid, Virus, Barbarian and Kick Off run on one, and crash or stay black on an STE (TOS 1.62, 4MB), and in Hatari as one.
- **51 as a Mega STE**, with TOS 2.06 : most are as they are on an ST. Prince of Persia, Rick Dangerous, Lotus Turbo Challenge II, James Pond II and Arkanoid don't run, and do the same in Hatari.
- **On the board** : Obsession loads and shows its table properly, at full speed, but with 95% of core 0 busy (some of that is waiting for core 1 to draw) and 25 frames a second drawn. Lethal Xcess was at 0.65 of real speed at its title picture, which writes colours all the time, and is now at full speed there (85% of core 0) and after it (48%).

Some of the MIT ones have words that overlap. The author's own pictures have the same, and Hatari shows the same title for Jump Quest.
