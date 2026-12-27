# Where it has got to

For whoever picks this up. Read it first, then `plans.md`.

**It works on the PC** : the operating system, Bravo, Smalltalk-76 and Mesa's Chess, from real packs, at real speed. What was seen is in `../validation.md`. **It compiles for the board, and has never been run there.** It isn't on GitHub, and isn't released.

What is next is stage 12 of `plans.md`, which has a list of what to try.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **No ROM, microcode or pack goes in a commit or a release** : `../roms.md`. They are in `build`, which git ignores.
- **ContrAlto is read for facts, and its code is never copied.** Version 1 is AGPL.

## Traps

- `ps` before you copy `build/alto` : if one is still running, the copy fails, and you go on testing the old one.
- `altocpu_run.c` needs its own compiler flags : `../components/altocpu.md`.
- `make compile` needs the repository to have a commit.
- Everything is octal in the debugger and the Alto's documents. `control.py peek` is bytes, in hex.
- Invaders and Chess look for a server for half a minute. They haven't stopped.
- MadTest tears its picture. It isn't a fault.
