# Tapes : `atom_tape.c`

An Atom has one bit in, one out, and nothing that stops the tape. The ROM does the rest by counting.

**A tape is always a `.uef`, in memory.** A `.tap` is made into the blocks that the ROM would have saved. A `.csw` is listened to as the ROM does it, to find its bytes. An item is a byte, a tone or a silence.

**The tape moves only while the ROM's tape routines look at it.**

| `Tapes and disks load` | |
| --- | --- |
| Normal | `TAPLevel()` gives the wave at this moment, and the ROM reads it |
| Fast | The ROM is given each byte when it asks, and the tape goes straight to the next block, if the tone before it is one that the ROM would have accepted. The rest is flat out |

`atom_cpu.c` puts an opcode that stops a 6502 at four places in its copy of the ROM : reading a byte (`FBEE`), saving one (`FC7C`), waiting for a key after `PLAY TAPE` (`FC76`), and listening for the tone before a block (`FB95`). `MEMPeek()` shows what was there before.

**What is saved** goes at the end of the tape, whichever speed it is at.

**Starting a tape** : `TAPCommand()` looks through all its blocks, and works out what to type.

| The first file | |
| --- | --- |
| Loads at `8000`, and starts there | An index. If there is one program after it, that is used instead |
| BASIC | `LOAD` and `RUN` |
| BASIC with its variables, from `2800` | `*LOAD` and `RUN` |
| Anything else, or it starts at `CE86` | `*RUN` |
