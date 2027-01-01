# Changes

What has changed, newest first.

## 1st January 2027 : version 1.5

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.4

- **On the SD card, everything but the ROMs is in `/software/atari-mega-ste`**, which was `/atari-mega-ste`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/atari-mega-ste`.
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.3

- **On the SD card, the ROMs go in `/systems/roms/atari-mega-ste`**, which were in `/roms`. **Everything else is in `/atari-mega-ste`**, which was `/atariste`. Move yours, or it won't find them.
- **F29 Retaliator loads.** The disk controller forgot which track it was on when a program used the 68000's `RESET`. It wants the disk at its real speed.
- **TOS goes back to the desktop after a program crashes**, with the right number of bombs. It drew them for ever, as the 68000 lost the top 8 bits of an address after a bus or address error.
- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **The menu's lists start in `/atari-mega-ste`**, if it is there and nothing has been chosen yet, and not at the top of the card.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.2

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.
- **The debugger shows memory as separate bytes**, not run together.
- The mouse's right button is the right one. It was the middle one.
- **`control.py` is the same in every one of these emulators.** What is only for this one is in `machine.py`, beside it. All the commands are in `documents/control.md`. Some have changed : joysticks are numbered from 1, `run` takes its frames in decimal. It can `try` a file from the PC, and `shot` takes PNG or PPM.
- **The debugger's keys are the same in every one of these emulators.** Up and Down move its memory, and Escape runs it. They are all in `documents/usage.md`.
- **The debugger's cycles are those since the frame began**, in decimal.

## 26th December 2026 : version 1.1

- **The 68000 is a little quicker** on the board : 2% flat out, and a Mega STE's desktop is 54% of core 0, from 55 to 57. Each instruction is given the 68000's state, memory is found with one addition fewer, and what stops it is looked for with one test. All the instruction tests give what they did.
- **The board's green LED flashes while something loads.**
- **The first joystick can have both ports** ("First joystick" in the menu). If there is a second gamepad, each has its own.
- **In a list of files, a letter goes to the first name that starts with it**, and again to the next.
- **The debugger's disassembly is in lower case**, but for its hex numbers.

## 25th December 2026 : since version 1.0

- **Gamepads can be the STE's joypads**, by "Gamepads are" in the menu, and `control.py pad`.
- `$FF9200` can only be read as a word, as in Hatari.
- The debugger's keys are in `usage.md`, and `source/tests/programs/debugger.py` tries each.
- **The STE's bass and treble were measured, and corrected.** Turning them down did only about half of what it should, and the treble's turnover was too low. `source/tests/programs/tones.py` measures them.
- The 68000's loop keeps its addresses in registers, and its cycles are with the 68000's registers. An STE's desktop takes 35% of core 0, and was 36%.

## Version 1.0, 25th December 2026

- **The monitor is always 60Hz.** "Display" isn't in the menu any more (the owner). The ST itself is still 50Hz.
- **The picture was compared with Hatari's**, and corrected : where in a line the address is read, where colours change, and where a line with no left border starts. A frame's length is decided at its start, so removing the bottom border works.
- The blitter's last word in a line, when it isn't read, is whatever was on the bus.
- The ACIAs, and the interrupts of the picture, wait for the 68000's E clock. The YM2149 waits once in an instruction.
- **It was run on the board**, and starts : `../limits.md` has its speed.
- **It is quicker on the board** : an STE's desktop takes 37% of core 0, and was 54%. Obsession takes 38 to 59%, and was 80%, with all of its frames drawn, not 30 of 50.
    - The 68000 looks at one flag before each instruction, not at eight things. It is set when any of them changes.
    - A long is looked up once in the table of memory, not twice.
    - The 247 instructions that games use most, and the loop that runs them, are in internal RAM.
    - The lines waiting for core 1 are packed, so a whole frame of them fits, and core 0 seldom waits.
    - The supervisor writes to the first 64K, but for the first 8 bytes, as quickly as the rest.
    - When the disk, keyboard, sound and blitter are next due is kept until a register is used, or one of them has run.
    - A frame is drawn while the end of the last is still being copied to the display. It was skipped.
    - The planes and colours of a line are looked up in tables.
    - The next timer to end is kept, not worked out each time, and one that doesn't interrupt is left until it is read.
- **There is a Mega STE**, by the menu or `-megaste`, with TOS 2.06. It has the 16MHz speed, interrupt masks, clock chip, serial chip and switches.
- The supervisor reads the first 64K, where TOS has its variables, as quickly as the rest. That is a tenth of core 0 for a Mega STE at 16MHz.
- TOS 2.05 and later start in a few seconds, on any model : the memory test and the 80 second wait for a hard disk are skipped.
- An instruction that writes over the next two words doesn't change what the 68000 does, as it had fetched them. Orbiter's protection needs that.
- Writing a colour doesn't stop the 68000 to look at every chip, as it changes nothing for them. Lethal Xcess's title picture is at full speed on the board : it was 33 frames a second.
- The 68000 stays in step with the display after a `STOP`, and the video address counter is 4 cycles later. Big Business's first screen, with all the borders open, is right.
- The disk controller never says that it lost data, as the DMA chip always answers it. Chase HQ and Rogue Trooper stopped at that.
- The keyboard takes as long as a real one to answer a question. Alien Storm crashed, as it was too soon.
- The STE's lines can be 336 pixels wide, by writing 1 to `$FF8265` and then 0 to `$FF8264`. Obsession does.
- The disk controller's `$D4` command interrupts at each index. Lethal Xcess waits for one.
- A joystick's fire button is also a mouse button while the mouse is on, as it is one wire. Megastar waits for it.
- There can be a hard disk, C: onwards : an image, or a directory. `scripts/harddisk.py` makes an image.
- An empty drive gives up at once, and an STE's ROM doesn't wait for a hard disk, so TOS starts in about 4 seconds, not 14 or more.
- `-load` says so if there is no such file.
- Test programs, with an assembler for them.
- **The first version** : the ST and STE, which get to the desktop with each TOS tried.
