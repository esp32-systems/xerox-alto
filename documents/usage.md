# Using it

It is a Xerox Alto II : a microcoded processor, 128K bytes of memory (and 384K more, in banks), a screen of 606 x 808 that stands on its end, one or two disk drives, a keyboard, and a mouse with three buttons. `install.md` is for putting a ready made version on.

## The first time

It needs its microcode ROMs, and a disk pack : `roms.md`. Without the ROMs it lists those that it hasn't got, and starts when they are there. Without a disk in drive 0 the menu opens, for you to choose one.

The usual disk is `/software/xerox-alto/alto.dsk`. Whatever you choose from the menu is used the next time.

## The Executive

When a disk has started there is a `>`. Type the name of a program, and Return. A capital is the same as a small letter.

| | |
| --- | --- |
| `?` | What is on the disk. Space shows more |
| `bravo` | The editor. `bravox` on that disk |
| `type name` | Show a file |
| `delete name` | |
| `copy new ← old` | The arrow is the left cursor key |
| `settime` | Asks the network for the date and time |
| `bootfrom name.boot` | Start one of the programs that don't use the operating system, as many games |
| `resume xmsmall.boot` | Smalltalk-76, on that disk |

Escape finishes a name that you have begun, and `?` after one lists what it could be.

In Bravo : point, and click the left button, to choose a character (the middle one, a word). `i` inserts, and Escape ends that. `g` gets a file, `p` puts it, and `q` and Return leaves.

Some disks ask for the date first. Type it as they say, or just Return.

## The mouse

Programs use all three buttons. They called them red, yellow and blue. Few mice have a good middle one, so there are other ways to do it, each as good :

- **Turn the wheel** a notch, either way : one click of the middle button.
- **Hold Shift, and click the left button.**
- **Alt**, by itself, is the button for as long as you hold it down.
- Push the wheel, if yours does that well.

## The keys

An Alto had an American keyboard, and some keys of its own :

| Alto | Here |
| --- | --- |
| Left arrow, and with Shift an up arrow | `` ` ``, or the left cursor key |
| LF | Insert, or F4 |
| DEL | Delete |
| BS | Backspace |
| The three blank keys | F1, F2 and F3 |
| Lock | Caps Lock |

The emulator has some for itself :

| | |
| --- | --- |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-Escape | Turn it off and on |
| Pause | Its reset button : it starts again from the disk, and the memory stays |
| Ctrl-F12 | Turbo |

## The menu

Arrow keys move and change, and Return chooses. What you choose is kept in `/software/xerox-alto/alto.cfg`. In a list, a letter goes to the next name that starts with it.

- **Restart** and **Reset button** are Ctrl-Escape and Pause.
- **Disk 0** : another pack in the first drive. It restarts, as the operating system would be using the old one. **Disk 1** is put in without that.
- **New disk in drive 1** makes a blank one, `/software/xerox-alto/disk1.dsk` and so on.
- **Disks' speed** : "Fast" doesn't wait for a sector to come round, or for the heads.
- **Display** : 1152 x 864 shows all of the screen, dot for dot. If your monitor can't show that, 1280 x 720 shows all of it, smaller and softer. On the board it starts again to change. If the monitor stays blank, take the card out, and delete `/software/xerox-alto/alto.cfg` on another computer, or put `shown 1` in it, on a line by itself.
- **Colours** : an Alto has only two.
- **Microcode memory** : the sizes there were. 3K of RAM is the last, and what the later programs want. It needs a restart.
- **Processor** : "Turbo" gives it all the time that there is. The screen and clock still go at the right speed.
- **Speed** : "Flat out" makes the clock go quicker as well.

**Before you turn it off**, let the disk finish : what has been written goes to the card half a second after the last of it, and the board's LED flashes while it does.

## The debugger

| | |
| --- | --- |
| Scroll Lock | Stop, and run again |
| F10 | The Nova's instructions, which programs are written in, or the microcode |
| F5, Escape | Run |
| F7, F8 | One instruction, or over a call |
| F9 | A breakpoint at the top line, or none |
| F2 | Back to where it is |
| F1 | Restart |
| 0-7 | The code's address, in octal. With Shift, the memory's |
| Up, Down | The memory, a screenful back or on |
| Tab, held | The picture |

Everything is in octal, as in all of the Alto's documents. Programs in Mesa or Smalltalk aren't Nova code, so only the microcode is of any use for those.

## On a PC

```
make -C source/alto emulator
python3 source/scripts/getroms.py -disks
build/alto -storage build -disk /disks/nonprog.dsk
```

It needs a C compiler, CMake and SDL3. `build/alto --help` lists the options :

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-disk <path>` `-disk1 <path>` | The packs, on the storage |
| `-boot <address>` | Start from this disk address, in octal, as holding keys down did |
| `-control-memory <n>` | 0 is 1K of ROM and 1K of RAM, 1 is 2K and 1K, and 2 is 1K and 3K |
| `-host <n>` | Its number on the Ethernet, in octal |
| `-shown <s>` | `exact`, on a display of 1152 x 864, or `whole`, on 1280 x 720 |
| `-real-disk` | The disks as slow as they were |
| `-turbo` | The processor as fast as there is time for |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type this, 2 seconds after it starts. `\n` is Return |
| `-frames <n>` `-screenshot <file>` `-dump <file>` | Run for so long, then save the picture, or the memory |
| `-storage <dir>` `-headless` | Where the "SD card" is, and no window |
| `-control [port]` | `control.py`, as a TCP port |

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. [control.md](control.md) has all its commands, as `-h` does.

```
control.py roms                          send the ROMs in build/roms, and it starts
control.py disk 0 /software/xerox-alto/games.dsk        put a pack in,
control.py reset                         and start from it
control.py type 'bravo\n'                type this. `_` is the left arrow
control.py click 300 400 middle          a place on the Alto's screen
```

`control.py disk` only changes the pack, as at a real drive. It doesn't restart the machine, though choosing a disk in the menu does : use `reset` after it.

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
