# Changes

## 1st January 2027 : version 1.4

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.3

- **On the SD card, everything but the ROMs is in `/software/xerox-alto`**, which was `/xerox-alto`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/xerox-alto`.
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.2

- **On the SD card, the ROMs go in `/systems/roms/xerox-alto`**, which were in `/roms`. **Everything else is in `/xerox-alto`**, which was `/alto`. Move yours, or it won't find them.
- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.1

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.

## 27th December 2026 : version 1.0

- **The first version** (27th December 2026). An Alto II with its real microcode, one or two disk drives, its whole screen on a display of 1152 x 864, the keyboard and mouse, an Ethernet with one machine on it that knows the time, a menu, a debugger and `control.py`.
- It was too slow on the board, and is much quicker : the commonest microinstructions have their own code, and the display's and the events' parts do less.
- Without a disk, the menu opens and asks for one.
