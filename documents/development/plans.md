# Plan : Atari STE emulator, SDL3 and ESP32-P4-PC

**Status : written 25th December 2026.** The owner's rule is to keep going without stopping to ask. Issues are put off, in "Put off till later", at the end.

An emulator of the Atari STE, which can be an ST. It is a twin design, built as `/aux/systems/common/reference.md` says, in the mould of `commodore-128` : one set of library code, which runs in two places.

- **On the board** : the Olimex ESP32-P4-PC, with HDMI, a USB keyboard, mouse and gamepads, and the SD card.
- **On the PC** : the same code in an SDL3 window, the SD card being a directory. Only the hardware layer differs.

## What the owner asked for

- An Atari STE emulator, which can be an ST by the menu.
- A Mega STE as well, once the ST and STE work (agreed, 25th December 2026). Its 16MHz has to be measured on the board first.
- The ROMs used are kept in `roms/` here, but never in the repository.

## Decisions

Made here, and easy to change unless it says otherwise :

| | |
| --- | --- |
| The CPU | `sinclair-ql`'s 68000, a whole instruction at a time, with its cycles rounded up to 4, as the ST's bus makes them. Bus errors, and interrupts whose vector the machine gives, were added |
| Time | Cycles of the 8MHz clock, which is 8,021,248Hz. The CPU runs until the next thing that a chip will do. A chip that is used is told the cycle in the instruction that it was at |
| Memory | Words as this processor has them, so that a word is read as it is. A pointer for each 64K. The first 64K, and the chips, are looked at closely |
| The picture | Core 0 finds when each line starts and ends as the GLUE does, by looking at the frequency and resolution at certain cycles, so borders are removed with nothing special. It copies the line's words, and core 1 draws them, with each colour change at its cycle |
| Its size | Low resolution 3 x 3, medium 2 x 3, mono 1.5 x 1.5, all the borders 2 x 2 |
| The sound | Core 0 queues what is written, with its cycle. Core 1 makes the sound 36ms behind |
| The keyboard's processor | What it does is written in C. Its 6301 isn't emulated, so the few programs that load their own code into it don't work |
| Disks | `.ST` and `.MSA`, and a directory, which is made into a disk that can't be written to. The sectors are all that there is of a track, so disks with protection that needs more don't work |
| The ROMs | Files, chosen by the model : `../roms.md`. Any TOS of 192K or 256K can be used. EmuTOS, which is free, is used if there is nothing else |
| Licence | MIT. So nothing is taken from xemu's or any GPL code |

## What is reused

All from the owner's own projects.

| Part | From | Commit |
| --- | --- | --- |
| `common display usb hid keyboard sound storage roms network`, `source/runtime`, `source/environment`, `testdisplay` | `commodore-128` | `c0fb209` |
| `control`, `scripts/control.py`, the menu and settings, how it is run (`atariste_run.c`), the queues of lines and sound | `commodore-128`, changed for this | `c0fb209` |
| `cpu68k`, with its tests and disassembler | `sinclair-ql`, changed : see above | |
| The debugger | `sinclair-ql`'s screen, with `commodore-128`'s keys | |

Written for this : `mfp acia ikbd wd1772 ym2149 stesound blitter shifter atariste`.

## Phases

### 1. Starting

- [x] Copy the framework, and build it on the PC
- [x] The 68000, with bus errors and vectors, passes its tests
- [x] `testdisplay` builds on the PC
- [x] The first commit
- [x] `make compile` for the board

### 2. The machine

- [x] Memory, and finding its size
- [x] MFP, ACIAs, keyboard, and their interrupts
- [x] TOS 1.00, 1.02, 1.06, 1.62, 2.06 and EmuTOS get to the desktop
- [x] `control.py`
- [x] The debugger is tried

### 3. Picture and keys

- [x] Low, medium and mono
- [x] Medium looked at
- [x] Colour changes in a line, and each border removed, against Hatari
- [x] STE scrolling, line offset, 4096 colours
- [x] Mouse
- [x] Keys, joysticks

### 4. Disks

- [x] A directory is read
- [x] `.ST` read and written, `.MSA` read and written
- [x] `-load`

### 5. Menu and settings

- [x] The menu, each item
- [x] The settings are kept

### 6. Sound

- [x] YM2149, checked by its frequencies
- [x] The STE's samples
- [ ] The STE's tone controls measured

### 7. The rest

- [x] Blitter
- [x] Turbo
- [x] A hard disk : an image, or a directory
- [ ] The STE's joypads
- [ ] Games and demos. The owner is getting some
- [x] Documents : usage, limits, validation, to do, enhancements, tests, components
- [ ] `install.md`, once there is a download
- [ ] Builds on GitHub, once it has somewhere to be

### 8. Mega STE

- [x] The speed of the board measured : an STE takes 55% of core 0, so 16MHz only just fits
- [ ] The CPU made quicker on the board. The reference wants under 25% of core 0, and says to do it now if not
- [ ] The model, `$FF8E21`, the cache, the clock chip, the second serial chip

## Put off till later

- Where the repository goes. There is no remote yet, so commits aren't pushed.
- Games to test with.
