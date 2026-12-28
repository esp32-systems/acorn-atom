# Where it has got to

For whoever picks this up. Read it first, then `plans.md`.

**It works on the PC and on the board, 28th December 2026.** BASIC, floating point, tapes, disks, colour, sound, the menu, the debugger and `control.py`. Its owner has tried it on the board and passed it. It is at https://github.com/esp32-systems/acorn-atom, and version 1.0 is its first release. `../todo.md` has what is left.

- `../validation.md` has what was tried. Programs were mostly started, not played, and nobody has listened to the sound.
- `-load file -headless -speed 0 -frames 4000 -screenshot out.ppm` is how they were looked at. The real tapes of Kees van Oss's games need 14,000 frames, or 40,000. `-type` starts when the program has loaded, so it can press keys in it.
- **Stop the emulator before building it.** While one runs, the new one can't be copied over it, and the message is easy to miss.
- MAME's `atom` runs with these ROMs, and is good to compare with. Its natural keyboard loses letters if they come faster than one in 16 frames, or one in 50 after RETURN.
- The ROMs are in `build/roms/acorn-atom` : `../roms.md`. The programs are in the owner's `~/Downloads/ROMS.zip`.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **Never commit ROMs or games.** They go in `build/` and `disks/`, which git ignores.
