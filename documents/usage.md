# Using it

An Atari STE, or an ST, on the Olimex ESP32-P4-PC board or on a PC.

## Building it

In `source/atariste` :

| | |
| --- | --- |
| `make emulator` | The PC version, `build/atariste` |
| `make upload` | Build it for the board, and send it |
| `make windows` | The Windows version, on Linux, `build/windows/atariste.exe`. It builds, but hasn't been run |

**It needs a TOS ROM**, which isn't included. It goes in `/roms/atariste/` on the SD card, or `build/roms/atariste/` for the PC. `roms.md` says which can be used, and how to fetch EmuTOS, which is free.

## The PC version

`build/atariste -storage <directory> [options]`. The directory is its disk : everything given to `-a`, `-b` and the menu is inside it.

| Option | |
| --- | --- |
| `-st` `-ste` | Which machine |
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
| Print Screen | The menu |
| Win | All of the borders, or a larger picture |
| Ctrl-F12 | Turbo, on or off |
| Ctrl-Escape | Restart |
| Scroll Lock | The debugger |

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
- "Cursor keys" in the menu makes them and Right Ctrl a joystick.

## Disks

- **`.st` and `.msa` images** can be read and written. What is written is saved to the file soon after the drive stops, and when the emulator closes.
- **A directory** is made into a disk, up to 880K of it. That disk is write protected.
- `-load` makes one too, so a program that saves files needs an image.
- **TOS starts in about 4 seconds**, with a disk or without. A real one waits 10 seconds for a hard disk, and over half a minute for an empty drive. TOS 2.06 takes 26, as it waits at its logo : any key ends that.

## The menu

The arrows move and change, RETURN chooses, and ESC closes it. Changes to the model, the ROM, the memory and the monitor need "Restart". Everything is kept in `atariste.cfg`.
