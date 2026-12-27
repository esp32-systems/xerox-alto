# The others

`common`, `display`, `hid`, `keyboard`, `storage`, `usb` and `control` are those of the other emulators. Each has a header that says what it does. There is no sound, as the machine has none.

`control.c` has the commands that only this machine has, and `source/scripts/machine.py` is their other end.
