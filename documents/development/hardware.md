# The real machine

This is from the Atom's own ROMs, disassembled, MAME's source, read for facts, and data sheets. The programs in `../validation.md` work with it as it is here.

| | |
| --- | --- |
| CPU | 6502 at 1MHz |
| Picture | 6847 : 262 lines of 227.5 clocks of 3.579545MHz, so 60.05 frames a second. A frame is 16,651.6 of the CPU's cycles |
| Keyboard, sound, tape, the picture's mode | 8255 |
| Printer, timers | 6522. It was an extra |
| Disks | 8271, in the disk pack, with 3K of RAM and a ROM |

## Memory

| | |
| --- | --- |
| `0000-03FF` | RAM |
| `0A00-0A04` | The 8271 : command and status, parameter and result, reset, and data at `0A04` |
| `2000-27FF`, `3C00-3FFF` | The disk pack's RAM |
| `2800-3BFF` | RAM, for programs (`2900`) |
| `8000-97FF` | RAM, which is the screen. Text is only the first 512 bytes. With no RAM at `2800`, programs are at `8200` |
| `A000` | A socket for a ROM |
| `B000` | The 8255 |
| `B800` | The 6522 |
| `C000` | BASIC |
| `D000` | Floating point |
| `E000` | The disk pack's ROM |
| `F000` | The system |

## The 8255

| | |
| --- | --- |
| A, out | 0-3 the keyboard's row, 4-7 the picture's mode |
| B, in | 0-5 the keys of that row, 6 CTRL, 7 SHIFT. 0 is down |
| C, out | 0 the tape, 1 lets the 2.4kHz tone on to it, 2 the speaker, 3 the picture's other colours |
| C, in | 4 the 2.4kHz tone, 5 the tape, 6 REPT, 7 is 0 for the 32 lines after the picture |

A byte on the screen has its bit 6 on the 6847's pins that choose blocks, and bit 7 on the one that inverts.

BREAK resets the CPU and the chips. The 6522 makes an IRQ, and the 8271 an NMI.

## Tapes

300 baud. A 0 is four waves of 1200Hz, and a 1 is eight of 2400Hz. A byte is a 0, eight bits from the lowest, and a 1.

A block is a tone of two seconds, `****`, the name, CR, a flag, the block's number, its length less one, where to start and where to load, then half a second of tone, the data, and the sum of all of it. In the header, high bytes come first. The flag's bit 7 is set if there are more blocks, 6 if this has data, and 5 if it isn't the first.
