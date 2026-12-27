# The plan

An Acorn Atom, for the Olimex ESP32-P4-PC, Linux and Windows, by `/aux/systems/common/reference.md`.

## Decided

- The licence is MIT. The 6502 is the CreatiVision's, which is the owner's own, and not the one that is partly from xemu.
- Every part that another project here has already tested is used from there.

| Part | From |
| --- | --- |
| The framework, menu, settings, `control.py`, disks and tapes, as patterns | `bbc-master` |
| `cpu6502` and its debugger | `creativision` |
| `via` | `bbc-master` |
| The speaker | `jupiter-ace` |
| 8255, 8271, 6847 | New. The 6847's letters are `coco-dragon`'s |

## The phases

- [x] 1. The framework, copied and renamed
- [x] 2. The machine, to its prompt. *Done when `PRINT 6*7` says 42*
- [x] 3. Tapes and disks. *Done when all the programs there are have been tried*
- [x] 4. Tests, the menu, the debugger, and `control.py`
- [x] 5. The documents
- [ ] 6. The board : its speed, picture, sound, keyboard and card
- [ ] 7. GitHub, if the owner says so, and version 1.0

## Put off till later

| Question | What was done meanwhile |
| --- | --- |
| How much RAM should it have ? | 40K, with the disk pack, as the newer games need it. The menu has 12K and 2K |
| Fast tapes, or real ones ? | Fast, for disks as well |
| Which keys should a joystick be ? | Z X ; . RETURN, as most of the newer games have. Four others are in the menu |
| Tapes as sound (`.wav`) | Left out. The same programs are there as `.uef` |
| AtoMMC, which most Atoms have now | Left out. It would let programs be loaded by name from the card |
| BBC BASIC, and the other ROMs in `ROMS.zip` | Left out |
| The debugger's F3, which shows other memory | It isn't there, as nothing on an Atom is hidden |
