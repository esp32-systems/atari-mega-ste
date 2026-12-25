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
