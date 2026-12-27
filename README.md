# Xerox Alto

An emulator of the Xerox Alto, for the Olimex ESP32-P4-PC board and the PC. The Alto was made at Xerox PARC in 1973 : the first computer with a screen of dots, a mouse, windows and a network for each person. It is the Alto II, and it runs the real microcode, so whatever ran on one should run here : its operating system, the Bravo editor, Smalltalk-76, Mesa, and the games.

**Its microcode and disks aren't here.** They are Xerox's, and may be had for non-commercial use : [ROMs and disks](documents/roms.md) has one command, `getroms.py`, that fetches them. Then copy them to the SD card, or to the PC version's folder.

| | |
| --- | --- |
| [Installing it](documents/install.md) | On the board, Linux or Windows |
| [Using it](documents/usage.md) | The keys, the mouse, the menu, and building it |
| [ROMs and disks](documents/roms.md) | What is needed, where it is, and what its licence allows |
| [Enhancements](documents/enhancements.md) | What a real one didn't have |
| [Limits](documents/limits.md) | What it doesn't do |
| [What it was checked with](documents/validation.md) | |
| [To do](documents/todo.md) | |

`documents/components` describes the parts, and `documents/development` how it is worked on.

By Paul Robson and claude.ai. The licence is MIT : see [LICENSE](LICENSE). Parts by others are in [NOTICE](NOTICE).
