# components/shifter : the GLUE and SHIFTER

The GLUE looks at the frequency and the resolution only at certain cycles of a line. Each of those is a stage, and is done with the registers as they are then. **Removing a border isn't a special case anywhere** : a program changes a register just as the GLUE looks, and the stage doesn't happen.

| Cycle | |
| --- | --- |
| 4 | A mono line starts. If it is left at once, that is a colour line with no left border |
| 52, 56 | A 60Hz line starts, a 50Hz one |
| 54 | How long the line is, 508 or 512 |
| 64 | In line 0 : the vertical blank's interrupt, and how many lines this frame has |
| 372, 376 | A 60Hz line ends, a 50Hz one |
| 460 | Any line ends, if nothing has ended it |
| 10 before the end | Whether the next line is the first with a picture, or the first without |

An STE's are a little different, as it can start fetching sooner.

**A 336 pixel line** : if a scroll is written to `$FF8265` and then 0 to `$FF8264`, within 40 cycles, an STE goes on starting each line 16 pixels sooner, and fetches 8 more bytes. That is as Hatari has it, and it is seen in Obsession.

**The address read is 8 cycles behind** the access. (It was 4 here until Big Business showed that `STOP` had let the 68000 get out of step with the display : both are now on the same 4 cycles.) **A pixel is seen 28 cycles after** it is fetched, so a colour that is written has to be drawn that much to the left. Both were found by running `borders.s` in Hatari.
