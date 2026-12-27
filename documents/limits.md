# What it doesn't do

## What it hasn't got

- AtoMMC, Econet, the PAL colour encoder, the BBC BASIC board, teletext, and the SID sound board.
- More than one ROM at `A000`, and RAM there.
- Tapes as sound (`.wav`), and the parts of a `.uef` that only a real tape recorder would notice.
- Disks of 80 tracks have not been tried.

## What differs

- **The tape only moves while the ROM's own tape routines look at it.** A real one goes on turning. A program with a tape loader of its own won't load ; none of those tried has one.
- A `.uef` is always read at 300 baud, whatever it says.
- The 6847's letters are drawn from pictures of them, as there is no copy of its ROM.
- What a line of the picture shows is read at its start. A program that changes the mode in the middle of a line won't look right.
- There is no "snow" when a program writes to the screen as it is being drawn.
- The 6522's shift register, and its second port, go nowhere.
- The 8271 has only what the Atom's DOS uses : sectors of 256 bytes, on one side.
- When a chip is used within an instruction is right to about a cycle.
