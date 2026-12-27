# Sources

**No code was copied from any source in the first table** : they were read for facts, or run to compare with.

| Source | What was taken from it |
| --- | --- |
| The Atom's ROMs, parts disassembled | The keyboard, tapes, disks and printer, and how each is used |
| MAME 0.289 : `atom.cpp` and `discpack.cpp` | The addresses of the chips, and what each pin is for |
| MAME 0.289, run | Timing, compared |
| Klaus Dormann's and SingleStepTests' tests | Tests of the 6502. Downloaded by the tests |

The 8271, 8255 and 6847 are written from what their data sheets say.

What the ROMs are is in `../roms.md`. They are not free to publish, and aren't in the repository. Nor are the programs that it was tried with.

## Code from the owner's other projects

| | From | |
| --- | --- | --- |
| `environment`, `runtime`, `scripts`, `control`, the menu and settings | `bbc-master` | Names changed, and the commands and menu are the Atom's |
| `common`, `display`, `hid`, `keyboard`, `network`, `roms`, `sound`, `storage`, `usb` | `components` | The same as there |
| `via`, and the patterns of `atom_run.c`, `atom_video.c` and `atom_inflate.c` | `bbc-master` | |
| `cpu6502` | `creativision` | |
| `atom_sound.c` | `jupiter-ace` | |
| The 6847's letters | `coco-dragon` | |

`i8255`, `i8271`, `mc6847` and the rest of `atom` are new.

## Code by others

| | |
| --- | --- |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | The font, from the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is MIT** (`LICENSE`), with the parts by others in `NOTICE`.
