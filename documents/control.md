# control.py

`source/scripts/control.py` controls the emulator from a PC, while it runs. It is the same for all of these emulators. What is only for this one is in `machine.py`, beside it.

- **The board** is controlled through its USB-C port, the one that it is programmed by. It needs pyserial (`pip install pyserial`). `--port` is for a port that isn't /dev/ttyACM0. The board's log is off while it talks.
- **The PC version** has to have been started with `-control`. Then use `-r`, or `--port tcp:localhost:<port>` for another port.

```
python3 source/scripts/control.py <command> ...         the board
python3 source/scripts/control.py -r <command> ...      the PC version
```

`-h` lists the commands. `-t <seconds>` is how long `run` waits, and `-v` shows what is sent.

Numbers are in hex (`$` or `0x` may go before them, `#` for decimal), but counts of frames and seconds are in decimal.

## Files

| Command | What it does |
| --- | --- |
| `ls [dir]` | list the storage (SD card) |
| `get <file> [local]` | copy a file from the storage |
| `put <local> ... [file\|dir/]` | copy a file to the storage, or several into a directory |
| `rm <file> ...` | delete files, or empty directories |
| `mv <old> <new>` | rename a file |
| `mkdir <dir>` | make a directory |
| `roms [local dir]` | put the ROMs in /systems/roms/xerox-alto (from build/roms/xerox-alto) |

## Disks, tapes and cartridges

| Command | What it does |
| --- | --- |
| `busy` | if something is still to be written on the disk |
| `disk [drive] [name \| -]` | what is in the drives (0 1), or change it. The machine isn't restarted, though the menu does that : to start from a new disk, reset after it |
| `eject [drive]` | take a disk out |
| `start <file>` | start a file that is on the storage |

## The machine

| Command | What it does |
| --- | --- |
| `reset` | turn it off and on |
| `pause` | stop it |
| `resume` | and let it go on |
| `run <frames>` | run that many frames (in decimal), then pause |
| `status` | paused or not, and the frame count |
| `speed [n]` | show or set the speed : 1-16 times, 0 flat out |
| `bench [seconds]` | run flat out for a time (default 10) : its speed |
| `cores [seconds] [speed]` | what each core is doing (default : 10 seconds, real speed) |
| `button` | its reset button |
| `set <what> [n]` | a setting, or change it. control : the microcode's memory, when it restarts : 0 is 1K of ROM and 1K of RAM, 1 is 2K and 1K, 2 is 1K and 3K ; shown : 0 on a display of 1152 x 864, dot for dot, 1 on 1280 x 720 ; colours : 0 to 3 ; fast : 1 if the disks are faster than they were |
| `bootkeys <address> [ether]` | turn it off and on with these keys held : a disk address, in octal, and ether for the network |
| `turbo [0 \| 1]` | the CPU faster than the real one |
| `profile [core] [lines]` | where the board's time goes, by function or line, over 2 seconds |

## Memory and registers

| Command | What it does |
| --- | --- |
| `peek <address> [count]` | show memory, as the CPU sees it |
| `poke <address> <byte> ...` | change memory |
| `regs [reg=value ...]` | show the registers, or change them (AC0 AC1 AC2 AC3 PC C IR R0 R1 R2 R3 R4 R5 R6 R7 R10 R11 R12 R13 R14 R15 R16 R17 R20 R21 R22 R23 R24 R25 R26 R27 R30 R31 R32 R33 R34 R35 R36 R37 T L TASK) |

## Keys and joysticks

| Command | What it does |
| --- | --- |
| `key <keys> ...` | press keys, one after another. Those joined with + go together (ctrl+shift+a) ; scroll is the debugger's |
| `point [x y] [buttons]` | where the pointer is, or put it at a place in the machine's picture, from the top left, and hold buttons : left, middle, right, or left+middle ; 0 is none |
| `click <x> <y> [button] [button]` | press a button there, then the other as well if there are two, and let go |
| `type <text>` | type it ; \n is RETURN |
| `mouse <across> <down> [buttons]` | move the mouse, with buttons down (1 left, 2 right, 4 middle) |

## The picture

| Command | What it does |
| --- | --- |
| `shot [local]` | save the display, as a PNG file (default shot.png), or a .ppm |
| `menu` | the emulator's menu, as text |

Old words that still work : `program` (start).

A script can use it too : `import control`, `link = control.Link("tcp:localhost:6565")`, then `control.Run(link,[ "type","hello\n" ])`.
