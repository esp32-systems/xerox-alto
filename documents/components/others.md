# The others

`common`, `display`, `hid`, `keyboard`, `storage`, `usb` and `control` are those of the other emulators. Each has a header that says what it does. There is no sound, as the machine has none.

`control.c` has the commands that only this machine has, and `source/scripts/machine.py` is their other end.

- What all the emulators share (the display, USB, storage, network and so on) is a submodule, `source/shared`, from https://github.com/esp32-systems/components. Clone with `--recurse-submodules`, or the build fetches it. A part in `source/components` is used before one that is there.
