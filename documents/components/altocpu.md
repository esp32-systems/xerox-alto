# altocpu : the processor

It knows nothing of the machine. `altocpu_module.h` says what it needs : memory, and functions for what a device's task does.

| | |
| --- | --- |
| `altocpu_decode.c` | Turns each microinstruction into an `ALTOOP`, of 16 bytes, when the ROM is loaded or the RAM is written |
| `altocpu_run.c` | Does them |
| `altocpu_disassemble.c` | Nova instructions and microinstructions, as text |
| `debugger/` | Shows both |

## How it is quick

An Alto does 5.88 million microinstructions a second. The board has about 61 of its own cycles for each.

- **There is no loop.** Each microinstruction ends by jumping to the next one's code.
- **The hundred commonest kinds have their own code**, all in one piece. They are 95 in 100 of what is run. A kind is where the bus comes from, the ALU's function, what F1 and F2 do, and what is loaded. `WHOLES` in `altocpu_run.c` lists them, as they were counted in the Executive, Bravo, Smalltalk-76, Galaxian and the diagnostics.
- **The others have two pieces.** The *front* gets the bus and does the ALU's work, and the *function* does F1 and F2, loads R, and goes on. That is two jumps, and the board seldom guesses the second.
- **`next` is in bytes**, so it is only added to where the bank starts.
- **What a task has of its own is together**, in an `ALTOTASK` : its place, its M and its banks of memory.
- **All of `_Run()` is in the board's internal RAM**, about 21K, and so are the first 64K words of memory and the decoded microcode.
- **Time is a count, and there is one time to stop at.** A device's event, a change of task, and anything put off to the next microinstruction only bring that nearer. So the usual microinstruction has just one comparison.
- **What F1 or F2 does to NEXT** is kept in `modify`, and is ORed into the next one's, as in the hardware.
- **The Nova's dispatches**, IDISP and ACSOURCE, are tables of 1024, by the instruction's first ten bits.

The first version was too slow : on the board it did 5.2 to 5.3MHz of the 5.88, with core 0 always busy, so about 69 of the board's cycles for each. This one was counted on the PC, by running the board's compiled code in a small RISC-V simulator that guesses what jumps and the cache cost :

| Instructions, and cycles, for each | Before | Now |
| --- | --- | --- |
| The Executive | 56.6, 68 | 33.1, 38 |
| Bravo 7.5 | 56.6, 68 | 33.0, 38 |
| Smalltalk-76 | 55.5, 67 | 32.1, 37 |
| Galaxian | 61.5, 74 | 37.3, 45 |

That is everything the machine does, its display and disk too, but not drawing. It was right about the first version. **It is only a guide until this one is measured on the board.**

## Its odd ways

- **`-fno-crossjumping` and `-fno-gcse` matter.** Without them GCC joins all the jumps into one, and it is much slower. `CMakeLists.txt` sets them, for this one file.
- **Nothing else may be put in `_Run()` that calls out** without a look at what it does to the registers.
- **The variables that pass between the two pieces aren't those of the hundred.** If they were, each would have to set them, as GCC thinks that any jump can go to any place.
- `ALTOFindCode()` has to be called before anything is decoded.
