# The tests

All run on the PC. None needs the board. Only the last needs ROMs, so GitHub can run the rest.

| | Against | How long | |
| --- | --- | --- | --- |
| `make -C source/shared/parts/6502-simple/test` | Klaus Dormann's tests, and tests for each opcode | Seconds | The 6502. It downloads them the first time |
| `make -C source/components/i8255/test test` | Worked out | Seconds | Which pins are inputs, and setting bits |
| `make -C source/components/i8271/test test` | Worked out | Seconds | Reading, writing, formatting, what goes wrong, and its times |
| `make -C source/components/mc6847/test test` | Worked out | Seconds | The size of each mode, its pixels and its colours |
| `python3 source/tests/atom/run.py` | The Atom's own ROMs | Half a minute | BASIC, floating point, RAM, tapes in each format, disks, time, sound, the printer and turbo |

Not scripts, but done by hand : starting many programs and looking at the pictures (`../validation.md`).

A run that ends by itself, and leaves a picture to look at :

```
build/atom -headless -speed 0 -frames 420 -type 'PRINT 6*7\n' -screenshot out.ppm
```
