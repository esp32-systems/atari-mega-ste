# The hardware

What the emulator does, and how the machine works where that isn't obvious. Times are in cycles of the 8MHz clock. `sources.md` says where it is all from.

## The memory map

| Address | |
| --- | --- |
| `$000000`-`$3FFFFF` | RAM. The first 8 bytes are the ROM's. Only the supervisor can use the first 2K |
| `$E00000`-`$E3FFFF` | A 256K TOS : 1.06, 1.62, 2.06 |
| `$FA0000`-`$FBFFFF` | A cartridge. The hard disk's driver is there, if there is one (`components/others.md`) |
| `$FC0000`-`$FEFFFF` | A 192K TOS : 1.00, 1.02, 1.04 |
| `$FF8000`-`$FFFFFF` | The chips, for the supervisor only |

Anything else is a bus error, and so is a chip that this model hasn't got, which is how TOS finds out what it is on. An ST has no bus error at a Mega ST's clock (`$FFFC20`-`$FFFC3F`), though it isn't there.

RAM is in two banks of 128K, 512K or 2MB, and `$FF8001` is told which. TOS tells it 2MB, writes, and looks for where that appears. The ST sends an address to the RAM as two halves (row and column), so with the wrong size the bits between them are lost. The STE mixes the halves, so only the top is.

## The picture

A line is 512 cycles at 50Hz, 508 at 60Hz, 224 on a mono monitor. A frame is 313, 263 or 501 lines. The GLUE compares the frequency (`$FF820A`) and resolution (`$FF8260`) with what it wants at these cycles :

| Cycle | STE | |
| --- | --- | --- |
| 4 | 4 | A mono line starts |
| 52 | 36 | A 60Hz line starts |
| 54 | 37 | How long this line is |
| 56 | 40 | A 50Hz line starts |
| 64 | 68 | The vertical blank's interrupt, in line 0 |
| 164 | 164 | A mono line ends |
| 372 | 372 | A 60Hz line ends |
| 376 | 376 | A 50Hz line ends |
| 460 | 460 | Any line ends |
| 502 | 500 | Does the picture start or end with the next line ? |

The picture is in lines 63 to 262 at 50Hz, 34 to 233 at 60Hz, 34 to 433 mono. A line fetches a word each 4 cycles. So with the left border gone there are 26 more bytes, and with the right 44.

An STE starts fetching 16 cycles sooner when it is scrolled, to have the next pixels ready. `$FF8264` scrolls without that.

## Interrupts

| Level | |
| --- | --- |
| 2 | The end of each line. TOS doesn't use it |
| 4 | The vertical blank |
| 6 | The MFP, which gives its own vector. The keyboard, disk, blitter and timers are all in it |

## The MFP

Its timers count at 2.4576MHz, which isn't a fraction of the CPU's clock. Time in it is kept in units of which there are 31333 in one of its ticks and 9600 in a CPU cycle, so it never drifts. Timer B counts the ends of the picture's lines.
