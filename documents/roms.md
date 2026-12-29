# ROMs

One is needed : a version of TOS, the ST's operating system. None is in the repository, or built in.

## Where they go

**`/systems/roms/atari-mega-ste/` on the SD card**, with the names below. Download or copy them, make the two directories, and put them there.

- If there is none that can be used, the display says so, and it starts by itself once EmuTOS is there.
- They can be sent to a board that is running : `python3 source/scripts/control.py roms`.
- **On the PC** the "SD card" is the `-storage` directory. If they aren't in that, `build/roms/atari-mega-ste/`, beside the program, is looked in.

## The free one : EmuTOS

EmuTOS is a free TOS, under the GPL. This fetches version 1.4 from its own site, checks it, and puts it in `build/roms/atari-mega-ste` :

```
python3 source/scripts/getroms.py
```

## What can be used

Each model uses the first of its list that is there, unless the menu (or `-tos`) says another.

| Model | File | Bytes | What it is | SHA-256 |
| --- | --- | --- | --- | --- |
| STE | `tos162uk.img` | 262144 | TOS 1.62 | `7f8148b382c75aa4877324dac0efa030c213f5e7de07217d3f840abb4c60c8f4` |
| | `tos106uk.img` | 262144 | TOS 1.06 | `03e7860152e81c2fddb961662b145c9786805edce4f5cb9d1da4d3195e5fc62d` |
| | `tos206uk.img` | 262144 | TOS 2.06 | `b776d5ade5ace0d09cb9f13a85ac07f6d492ab69fcac1b56995573f620f74e6c` |
| | `etos256uk.img` | 262144 | EmuTOS 1.4 | `3bfdc561eb193a8f65aa772169aa2aca241015a2bad9388a2fea3326b1b0aeb0` |
| ST | `tos102uk.img` | 196608 | TOS 1.02 | `ee16750d11299b3e5cf747e6f3c8f9f923aa8ee52c57cc1632d98241500b55f5` |
| | `tos104uk.img` | 196608 | TOS 1.04 | Not tried |
| | `tos100uk.img` | 196608 | TOS 1.00 | Not tried |
| | `tos100us.img` | 196608 | TOS 1.00, American | `5003ba9cb0ff1af57163a1a2fbe78e61fa6a8781d9721917778eb1b608828b80` |
| | `etos192uk.img` | 196608 | EmuTOS 1.4 | `2d6f3f6f304c9ba340aff8d47ba72b274ae29b8fbe6214138846dada97edf0f3` |

Atari's own are copyright. They can be read from the chips of your own machine.
