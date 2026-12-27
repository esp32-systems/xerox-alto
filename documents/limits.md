# What it doesn't do

## What it hasn't got

- **A network with anybody else on it.** The Ethernet's controller works, and one other machine answers : it only says what the time is, when `settime` or a program asks. That is the PC's own clock. On the board there is no clock, so nobody answers. Programs that look for a server, such as Invaders and Chess, give up and go on after about half a minute.
- **Starting over the Ethernet**, as there is no server.
- **Sound.** The music disk starts, but music needed hardware that was added to the machine.
- **Printers, the Trident disks, and anything else on the spare connectors.** They read as nothing there.
- **The Alto I**, whose memory and some of whose microcode were different.
- **The keyset**, with five keys for the left hand. It reads as not pressed.
- **Memory parity errors.** There are none, ever.

## What differs

- **"Fast" disks** don't wait for the sector to come round, or for the heads to move. Otherwise the words come as fast as they did. "Real" waits.
- **A word of the picture is now and then late**, and that part of a line is white. The display's microcode is held up by the disk's, as on a real one. It was 2 to 27 words in 2000 frames.
- **In turbo, the time that microcode takes isn't right against the disk and display**, though both still work. A program that counts on it may not.
- **A blank disk** from the menu has nothing on it, not even the numbers of its sectors. Format it on the Alto. That hasn't been tried.
- **On the board, each pack takes 2.6MB of its 32MB of memory**, or 5.2MB.

## Sizes of the screen

- **1152 x 864 shows every dot.** "1280 x 720" is all of it, but smaller, so lines one dot wide are grey. Text can just be read.

## The Alto's own ways

These aren't faults of the emulator :

- "Date and Time Unknown" is until `settime`, or a program, sets it. It is forgotten when it is turned off.
- "This USER.CM has NON-STANDARD parameters!" is what those disks say.
- MadTest's picture is torn while it tests, as it holds up the display.
