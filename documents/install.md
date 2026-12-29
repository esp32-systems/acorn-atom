# Installing the Acorn Atom emulator

The emulator runs on the Olimex ESP32-P4-PC board, or on a Windows or Linux PC. Either way you need two things: the emulator itself, and the Atom's ROMs. The ROMs are not included, because they are copyright. The file `roms.md` lists them.

## Installing it on the board

You need the file `atom-board.bin`. You copy it to the board over USB with a program called esptool.

1. Go to https://github.com/espressif/esptool/releases and download the file for your computer. Its name includes `windows`, `linux` or `macos`.
2. Unpack it into a folder, and copy `atom-board.bin` into the folder that contains the esptool program.
3. Plug a USB cable into your PC and the board's USB-C socket.
4. Open a terminal in that folder. On Windows, open the folder in Explorer, type `cmd` in the address bar and press Enter.
5. On Windows, type:

   ```
   esptool.exe write-flash 0 atom-board.bin
   ```

   On Linux or a Mac, type:

   ```
   ./esptool write-flash 0 atom-board.bin
   ```

When it has finished, the board restarts and runs the emulator.

If you build it yourself, the file is `source/atom/build/board/p4/firmware.factory.bin`.

### Adding the ROMs

Put the board's SD card in your PC. Create a folder on it called `systems`, inside that one called `roms`, and inside that one called `acorn-atom`. Copy the ROM files into the `acorn-atom` folder, then put the card back in the board and restart it.

If the main ROM is missing, the screen says so. It starts as soon as that is there.

### If it doesn't work

**esptool can't find the board.** Check that the cable is in the USB-C socket, and that it isn't a cable that only charges. If it still fails, tell esptool which port to use, by putting `--port COM3` (or whichever it is) before `write-flash`. On Windows, Device Manager shows this under "Ports".

**Linux says "Permission denied".** Type the command below, then log out and log in again:

```
sudo usermod -aG dialout $USER
```

**The port is busy.** Close any other program that is using the board, such as a serial terminal.

## Installing it on Windows

There is nothing to install: the emulator runs from its own folder.

1. Unpack the Windows download into a folder, such as `C:\atom`. Keep `atom.exe` and `SDL3.dll` together.
2. In that folder, create a folder called `roms`, and inside that a folder called `acorn-atom`.
3. Copy the ROM files into it.
4. Double-click `atom.exe`. The Atom starts in BASIC.

If the window lists ROMs instead, those files are missing or have the wrong names. Check them against `roms.md`.

### Loading a game

Copy your tapes (`.uef`, `.csw` or `.tap`) and disks (`.dsk`) into the same folder as `atom.exe`. Press Print Screen to open the menu, and choose "Load a program, and run it". `usage.md` describes the rest.
