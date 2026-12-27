# Sources

| Source | |
| --- | --- |
| *Alto Hardware Manual*, Xerox PARC, at bitsavers.org | Nearly everything in `hardware.md` |
| The microcode itself, and its source, `altoIIcode3.mu`, as it is in ContrAlto | How the tasks use the hardware |
| ContrAlto, versions 1 (commit `9d1cd933382458c38ab19830fcf66efb6d4fc5bf`, AGPL) and 2 (`9180a49d01d756aa6decae5c30a646f60b6beebc`, BSD), by Josh Dersch | Read for facts : the timing where the manual isn't clear, the keyboard's bits, the format of a `.dsk`. **None of its code is used** |
| The same, version 2 | Where the ROMs and packs are fetched from : `../roms.md` |

## Code from the owner's other projects

The framework is `oberon`'s, and the mouse's middle button too. The shared parts are `components`'. `altocpu` and `alto` are new.

## Code by others

| | |
| --- | --- |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | From the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF | Downloaded when building |

**The licence is MIT** (`LICENSE`), with the parts by others in `NOTICE`.
