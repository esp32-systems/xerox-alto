# Plans

What there is to do, in order. Each is ticked as it is done.

## What the owner decided

- The display is 1152 x 864, so that all 808 lines are seen, dot for dot. It works on the owner's monitor.
- The mouse's middle button is as in `oberon` : Shift and the left button, or the wheel, as well as a real one.

## The stages

- [x] 1. The documents about the machine, the framework, and the licence of its software
- [x] 2. The processor : its 16 tasks, ROM, RAM and constants. Compared with a plain model
- [x] 3. The memory, with banks, and time
- [x] 4. The disk, and its packs
- [x] 5. The display, and the cursor
- [x] 6. The keyboard and the mouse : the operating system starts, and Bravo is used
- [x] 7. The menu, the settings, and `control.py`
- [x] 8. The debugger, for Nova code and microcode
- [x] 9. The Ethernet's controller, as some programs won't run without one
- [x] 10. Tests, and the documents
- [x] 11. The Windows version, tried under Wine
- [ ] 12. The board. It starts, and shows the Executive. It is at real speed in the Executive, Bravo and Galaxian. Smalltalk-76 wasn't quite, has been made quicker, and is to be measured again

## To be tried on the board

1. ~~That it starts at all, with no ROMs and with `/alto/alto.dsk`.~~ It does.
2. **The speed.** The log says how busy core 0 is, every few seconds. Try it waiting, in Smalltalk, in Galaxian, and with the disk working. It should be under 100%, at 60 fields a second.
3. The picture, on the monitor : 1152 x 864, steady, with no lines missing.
4. A real mouse : its speed, and the middle button by Shift, by the wheel and by Alt. A real keyboard.
5. A file stored in Bravo, then turned off and on. The LED while it is written.
6. The menu : that it doesn't flash. Another disk. 1280 x 720, and back.
7. Turbo, and how much quicker it is.
8. MadTest, on the diag pack.

## Put off till later

| Question | What was done for now |
| --- | --- |
| May the ROMs and packs be in a release ? | No : `../roms.md`. Each person fetches them |
| A real network, over UDP, or to a server | Nothing. One machine answers with the time |
| The board has no clock, so should the menu ask the date ? | Nobody answers `settime` there |
| The keyset, sound, printers and Trident disks | Left out |
| A program that only measures the processor on the board, `source/tests/speed` | Not written, as the log says how busy it is |
| A new pack that is already formatted | It is blank |
