# The ROMs

They aren't included, as they are copyright and aren't free to publish.

**Put them in `/systems/roms/acorn-atom` on the SD card.** On a PC that is `roms/acorn-atom`, in the directory that the program is in, or `build/roms/acorn-atom` if you built it yourself.

| File | Size | | |
| --- | --- | --- | --- |
| `abasic.ic20` | 8K | Needed | BASIC, and the system |
| `afloat.ic21` | 4K | | Floating point : `FPRINT` and the rest |
| `dosrom.ic15` | 4K | | The disk pack. Without it there are no disks |

A ROM for the socket at `A000` is a file of up to 4K, anywhere on the storage. The menu chooses it, if its name ends in `.rom`, `.bin` or `.ic24`.

## Where to get them

There is no official place to download them. They can be read from the chips of a machine that you own, with an EPROM reader : the names are those that MAME uses, in its `atom` and `atom_discpack`.

`source/scripts/getroms.py` finds them in a zip file or a directory, whatever they are called :

```
python3 source/scripts/getroms.py <zip file or directory>
```

## Their SHA-256s

These are of the files that it was tested with. MAME accepts them as the right ones.

| | |
| --- | --- |
| `abasic.ic20` | `2ad04edcde7c8ec7d1fe00422a9975d6bf08d613d336476f8435570053363fe6` |
| `afloat.ic21` | `391ba8f8734469ed276cc60b8a9932feac13d59dea81b1693058abb0bc5f1a85` |
| `dosrom.ic15` | `7be2584f45b0452a6fc37a74a79f5b3a45d60c93888fba9606ad4a77819b324a` |

Another version of `abasic.ic20` should work, but its tapes would only load at the real speed.
