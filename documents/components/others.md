# The other chips

| Component | |
| --- | --- |
| `mfp` | The 68901 : timers, interrupts, and its inputs. Its clock is 2.4576MHz |
| `acia` | The two 6850s : the keyboard's, and MIDI, which has nothing on it |
| `ikbd` | What the keyboard's processor does, in C : its commands, the mouse, joysticks and clock |
| `wd1772` | The disk controller, by sectors. A track that is read is made from them |
| `ym2149` | The sound chip, and its ports |
| `stesound` | The STE's samples and tone controls |
| `blitter` | A line at a time, or shared with the CPU |
| `cpu68k` | The 68000, from `sinclair-ql` |

## The hard disk (`atariste_harddisk.c`)

There is no controller. TOS uses drives through three vectors : `hdv_bpb`, `hdv_rw` and `hdv_mediach`. A driver of a few lines (`cartridge/harddisk.s`) is in the cartridge port at `$FA0000`, and TOS runs it just before it would start from a disk. It puts its own addresses in the vectors, and makes C: the drive to start from if there is no floppy.

Each function reads a word at `$FA0800` onwards. That calls `_Call()`, which looks at the 68000's registers and stack, does the work, and puts the answer in D0. It reads as 0 if it was for the hard disk. If not, the driver goes on to what was in the vector before.

- What all the emulators share (the display, USB, storage, network and so on) is a submodule, `source/shared`, from https://github.com/esp32-systems/components. Clone with `--recurse-submodules`, or the build fetches it. A part in `source/components` is used before one that is there.
- After it is installed the cartridge's first long reads as `$FFFFFFFF`, or the desktop has an icon for it. The 68000's `RESET`, which TOS does as it starts, brings it back.
- TOS's own buffers are for 512 byte sectors. A partition over 32MB has larger ones, so the driver takes memory with `Malloc` for others.
- An image is read and written as it is used, and synchronised a second after the last write.
- A directory's FAT is worked out when it is read, as each file is in one piece. Only the directories are in memory.

`make` in `components/atariste/cartridge` makes `harddisk_rom.h` from the driver. It only needs doing if it changes.
