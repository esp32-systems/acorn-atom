# What was tried

27th and 28th December 2026. On the board, its owner tried it, with tapes and disks, and passed it. Tapes were made to load faster after that, which was tried on the PC only.

What is below was on the PC, and was mostly looking at pictures, after pressing a few keys. Nobody listened, and no game was played to its end.

## 86 programs

All the tapes and disks in a collection of 86 files (48 `.uef`, 14 `.tap`, 10 `.csw`, 14 `.dsk`) were started with `-load`, which types what the menu does. Its `.wav` files weren't tried.

**85 load and start.** These are the ones to know about :

| | |
| --- | --- |
| Adventure (Program Power) | **Doesn't work.** Its file has only half of the game, twice. The text that it prints isn't there |
| Games Pack 1 | **Breakout doesn't load** : a block is damaged in the file, and the ROM says `SUM`. Asteroids and Sub Hunt are whole |
| Peeko-Computer | The index is damaged in the file. The program isn't, and runs |
| 747 | The end of its last block is damaged in the file, but only Xs are there. The ROM says `SUM`, and it runs |
| The Africa Diamond | Its first line has a number that makes `RUN` stop. The emulator puts that right as it starts it |
| Adventures (Acornsoft) | Type `*LOAD"ADVENT"`, then `*RUN"HOUSE"`, or one of the others |
| Games Pack 10 | Type `?18=#82`, then `*RUN"SKI-RUN"`, or one of the others |
| AtomStore | It starts, and asks for a tape of data, which there isn't |

These showed a game going on, or a question of theirs being answered :

Atomic Chuckie Egg, Jet Set Willy II, Galaforce, Galaxian, Centipede, Cylon Attack, Early Warning, The Protector, Death Satellite, Zodiac, Pinball, Business Game, Jungle Journey, Peeko-Computer, UFO Bomber, and from the packs Star Trek, Lunar Lander, Robots, Babies, House, Moon, Breakout and Ski-Run.

The rest showed their titles or instructions : Joe Blade, Jet Set Willy, Egghead in Space, F14 Tomcat, Hard Hat Harry, Hyper Viper, Jet Set Miner, Manic Miner, Repton, Swarm, Defender (its instructions, not the game), and others. From the packs, only the programs named here were loaded, but the checksum of every block on all 48 `.uef` tapes was looked at. Those above are the only bad ones.

Where the same game is on a tape in several formats, and on a disk, they look the same.

## Against MAME 0.289

| | |
| --- | --- |
| The time of a loop of 30 in BASIC, by the 6522 | 18,898 cycles here, 18,897 in MAME |
| `FPRINT PI,LOG 7` | The same |

## The tests

`development/tests.md` has them, and all pass. They save and load tapes and disks, fast and at the real speed.

## The menu and the rest

By `control.py`, in the PC version : the menu, starting a tape and a disk from it, the settings file, a ROM at `A000` appearing (it was not run), BREAK, the debugger's display and stepping, starting with no ROMs and sending them, turbo, and the picture without the colour board. The Windows version was built, and shows its help in Wine. Nothing else was tried in it.

