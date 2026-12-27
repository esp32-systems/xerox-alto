# The hardware

From the *Alto Hardware Manual* (May 1979), and checked with ContrAlto where it isn't clear : `sources.md`. Numbers are octal where they start with 0, as in the manual.

- A cycle is 170ns, and one microinstruction. 5.88 million a second.
- 32 registers R, 8 banks of 32 S, and T, L, M, IR and MAR. All 16 bits.
- 16 tasks, each with its own place in the microcode. The highest that wants to run does, but only changes when the running one says TASK. The change is one microinstruction later.

| Task | |
| --- | --- |
| 0 | The emulator : a Data General Nova, with some additions. It always wants to run |
| 4, 14 | The disk : each sector, and each word |
| 7 | The Ethernet |
| 8 | Refreshing the memory, on each line. It also moves the mouse, and has the clock |
| 9, 10, 11, 12 | The display : words, the cursor, each line, and each field |
| 13 | Parity errors |

## A microinstruction

| Bits | | |
| --- | --- | --- |
| 0-4 | RSELECT | Which R. With BS, which constant |
| 5-8 | ALUF | Of the bus and T |
| 9-11 | BS | What is on the bus |
| 12-15 | F1 | From 010, each task has its own |
| 16-19 | F2 | The same |
| 20, 21 | T and L | Whether to load them. T is from the ALU, for some ALUFs, and otherwise from the bus |
| 22-31 | NEXT | Where to go. What F1 and F2 say is ORed in, a microinstruction late |

**Things on the bus are ANDed.** Nothing at all is all 1s.

## Memory

A read can be used 4 cycles after MAR is loaded, and the second word straight after it. A store is 2 after. It can start again after 5. If a microinstruction is too early the processor waits. The Alto II has two words in a read, `address` and `address XOR 1`.

| Address | |
| --- | --- |
| 0420 | The display's list of blocks. 0 is a blank screen |
| 0421 | The disk's commands |
| 0424-0427 | Where the mouse and cursor are |
| 0430 | The clock |
| 0431-0450 | The cursor's picture |
| 0600-0610 | The Ethernet's commands |
| 0177016, 0177030-0177033 | The mouse's buttons and the printer's port |
| 0177034-0177037 | The keyboard : a bit for each key, and 0 is down |
| 0177740- | The bank registers, one for each task |

## Microcode memory

1K of ROM, and 1K of RAM that programs load. Later there were 2K of ROM, or 3K of RAM, with 8 banks of S. SWMODE changes between them. RDRAM and WRTRAM use the RAM as data.

## The disk

A Diablo 31 : 203 cylinders, 2 heads, 12 sectors, 40ms to go round. A sector has a header of 2 words, a label of 8 and data of 256, each with a checksum that starts from 0521. Records are backwards on the disk. A `.dsk` file has 267 words for each sector, the first of them not used.

The operating system starts from sector 0, or from the address made by the keys that are held down. Backspace held down starts it from the Ethernet.

## The display

875 lines, interlaced, at 30 frames a second. 808 are seen, of 606 dots. Two fields, each 1/60 of a second. The word task fills a FIFO of 16 words. "Low resolution" is each dot twice.

## The Ethernet

3 megabits a second, which is a word each 5.44us, or 32 cycles. Its FIFO is 16 words. A packet has a CRC. A machine's number is 8 bits, set by wires, and is 042 here.
