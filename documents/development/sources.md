# Sources

Where the facts in the emulator came from. **No code was copied from any of these** : they were read to find out what the machine does, or run to compare with.

| Source | What was taken from it |
| --- | --- |
| Hatari 2.6.1's source, GPL, https://hatari.tuxfamily.org/ | The cycles at which the GLUE looks at the frequency and resolution, how RAM appears when the MMU is told the wrong size, which addresses give a bus error, the blitter's rarer cases |
| Hatari 2.6.1, run | To compare with |
| SingleStepTests' `680x0`, MIT, https://github.com/SingleStepTests/680x0 | The tests of the 68000 |
| Musashi, MIT, https://github.com/kstenerud/Musashi | Random code is run on it and on this, and compared |
| EmuTOS 1.4, GPL, https://emutos.sourceforge.io/ | Used as a ROM. It isn't in the repository |

## Code from elsewhere

`plans.md`, "What is reused", has each part that came from another of the owner's projects. These have parts that others wrote, and are in `NOTICE` :

| | |
| --- | --- |
| `source/shared/systems/display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `source/shared/systems/common/src/font.c` | The debugger's and menu's font, from the Neo6502 firmware, MIT |
| `source/shared/systems/storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| `shared/parts/68000/test/musashi.c` | Only calls Musashi, which is downloaded |
| TinyUSB, ESP-IDF, esp_codec_dev, SDL3 | Downloaded when building |
