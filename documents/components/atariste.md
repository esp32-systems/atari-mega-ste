# components/atariste : the machine

| File | |
| --- | --- |
| `atariste_memory.c` | RAM, the ROM, the MMU's settings, and the 68000 itself (built in here so memory is quick) |
| `atariste_machine.c` | The chips' addresses, interrupts, the disk's DMA, and running until the next event |
| `atariste_run.c` | Frames at the right speed, turbo, pausing |
| `atariste_video.c` | The queue of lines to core 1, and putting them on the display |
| `atariste_sound.c` | The queue of sound to core 1, which makes it |
| `atariste_keyboard.c` | Keys, joysticks, the mouse, and typing by itself |
| `atariste_disk.c` | Images, and disks made from directories |

## Time

`clock` is in cycles of 8MHz. The CPU runs until the next thing that a chip will do. A chip that is used is told the cycle that the access ends at, which `MEMAccessCycles()` works out from the instruction.

Waits are added to the instruction by `MEMAddCycles()` :

| | Cycles |
| --- | --- |
| MFP | 4 |
| YM2149 | 4, once in an instruction, or every fourth use in a `MOVEM` |
| ACIA | 6, then until the E clock (every 10 cycles) |
| Interrupt | 44, and 12 for the MFP's vector, or 10 after the E clock for the others |

## Memory

It is kept as words in this processor's order, so byte `a` is at `a^1`. There is a pointer for each 64K. The chips go through functions, and so does the first 64K, except when the supervisor reads it.

**The two words after an instruction** have been fetched by the time that most write (one, for `MOVE` other than to `-(An)`, and `MOVEM`). They aren't kept, as that would slow everything : a write to them is, and `_Execute()` does it when the next instruction, which is run by itself, has finished.
