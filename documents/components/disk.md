# Disks

`i8271` is the controller, from Intel's data sheet. It knows nothing of files : it is given functions to read and write a sector.

- Each byte is asked for by an NMI, 64us apart.
- Where the disk has turned to is worked out from the time. `isFast` leaves that out, and the head's movement, but not the time between bytes, as the Atom's DOS has to keep up with those.

`atom_disk.c` has the disks, whole, in memory. A `.dsk` is its sectors in order : 256 bytes, ten to a track. What is written goes to the file a second after the last of it. A file that can't be written to is a protected disk.

`DSKCommand()` picks what to start. The best is a file called `RUNME`, then one that ends in `RUN`, then `LOADER`, then any in BASIC, then the first saved.
