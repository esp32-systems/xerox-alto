# alto : the machine

| | |
| --- | --- |
| `alto_machine.c` | Starts it, loads the ROMs, and keeps it to real speed |
| `alto_run.c` | A frame at a time, in internal RAM |
| `alto_events.c` | What happens next, and when |
| `alto_memory.c` | Four banks of 64K words. The devices' addresses, from `177000` |
| `alto_disk.c` | The Diablo controller, and its two tasks : sector and word |
| `alto_pack.c` | The packs : read whole, and written back a track at a time by core 1 |
| `alto_display.c` | The four display tasks, their FIFO, and the cursor |
| `alto_video.c` | Its lines, on the display. Core 1 |
| `alto_input.c` | The keyboard, the mouse, and typing by a script |
| `alto_ethernet.c` | The Ethernet's controller |
| `alto_network.c` | The other machine on it, which says what time it is |

## Its ideas

- **Time is in microinstructions**, 170ns each. A device puts in when it next has something to do.
- **Core 0 is the machine, and core 1 the picture and the card.** Lines go from one to the other as they are made. If core 1 is late, a frame isn't drawn, and the machine goes on.
- **Only what has changed on a pack is written**, half a second after the last change. `PCKIsBusy()` says if there is anything left.
- **Fast disks** let a sector that isn't wanted go by at once. The words come as they always did, or the microcode wouldn't keep up.
- **The mouse** has no place of its own : the hardware only says that it moved one step. The microcode keeps the place in memory, at `424`. To go somewhere, `control.py` gives it the steps from there.
- **A key typed by a script** has its Shift down a frame before it, as the operating system looks 60 times a second, and might see them in the wrong order.
