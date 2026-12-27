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

- **There is no loop.** Each microinstruction ends by jumping to the next one's code. An `ALTOOP` has two places to go : its *front* gets the bus and does the ALU's work, and its *function* does F1 and F2, loads R, and goes on.
- **The places are 16 bits**, from a label in `_Run()`. `ALTOFindCode()` gets them once.
- **All of `_Run()` is in the board's internal RAM**, about 9.4K, and so are the first 64K words of memory and the decoded microcode.
- **Time is a count, and there is one time to stop at.** A device's event, a change of task, and anything put off to the next microinstruction only bring that nearer. So the usual microinstruction has just one comparison.
- **What F1 or F2 does to NEXT** is kept in `modify`, and is ORed into the next one's, as in the hardware.
- **The Nova's dispatches**, IDISP and ACSOURCE, are tables of 1024, by the instruction's first ten bits.

It takes about 22 to 26 of the board's instructions for each. That was counted in the compiled code. **It hasn't been measured on the board.**

## Its odd ways

- **`-fno-crossjumping` and `-fno-gcse` matter.** Without them GCC joins all the jumps into one, and it is much slower. `CMakeLists.txt` sets them, for this one file.
- **Nothing else may be put in `_Run()` that calls out** without a look at what it does to the registers.
- `ALTOFindCode()` has to be called before anything is decoded.
