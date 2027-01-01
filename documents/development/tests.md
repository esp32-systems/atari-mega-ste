# The tests

All need the PC version built first (`make emulator` in `source/atariste`), and run on the PC. None needs the board.

| | Against | How long | |
| --- | --- | --- | --- |
| `python3 source/tests/programs/check.py` | `expected.txt` | 6 seconds | Runs `timing.s`, `borders.s`, `ste.s`, `wide.s` (336 pixel lines), `index.s` (the disk's `$D4`), `blitter.s`, `keys.s` and `harddisk.s` |
| `python3 source/tests/sanity/sound.py tcp:localhost:<port>` | Worked out | 15 seconds | An emulator has to be running, with `-headless -control <port>` |
| `source/shared/parts/68000/test` | SingleStepTests, Musashi | Minutes | The 68000 |

`check.py` needs a ROM in `build/roms/atari-mega-ste`, and which one can change the timings : `expected.txt` was made with TOS 1.62 and 1.02. `timing.s` uses the ACIA, which waits for the E clock, so two of its numbers also change if the ROM takes longer or shorter to start. When a change makes a result different on purpose, compare it with Hatari first, and then use `-keep`.

`wide.s` and `index.s` were checked with what the hardware should do, worked out : 640 bytes for four lines and 672 for wide ones, and a fifth of a second for each turn of the disk. They haven't been run in Hatari, or on a real STE.

## Writing one

The programs are assembled by `asm68k.py`, which is part of the tests. It has the usual instructions, and no more. `mkdisk.py` puts one in the AUTO folder of an `.st` or `.msa` image, which Hatari can run as well.
