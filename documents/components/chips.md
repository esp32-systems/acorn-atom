# The chips

| | |
| --- | --- |
| `cpu6502` | The 6502, with its undocumented opcodes and exact cycles. The machine gives it macros for memory, and includes it in `atom_cpu.c` |
| `i8255` | The keyboard's, screen's and speaker's port. Mode 0 only, which is all that the Atom uses |
| `via` | The 6522 : timers, ports, and the printer's strobe |
| `mc6847` | The picture |

**The 6847** is asked for a line at a time. It counts the address and row, and turns up to 32 bytes into 256 pixels, each one of 12 colours. It doesn't know what a display is. A table for each mode is made the first time. `VDGColour()` gives a colour, or the grey that an Atom without its colour board shows.

It is 256 by 192, with a border of 32 and 24, and is shown three times the size.
