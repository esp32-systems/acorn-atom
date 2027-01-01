# Changes, newest first

## 1st January 2027 : version 1.6

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.5

- **On the SD card, everything but the ROMs is in `/software/acorn-atom`**, which was `/acorn-atom`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/acorn-atom`.
- **The function keys are the computer's own again** : of those that controlled the emulator only Ctrl-F12 (turbo) is left, and the rest is in the menu (Print Screen).
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.4

- **On the SD card, the ROMs go in `/systems/roms/acorn-atom`**, which were in `/acorn-atom/system`. Move yours, or it won't find them.
- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **The menu's lists start in `/acorn-atom`**, if it is there and nothing has been chosen yet, and not at the top of the card.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.3

- **On the SD card, everything is in `/acorn-atom`** : the ROMs in `/acorn-atom/system`, which were in `/roms`. Move yours, or it won't find them.
- **The network code follows a page that has moved on the PC too**, as it does on the board. Nothing here opens pages yet.

## 28th December 2026 : version 1.2

- **The debugger shows memory as separate bytes**, not run together.

## 28th December 2026 : version 1.1

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.

## 1.0

28th December 2026 :

- **The first version.** An Atom with 2K, 12K or 40K, floating point, the disk pack, a ROM at `A000`, a colour board or not, and a printer.
- Tapes (`.uef`, `.csw`, `.tap`) and disks (`.dsk`), which start themselves. Fast, or at the real speed.
- The menu, settings, debugger, turbo, joysticks as keys, and `control.py`.
