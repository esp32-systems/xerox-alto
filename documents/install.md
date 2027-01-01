# Installing the Xerox Alto emulator

The emulator runs on the Olimex ESP32-P4-PC board, or on a Windows or Linux PC. You also need the Alto's microcode and a disk, which aren't part of it, as they are Xerox's. They can be had for non-commercial use.

The downloads are on this project's page on GitHub, under "Releases" : `alto-board.zip`, `alto-linux.tar.gz` and `alto-windows.zip`.

## Getting the microcode and the disks

1. Install Python 3, if your PC hasn't got it.
2. Unpack the download. In a terminal, in its folder, type the line below. (If you have the source, `getroms.py` is in `source/scripts`.)

   ```
   python3 getroms.py -disks card
   ```

   On Windows it is `python getroms.py -disks card`.

That one command fetches everything. It makes a folder called `card`, with `roms` and `disks` in it, for the SD card or the emulator's folder, as below. `roms.md` says what they are, and what their licence allows.

## Installing it on the board

The download for the board contains a file called `alto-board.bin`. You copy this to the board over USB with a program called esptool. There are three ways to do this. If you aren't sure, use the first.

### Using the ready-made esptool

1. Go to https://github.com/espressif/esptool/releases and download the file for your computer. Its name includes `windows`, `linux` or `macos`.
2. Unpack it into a folder, and copy `alto-board.bin` into the folder that contains the esptool program.
3. Plug a USB cable into your PC and the board's USB-C socket.
4. Open a terminal in that folder. On Windows, open the folder in Explorer, type `cmd` in the address bar and press Enter.
5. On Windows, type:

   ```
   esptool.exe write-flash 0 alto-board.bin
   ```

   On Linux or a Mac, type:

   ```
   ./esptool write-flash 0 alto-board.bin
   ```

It takes about ten seconds. When it has finished, the board restarts and runs the emulator.

### Using Python

1. Open a terminal and install esptool by typing:

   ```
   pip install esptool
   ```

   On recent versions of Ubuntu, pip will refuse to do this. Type `sudo apt install pipx`, and then `pipx install esptool`, instead.

2. Plug a USB cable into your PC and the board's USB-C socket.
3. Go to the folder that contains `alto-board.bin`, and type:

   ```
   esptool write-flash 0 alto-board.bin
   ```

### Using a web browser

Espressif, who make the board's processor, have a web page called esptool-js that does the same job, so there is nothing to install. It needs Chrome or Edge on a computer. Firefox and Safari don't work.

1. Plug a USB cable into your PC and the board's USB-C socket.
2. Go to https://espressif.github.io/esptool-js/
3. In the "Program" section, click "Connect". Choose the board from the list that appears, and click "Connect" again.
4. Change the flash address to `0x0`. This is important, as the page suggests a different one.
5. Choose the file `alto-board.bin`, and click "Program".
6. When it says that it has finished, unplug the board and plug it in again.

### Using the launcher

The steps above put this emulator on the board by itself. The launcher is a separate program that keeps up to seven emulators on the board, with a menu to choose one. **If the board has the launcher, don't use esptool for `alto-board.bin`, as it replaces the launcher.** Do this instead :

1. If the board hasn't got the launcher yet, download `loader-board.bin` from https://github.com/esp32-systems/loader/releases/latest and put it on the board with esptool, at address 0. It replaces what is on the board now. The SD card isn't changed.
2. Get to the launcher's menu : hold Shift while the board is switched on, or press Shift-Pause while an emulator runs.
3. Hold Ctrl and press a number from 1 to 7, for the slot to use.
4. Choose **Xerox Alto** in the list, and press Return. If it says GitHub, it is fetched from there, which needs a network cable in the board. Without one, first copy `alto-board.bin` to the folder `/systems/binaries` on the SD card.
5. Press the slot's number to run it. It then starts by itself whenever the board is switched on, until you run another.

What this emulator needs on the SD card is the same either way. To update it, press Tab in the launcher's list : that fetches newer versions, and puts them in their slots. The launcher's own guide is at https://github.com/esp32-systems/loader/blob/main/documents/usage.md

### The SD card

1. Format an SD card as FAT32, as most are when you buy them.
2. Make a folder called `systems` on it, inside that one called `roms`, and inside that one called `xerox-alto`. Copy the files in `card/roms/xerox-alto` there.
3. Make a folder called `xerox-alto` at the top, and copy the files in `card/disks` to it, and call one of them `alto.dsk`. That is the one that it starts with. `nonprog.dsk` is a good one to begin with.
4. Put the card in the board.

You also need a USB keyboard and a USB mouse, and a monitor that can show 1152 x 864. `usage.md` says what to do if yours can't.

### Updating

To install a newer version, copy its `alto-board.bin` to the board in the same way. This doesn't change the SD card, so you keep your disks and settings.

### If it doesn't work

**esptool can't find the board.** Check that the cable is in the USB-C socket, and that it isn't a cable that only charges. If it still fails, tell esptool which port to use. On Windows, Device Manager shows this under "Ports":

```
esptool.exe --port COM3 write-flash 0 alto-board.bin
```

**Linux says "Permission denied".** Type the command below, then log out and log in again:

```
sudo usermod -aG dialout $USER
```

**The port is busy.** Close any other program that is using the board, such as a serial terminal.

## Installing it on Linux

Unpack the Linux download, and copy `roms` and `disks`, from `card`, into its folder. Then type `./alto -disk /disks/nonprog.dsk` there. It was built on Ubuntu 24.04, so it needs that or something newer.

## Installing it on Windows

There is nothing to install: the emulator runs from its own folder.

1. Unpack the Windows download into a folder, such as `C:\alto`. Keep `alto.exe` and `SDL3.dll` together, as the program needs both.
2. Copy `roms` and `disks`, from `card`, into the same folder.
3. Double-click `alto.exe`. It asks for a disk. Press Return, and choose `disks/`, and then `nonprog.dsk`.

Windows may warn you that it doesn't recognise the program, because it isn't signed. Click "More info", then "Run anyway".

## What now?

There is a `>`. Type `?` to see what is on the disk, or `bravo` for the editor. `usage.md` has the rest.
