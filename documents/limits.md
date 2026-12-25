# Limits

What it doesn't do, and what differs. As of 25th December 2026.

## What it doesn't do

- **Disks with protection that needs more than their sectors.** So `.STX`, `.IPF` and `.SCP` files aren't read.
- **Programs that load their own code into the keyboard's processor.** What it does is written in C.
- A hard disk controller, cartridges, the serial and MIDI ports, and the printer.
- The STE's joypad ports. They read as if nothing is pressed.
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
- Turbo makes only the CPU faster, so a program that times itself by counting instructions goes wrong.

## Where it differs from Hatari

These are in the test programs, and nothing is known to need them.

- A line's border switches 12 cycles too soon, or 8 too late, remove different parts of it.
- After the STE's scrolling is turned off with `$FF8264` in the right border, the next line's address is 8 bytes less.
- On an STE, a left border switch 4 cycles sooner than usual gives 20 more bytes in Hatari. Here it does nothing, as on an ST.
- The MFP's timers can be one count different, as their clock isn't the CPU's.

## Speed

Measured on the board on 25th December 2026, with an STE about 10 seconds after a reset, and nothing in the drives. The screen was still white, so this may not be what the desktop takes.

| | |
| --- | --- |
| At normal speed | 50 frames a second, all of them drawn. 55% of core 0, 23% of core 1 |
| Flat out | 1.95 times real speed, so 15.7MHz |
| Turbo | 18MHz, at 94% of core 0 |

**A Mega STE** showing TOS 2.06's desktop takes 53% of core 0 at 8MHz, and 82% at 16MHz, at full speed with every frame drawn. A program that is harder work than that at 16MHz may not fit. The CPU has to be made quicker.

On the PC, 60 seconds takes about one.
