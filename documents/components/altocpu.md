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
- **The hundred commonest kinds have their own code**, all in one piece. They are 97 in 100 of what is run. A kind is where the bus comes from, the ALU's function, what F1 and F2 do, and what is loaded. `WHOLES` in `altocpu_run.c` lists them, as they were counted in the Executive, Bravo, Smalltalk-76, Galaxian and the diagnostics.
- **The others have two pieces.** The *front* gets the bus and does the ALU's work, and the *function* does F1 and F2, loads R, and goes on. That is two jumps, and the board seldom guesses the second.
- **`next` is in bytes**, so it is only added to where the bank starts.
- **What a task has of its own is together**, in an `ALTOTASK` : its place, its M and its banks of memory.
- **All of `_Run()` is in the board's internal RAM**, about 21K, and so are the first 64K words of memory and the decoded microcode.
- **Time is a count, and there is one time to stop at.** A device's event, a change of task, and anything put off to the next microinstruction only bring that nearer. So the usual microinstruction has just one comparison.
- **What F1 or F2 does to NEXT** is kept in `modify`, and is ORed into the next one's, as in the hardware.
- **The Nova's dispatches**, IDISP and ACSOURCE, are tables of 1024, by the instruction's first ten bits.

- **A word for the display has a way of its own**, `DEVWord()`. Where a whole screen is a picture, as in Smalltalk-76, the display's word task is half of what runs.

It took three goes. They are `first`, `quick` and `quick2` here :

| | The board, `first` | The board, `quick` | Counted, `quick` | Counted, `quick2` |
| --- | --- | --- | --- | --- |
| The Executive | 69 cycles | 42 (68.8% of core 0) | 38 | 34 |
| Bravo 7.5 | 68 | 39 (64%) | 42 | 41 |
| Smalltalk-76 | | 62 (99.9%, and too slow) | 57 | 43 |
| Galaxian | | 47 (76%) | 42 | 36 |

Each is the board's cycles for a microinstruction, with all that the machine does, its display and disk too. The counts are from running the board's compiled code on the PC in a small RISC-V simulator, which guesses what jumps and the cache cost. They have been up to a tenth too low. **`quick2` hasn't been measured on the board yet.** By that, Smalltalk-76 should be about 75% of core 0.

**If you count again, look at the picture as well.** The first counts for all but the Executive were wrong : what was typed came before the Executive was ready for it, so each of them was the Executive again. Wait 500 frames before typing.

## Its odd ways

- **`-fno-crossjumping` and `-fno-gcse` matter.** Without them GCC joins all the jumps into one, and it is much slower. `CMakeLists.txt` sets them, for this one file.
- **Nothing else may be put in `_Run()` that calls out** without a look at what it does to the registers.
- **`HIDE()` keeps GCC from seeing that `modify` is always 0** when a microinstruction starts. It would set it again each time.
- **The variables that pass between the two pieces aren't those of the hundred.** If they were, each would have to set them, as GCC thinks that any jump can go to any place.
- `ALTOFindCode()` has to be called before anything is decoded.
