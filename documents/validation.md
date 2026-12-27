# What was tried

27th December 2026, and on the PC but for the last part.

## The tests

`python3 source/tests/alto/run.py` : nothing is wrong. `development/tests.md` says what they check.

The processor was compared with a second, plainer one, written separately from the hardware manual : a million microinstructions of rubbish left the same in every register. That found two faults, both put right.

**MadTest**, Xerox's own test of the processor, went round 3 times with no errors, with each size of microcode memory. When one of the ALU's functions was spoilt on purpose, it said so. It also says "1 good ether packet" and 2 bad ones each time round. Its Ethernet test expects somebody to answer, we think.

## Disks and programs

By `control.py`, with pictures looked at.

| | What was seen |
| --- | --- |
| nonprog | Operating system 20 and the Executive. Bravo 7.5 : text typed, stored, and shown by `type` after it was turned off and on. The text was found on the pack. `settime` sets the right date |
| bravox54 | BravoX starts |
| games | Chess, in Mesa, draws its board. Galaxian, Breakout and Invaders start. Astro-roids gets as far as its question |
| xmsmall | Smalltalk-76 draws its windows, using the extended memory |
| diag | MadTest, as above. KEYTEST : each key lights its own box. CRTTEST, DIEX and DMT start |
| bcpl | The Executive, and its list of files. Nothing was compiled |
| animation, music | They ask the date. No further |
| A Diablo 44's pack, from ContrAlto 1 | Starts |

"Starts" is all that was checked : nobody has played them.

## The emulator

- All three sizes of microcode memory. Disks fast and real. Turbo.
- The mouse : each button, and Shift with the left one. The wheel's click is only tried by the same code in Oberon.
- The menu, the list of disks, a new disk, a disk changed, and settings kept.
- The debugger, both views, a breakpoint and steps.
- With no ROMs it lists them, and starts when `control.py roms` has sent them. With no disk it asks for one.
- The Windows version, under Wine : it starts, and its picture is the same as Linux's in every dot.
- It compiles for the board, with no warnings.
- When the processor was made quicker, the new one was compared with the old after every frame : registers, tasks, memory, the picture and the time. Eleven runs of 3000 to 4000 frames, on all eight packs, three with turbo, were the same throughout.

It runs 44 times as fast as an Alto on a Ryzen 2700X.

## On the board

The first version was started on it : it shows the Executive, and says which ROMs are missing when there are none. It ran at 0.9 of real speed. The quicker one hasn't been tried there yet.
