# Using it

It is an Acorn Atom. It needs ROMs : see `roms.md`.

## On a PC

```
make -C source/atom emulator
build/atom -load game.uef
```

It needs a C compiler, CMake and SDL3. `build/atom --help` lists the options.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-load <file>` | A tape or disk from the PC, and start it |
| `-a` `-b` `<path>` | A disk on the storage, in drive 0 or 1 |
| `-tape <path>` | A tape on the storage |
| `-rom <path>` | A ROM on the storage, for the socket at `A000` |
| `-ram <n>` | 2, 12 or 40 : K of RAM. It is 40 without this |
| `-mono` | Without the colour board |
| `-realtape` | Tapes and disks at their real speed |
| `-turbo` | The CPU as fast as it will go |
| `-debug` | Start in the debugger |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type it when it has started. `\n` is RETURN |
| `-frames <n>` `-screenshot <file>` `-dump <file>` `-samples <file>` | Run for so long, then save the picture, the memory, or the sound |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Keys

Letters, digits and signs are as they are on the PC's keys. SHIFT and a letter is lower case, which the Atom shows as an inverse capital. The others :

| | |
| --- | --- |
| Escape | ESC |
| F12 | BREAK. The program stays : type `OLD` |
| End | COPY |
| Backspace, Delete | DELETE |
| Caps Lock | LOCK |
| Right Ctrl | REPT |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo, on or off |
| Ctrl-Escape | Restart, as if it was turned off and on |

An Atom has no joystick port, and games are played with keys. A gamepad presses a set of them, and "Joystick" in the menu chooses which. All four buttons fire.

## Tapes and disks

**"Load a program, and run it"** in the menu lists both. It restarts the Atom, and types what is needed.

| | |
| --- | --- |
| `.uef` `.csw` `.tap` | Tapes. Only a `.uef` can be saved to |
| `.dsk` | Disks, of 40 tracks |

- **A tape with several programs** shows its index, if it has one. Then type `LOAD"NAME"` and `RUN`, or `*RUN"NAME"`.
- **On a disk**, it picks the file that is most likely to be the start. If that isn't right, type `*CAT` to see what there is.
- **A tape is started without the disk pack**, as some programs use the memory that it has.
- **A few need their text at `8200`** : type `?18=#82` before loading. Those in Games Pack 10 do.
- **Everything runs flat out while it loads**, unless "Tapes and disks load" is "Normal". Then a tape takes minutes, as it did.

To save, choose a tape, or "(make an empty one here)" in its list, and type `SAVE"NAME"`. It goes at the end of the tape. For a disk, type `*DOS` first.

What is written is saved to the file a few seconds after the last of it.

## The machine

| | |
| --- | --- |
| RAM | 2K, as the cheapest one, 12K, or 40K, which is all that fits |
| Disk pack | It has a ROM and 3K of RAM of its own. `*DOS` starts it |
| ROM at A000 | A ROM of 4K from the storage. Its own instructions say how to start it |
| Picture | With the colour board or not |

The first three change at the next restart.

**The printer** is `/software/acorn-atom/printer.txt` on the storage. CTRL-B (or `PRINT $2`) starts printing, and CTRL-C (`$3`) stops it.

**"CPU"** can be "Turbo" : the processor runs as fast as it will go, but the picture, sound and clocks don't.

What you choose is kept in `atom.cfg`, which on the board is in `/software/acorn-atom` on the SD card.

## The debugger

Scroll Lock stops the Atom, and shows the processor, its program, and memory. F7 runs one instruction, F8 runs a whole subroutine, and F9 stops at the instruction at the top. F5 goes on. A typed number is the program's address, or the memory's with SHIFT. Up and Down move the memory, a screenful at a time. Escape runs too, F1 is BREAK, and F2 goes back to where it is. Tab shows the picture while it is held.

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
