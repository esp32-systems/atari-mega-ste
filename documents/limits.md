# Limits

What it doesn't do, and what differs. As of 25th December 2026.

## What it doesn't do

- **Disks with protection that needs more than their sectors.** So `.STX`, `.IPF` and `.SCP` files aren't read.
- **Programs that load their own code into the keyboard's processor.** What it does is written in C.
- A hard disk, the cartridge port, the serial and MIDI ports, and the printer.
- The STE's joypad ports. They read as if nothing is pressed.
- The Mega STE, which is planned.

## Where it differs from a real one

- **Time is a whole instruction at a time**, rounded up to 4 cycles. Where the 68000 uses the bus inside one is worked out when a chip is used.
- **A shared blitter** takes turns by cycles. A real one counts uses of the bus, so there it takes about 9% longer.
- **Changing the resolution in a line** changes all of it, except for removing the left border.
- 50 frames a second on a 60Hz display : on the board one frame in five is shown twice.
- Turbo makes only the CPU faster, so a program that times itself by counting instructions goes wrong.

## Where it differs from Hatari

These are in the test programs, and nothing is known to need them.

- A line's border switches 12 cycles too soon, or 8 too late, remove different parts of it.
- After the STE's scrolling is turned off with `$FF8264` in the right border, the next line's address is 8 bytes less.
- On an STE, a left border switch 4 cycles sooner than usual gives 20 more bytes in Hatari. Here it does nothing, as on an ST.
- The MFP's timers can be one count different, as their clock isn't the CPU's.

## Speed

**It has never been run on the board**, so how fast it is there isn't known. On the PC, 60 seconds takes about one.
