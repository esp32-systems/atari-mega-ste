# Limits

What it doesn't do, and what differs. As of 25th December 2026.

## What it doesn't do

- **Disks with protection that needs more than their sectors.** So `.STX`, `.IPF` and `.SCP` files aren't read.
- **Programs that load their own code into the keyboard's processor.** What it does is written in C.
- A hard disk controller, cartridges, the serial and MIDI ports, and the printer.
- The STE joypad's 12 number keys, from a gamepad. (`control.py pad` can press them.) The paddles and light pen.
- The Mega STE's cache itself : with it on, the 68000 is always at twice the speed, and at 16MHz without it, 1.25 times. In Hatari that is about 1.33 in `mega.s`.
- Anything on the Mega STE's second serial chip : it is there, nothing is plugged in, and it never interrupts. Nor is there a VME bus or a 68881.
- Setting the Mega STE's clock chip : its time is always this computer's.

## Where it differs from a real one

- **Time is a whole instruction at a time**, rounded up to 4 cycles. Where the 68000 uses the bus inside one is worked out when a chip is used.
- **A shared blitter** takes turns by cycles. A real one counts uses of the bus, so there it takes about 9% longer.
- **Changing the resolution in a line** changes all of it, except for removing the left border.
- 50 frames a second on a 60Hz display : on the board one frame in five is shown twice.
- **An empty drive gives up at once**, where a real one waits for ever. That is so TOS starts quickly.
- **The hard disk has no controller.** TOS uses it through a small driver in the cartridge port. A program that uses the controller itself, such as Atari's or another hard disk driver, or a formatter, finds nothing there.
- **A directory as a hard disk can't be written to**, and is 32MB at most.
- **The ROM's clock (`$4BA`) is moved on to 10 seconds** when an STE's ROM first looks for a hard disk after a reset, as it would wait until then.
- **With `-fastdisk`, or fast disks in the menu, some copy protection fails**, as it times the disk. F29 Retaliator is one.
- Turbo makes only the CPU faster, so a program that times itself by counting instructions goes wrong.

## Where it differs from Hatari

These are in the test programs, and nothing is known to need them.

- A line's border switches 12 cycles too soon, or 8 too late, remove different parts of it.
- After the STE's scrolling is turned off with `$FF8264` in the right border, the next line's address is 8 bytes less.
- On an STE, a left border switch 4 cycles sooner than usual gives 20 more bytes in Hatari. Here it does nothing, as on an ST.
- The MFP's timers can be one count different, as their clock isn't the CPU's.

## Speed

Measured on the board, the desktops on 26th December 2026 and the games on the 25th. All of them are at full speed, 50 frames a second.

| | Of core 0 | Frames drawn |
| --- | --- | --- |
| An STE, on the desktop | 35% | 50 |
| A Mega STE at 16MHz, on the desktop | 54% | 50 |
| Obsession, on an STE | 38 to 59% | 50 |
| Lethal Xcess, on an STE, 22 seconds after a reset | 36% | 50 |

Flat out, an STE's desktop runs at 3.3 times its speed. They change by 2% or so from one time to the next. A program that is harder work than the desktop at 16MHz may not fit. The aim is under 25%.

On the PC, 60 seconds takes about one.
