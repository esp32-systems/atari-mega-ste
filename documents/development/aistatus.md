# Status, for an AI picking this up

**Version 1.1 is released**, and its own files were tried on Linux, Windows (Wine) and the board, where it keeps to full speed (26th December 2026).

Started 25th December 2026. Read this first, then `plans.md`, then the document for the part you are working on. The rules for all of these projects are in `/aux/systems/common/reference.md`, which isn't in this repository.

**Tick each box in `plans.md` the moment that part is done.**

## What it is

An emulator of the Atari STE and ST : a 68000, up to 4MB, and the chips. It runs on the Olimex ESP32-P4-PC and, from the same code, on a PC with SDL3. It is C, with Python scripts, by Paul Robson and Claude, in the mould of `/aux/systems/commodore-128`.

## Where it is now

The ST, STE and Mega STE work on the PC and the board. **Version 1.0 is released**, and its own files were tried on Linux, Windows (Wine) and the board. The repository is public. The picture, blitter and timing have been compared with Hatari's, and about 250 games tried : `../validation.md`. It is at full speed on the board, with 37% of core 0 for an STE. **The aim is under 25%**, so making it quicker goes on : `../limits.md`. What is left is in `../todo.md`.

After any change to the machine, run `python3 source/tests/programs/check.py`. It takes 6 seconds.

## Working rules

- Keep going, and don't stop to ask. Put issues in "Put off till later" in `plans.md`.
- **The board is shared. Don't upload to it, or use it, unless the owner says so for that time.** `make compile` is always all right. Its SD card has the owner's files : this project's directory there is `/atariste`.
- Never commit ROMs or games. `roms/`, `disks/` and `build/` are ignored.
- Don't change the other projects.
- Code is only copied from the owner's own projects, and is listed in `plans.md`. Hatari is GPL : it is read for facts, and run to compare with.
- Commit at the end of each stage. Documents change in the same commit as what they describe.

## Traps

- The 68000 is included by one C file, `atariste_memory.c`. A bus error jumps out of the instruction, so it can only be used while the CPU is running : `isRunning` in `atariste_machine.c`.
- The board's build needs there to be a git commit.
- A test program has to let one vertical blank go by before it starts : one is already waiting, from while it was setting up.
- Two C files with the same name, in the application and a component, stop the board's build.
