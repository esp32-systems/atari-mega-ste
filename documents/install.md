# Installing the Atari STE emulator

The emulator runs on the Olimex ESP32-P4-PC board, or on a Windows PC. Either way you need two things: the emulator itself, and a ROM, which is the ST's operating system, TOS. None is included, because Atari's are copyright. There is a free one, EmuTOS, and `roms.md` says which ROMs can be used and what to call them.

## Installing it on the board

The download for the board contains a file called `atariste-board.bin`. You copy this to the board over USB with a program called esptool. There are three ways to do this. If you aren't sure, use the first.

### Using the ready-made esptool

1. Go to https://github.com/espressif/esptool/releases and download the file for your computer. Its name includes `windows`, `linux` or `macos`.
2. Unpack it into a folder, and copy `atariste-board.bin` into the folder that contains the esptool program.
3. Plug a USB cable into your PC and the board's USB-C socket.
4. Open a terminal in that folder. On Windows, open the folder in Explorer, type `cmd` in the address bar and press Enter.
5. On Windows, type:

   ```
   esptool.exe write-flash 0 atariste-board.bin
   ```

   On Linux or a Mac, type:

   ```
   ./esptool write-flash 0 atariste-board.bin
   ```

It takes about ten seconds. When it has finished, the board restarts and runs the emulator.

### Using Python

1. Open a terminal and install esptool by typing:

   ```
   pip install esptool
   ```

   On recent versions of Ubuntu, pip will refuse to do this. Type `sudo apt install pipx`, and then `pipx install esptool`, instead.

2. Plug a USB cable into your PC and the board's USB-C socket.
3. Go to the folder that contains `atariste-board.bin`, and type:

   ```
   esptool write-flash 0 atariste-board.bin
   ```

### Using a web browser

Espressif, who make the board's processor, have a web page called esptool-js that does the same job, so there is nothing to install. It needs Chrome or Edge on a computer. Firefox and Safari don't work.

1. Plug a USB cable into your PC and the board's USB-C socket.
2. Go to https://espressif.github.io/esptool-js/
3. In the "Program" section, click "Connect". Choose the board from the list that appears, and click "Connect" again.
4. Change the flash address to `0x0`. This is important, as the page suggests a different one.
5. Choose the file `atariste-board.bin`, and click "Program".
6. When it says that it has finished, unplug the board and plug it in again.

### Using the launcher

The steps above put this emulator on the board by itself. The launcher is a separate program that keeps up to seven emulators on the board, with a menu to choose one. **If the board has the launcher, don't use esptool for `atariste-board.bin`, as it replaces the launcher.** Do this instead :

1. If the board hasn't got the launcher yet, download `loader-board.bin` from https://github.com/esp32-systems/loader/releases/latest and put it on the board with esptool, at address 0. It replaces what is on the board now. The SD card isn't changed.
2. Get to the launcher's menu : hold Shift while the board is switched on, or press Shift-Pause while an emulator runs.
3. Hold Ctrl and press a number from 1 to 7, for the slot to use.
4. Choose **Atari STE** in the list, and press Return. If it says GitHub, it is fetched from there, which needs a network cable in the board. Without one, first copy `atariste-board.bin` to the folder `/systems/binaries` on the SD card.
5. Press the slot's number to run it. It then starts by itself whenever the board is switched on, until you run another.

What this emulator needs on the SD card is the same either way. To update it, press Tab in the launcher's list : that fetches newer versions, and puts them in their slots. The launcher's own guide is at https://github.com/esp32-systems/loader/blob/main/documents/usage.md

### Adding a ROM

Put the board's SD card in your PC. Create a folder on it called `systems`, inside that one called `roms`, and inside that one called `atari-mega-ste`. Copy your ROM into the `atari-mega-ste` folder, with its name from `roms.md`, then put the card back in the board and restart it.

If there is no ROM that it can use, the screen says so.

### Updating

To install a newer version, copy its `atariste-board.bin` to the board in the same way. This doesn't change the SD card, so you keep your ROM, disks and settings.

### If it doesn't work

**esptool can't find the board.** Check that the cable is in the USB-C socket, and that it isn't a cable that only charges. If it still fails, tell esptool which port to use. On Windows, Device Manager shows this under "Ports":

```
esptool.exe --port COM3 write-flash 0 atariste-board.bin
```

**Linux says "Permission denied".** Type the command below, then log out and log in again:

```
sudo usermod -aG dialout $USER
```

**The port is busy.** Close any other program that is using the board, such as a serial terminal.

## Installing it on Windows

There is nothing to install: the emulator runs from its own folder.

1. Unpack the Windows download into a folder, such as `C:\atariste`. Keep `atariste.exe` and `SDL3.dll` together, as the program needs both.
2. In that folder, create a folder called `roms`, and inside that a folder called `atari-mega-ste`.
3. Copy your ROM into it. With EmuTOS, you should now have:

   ```
   C:\atariste\atariste.exe
   C:\atariste\SDL3.dll
   C:\atariste\roms\atariste\etos256uk.img
   ```

4. Double-click `atariste.exe`. The ST's desktop appears in a few seconds.

Windows may warn you that it doesn't recognise the program, because it isn't signed. Click "More info", then "Run anyway".

If the window asks for a ROM instead, the file is missing or has the wrong name. Check it against `roms.md`. It starts by itself once it is there.

### Using disks

Copy your disk images (`.st` or `.msa`) into the same folder as `atariste.exe`. Press Ctrl-F11 to open the menu, and choose a disk for drive A. "Hard disk C:" can be an image or a folder.

You can also choose one when you start the emulator. Open a terminal in the folder and type:

```
atariste.exe -a /game.st
```

`usage.md` describes the menu, the keys and the other options.
