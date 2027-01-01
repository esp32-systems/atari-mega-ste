# Using it

An Atari STE, or an ST, on the Olimex ESP32-P4-PC board or on a PC.

## Building it

In `source/atariste` :

| | |
| --- | --- |
| `make emulator` | The PC version, `build/atariste` |
| `make upload` | Build it for the board, and send it |
| `make windows` | The Windows version, on Linux, `build/windows/atariste.exe`. It builds, but hasn't been run |

**It needs a TOS ROM**, which isn't included. It goes in `/systems/roms/atari-mega-ste/` on the SD card, or `build/roms/atari-mega-ste/` for the PC. `roms.md` says which can be used, and how to fetch EmuTOS, which is free.

## The PC version

`build/atariste -storage <directory> [options]`. The directory is its disk : everything given to `-a`, `-b` and the menu is inside it.

| Option | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-st` `-ste` `-megaste` | Which machine |
| `-512k` `-1m` `-2m` `-4m` | How much RAM |
| `-colour` `-mono` | Which monitor |
| `-tos <file>` | This ROM, or `auto` |
| `-a` `-b` `<path>` | What is in that drive : an `.st` or `.msa` image, or a directory |
| `-load <file>` | A program on the PC : it runs from an AUTO folder, on a disk made for it |
| `-fastdisk` | Hardly wait for the disk |
| `-turbo` | The CPU as fast as it will go |
| `-borders` | Show all of the borders |
| `-keystick` | The cursor keys and Right Ctrl are joystick 1 |
| `-type <text>` | Type this after 10 seconds. `\n` is RETURN |
| `-speed <n>` | 1 to 16 times, or 0 for flat out |
| `-frames <n>` `-screenshot <file>` `-dump <file>` | Run this many frames, then save the picture or the memory, and close |
| `-debug` | Start stopped, in the debugger |

## Keys that aren't the ST's

| | |
| --- | --- |
| Ctrl-F11 | The menu |
| Win | All of the borders, or a larger picture |
| Ctrl-F12 | Turbo, on or off |
| Ctrl-Escape | Restart |
| Scroll Lock | The debugger |

## The debugger

Scroll Lock stops the ST, and shows its 68000 : the instructions, the registers and some memory.

| | |
| --- | --- |
| F7 | Do one instruction |
| F8 | The same, but a `BSR`, `JSR` or `TRAP` is done as one |
| F5, Escape or Scroll Lock | Run |
| 0-9, A-F | The address of the instructions shown. With Shift or Ctrl, of the memory |
| Up, Down | The memory, a screenful back or on |
| F2 | Back to where the 68000 is |
| F9 | A breakpoint at the top instruction shown, or take it off. There is one |
| Tab | While it is held, the ST's display |
| F1 | Restart, and stay stopped |

Registers and memory are changed with `control.py`, not here.

## The ST's keys

A key is sent by where it is, so the ROM's language decides what it types.

| PC | ST |
| --- | --- |
| Page Up | HELP |
| End | UNDO |
| F11, F12 | ( and ) of the keypad |
| Either Alt | ALTERNATE |

## Joysticks and the mouse

- A USB mouse is the ST's mouse. The menu has its speed.
- The first gamepad is joystick 1, where most games want it. "First joystick" in the menu changes that.
- **"Gamepads are" in the menu makes them STE joypads**, which a few STE games want, instead of joysticks. The bottom button is A, the right one B, and the left or top one C. Menu (Start) is PAUSE, and View (Select) is OPTION. The keypad's numbers aren't on a gamepad.
- "Cursor keys" in the menu makes them and Right Ctrl a joystick.

## Disks

- **`.st` and `.msa` images** can be read and written. What is written is saved to the file soon after the drive stops, and when the emulator closes.
- **A directory** is made into a disk, up to 880K of it. That disk is write protected.
- `-load` makes one too, so a program that saves files needs an image.
- **The hard disk** is C:, from "Hard disk C:" in the menu, or `-c`. It is used from the next restart, and kept with the settings.
    - **An image** (`.img`, `.hd`, `.ahd`, `.vhd`) can be written to. If it has several partitions they are C:, D: and so on. No driver is needed. The desktop may only show C: ; "Install Disk Drive" adds the others.
    - **A directory** is a disk with what is in it, up to 32MB. It can't be written to. Names are made into 8.3 ones. It is read again at each restart.
    - **To make an image**, `python3 source/scripts/harddisk.py make games.img 30 files/` : 30MB, with what is in `files`. `list` shows what is in one, and `get` copies it all out. TOS 1.00 and 1.02 can only use 16MB in a partition.
    - With no floppy in drive A, the ST starts from C: : its `AUTO` folder is run, and `DESKTOP.INF` used. With one in, it starts from that.
- **TOS starts in about 4 seconds**, with a disk or without. A real one waits 10 seconds for a hard disk, and over half a minute for an empty drive. TOS 2.06 takes 26, as it waits at its logo : any key ends that.

## The menu

The arrows move and change, RETURN chooses, and ESC closes it. Changes to the model, the ROM, the memory and the monitor need "Restart". Everything is kept in `atariste.cfg`.

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py shot   save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
