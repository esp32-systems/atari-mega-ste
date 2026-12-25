# To do

Outstanding work only. **When something is done, take it out of here**, and tick its box in `development/plans.md`. As of 25th December 2026.

## On the PC

- `$D4` and the 336 pixel lines have no test program, only a game each.
- More games and demos, above all commercial ones, which use the machine harder. `validation.md` has those tried.
- The debugger's commands, beyond stopping and stepping.
- The tone controls of the STE haven't been listened to or measured.
- The Windows version draws the same desktops as the Linux one, but under Wine. With a ROM it hasn't been tried on Windows itself.
- The STE's joypads with a game that uses them, and a real gamepad.

## On the board

**Only when the owner says that it can be used.** It starts, at full speed. The owner tried it on 25th December 2026, before version 1.0, and it "seems okay".

- **The CPU is slower than is wanted** : an STE's desktop takes 35% of core 0, and the aim is under 25%. About 22 of that is the 68000, 4 the picture and 4 the other chips. Its loop is about 30 of the board's instructions for each of the 68000's, with nothing waiting for memory, so a real gain needs another design, such as several instructions decoded at once.
- Each key, the joysticks and the sound, one at a time.

## For the owner

- Some games.
