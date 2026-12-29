# Changes

## Since version 1.2

- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.

## 28th December 2026 : version 1.2

- **On the SD card, everything is in `/xerox-alto`** : the ROMs in `/xerox-alto/system`, which were in `/roms`. It was `/alto` for the rest. Move yours, or it won't find them.

## 28th December 2026 : version 1.1

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.

## 27th December 2026 : version 1.0

- **The first version** (27th December 2026). An Alto II with its real microcode, one or two disk drives, its whole screen on a display of 1152 x 864, the keyboard and mouse, an Ethernet with one machine on it that knows the time, a menu, a debugger and `control.py`.
- It was too slow on the board, and is much quicker : the commonest microinstructions have their own code, and the display's and the events' parts do less.
- Without a disk, the menu opens and asks for one.
