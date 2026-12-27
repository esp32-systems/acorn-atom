# The machine : `components/atom`

| | |
| --- | --- |
| `atom_memory.c` | RAM, ROMs and the memory map |
| `atom_cpu.c` | The 6502, built into that map, and the ROM's tape routines being caught |
| `atom_machine.c` | The chips' addresses, interrupts, reset, and running a frame |
| `atom_run.c` | Frames at the right speed, and pausing |
| `atom_video.c` | Putting the lines on the display. On the board this is on core 1 |
| `atom_sound.c` | The speaker |
| `atom_keyboard.c` | Keys, joysticks, and typing by itself |
| `atom_disk.c` | Disks : `disk.md` |
| `atom_tape.c` | Tapes : `tape.md` |
| `atom_inflate.c` | Files that are compressed |
| `atom_printer.c` | The printer, to a file |

**Memory** is a pointer for each page, to read, to write and to fetch. NULL is a chip. The 8271 is in half a page, and `ATMReadChip()` does the RAM in the other half.

**RAM starts as random bytes.** BASIC's random numbers begin with what is in it, and are all 0 if it is.

**Time** is in cycles of 1MHz, which are microseconds. The 6847 has its own crystal, so a line is 63 5/9 of them. In a line, the CPU is run up to the next time that the 6522 or the 8271 could interrupt.

**Turbo** gives the CPU several of its cycles in each of the machine's. How many is worked out after each frame : up by one at a time, and down at once.

**Typing by itself** goes on only when the ROM looks at the keyboard, which `ATMReadChip()` sees by the program's address. So it waits for whatever is loading. While it starts a program, the real keys are ignored until they are up : the menu's RETURN may still be down.

**Joysticks** are sets of keys, in `layouts[]`.
