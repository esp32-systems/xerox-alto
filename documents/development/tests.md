# The tests

`python3 source/tests/alto/run.py` needs a C compiler, `build/alto`, and the ROMs and packs that `getroms.py -disks` fetches. It takes about 12 seconds, with four machines at once. `run.py micro` is only the first part, and needs nothing : it is what GitHub runs. It closes whatever it starts, even if it fails.

| | |
| --- | --- |
| The processor | A million microinstructions of rubbish, against `micro.c`, a plain model of one written from the manual |
| MadTest, three times | Xerox's own test, with each size of microcode memory. Any error that it writes on the screen fails |
| Starting | Six packs, the reset button, slow disks, turbo, and the other sizes of microcode memory |
| Bravo | Types, stores, and looks for the text on the pack. Then turns it off and on, and shows the file |
| Chess, Galaxian, Invaders, Smalltalk-76 | They draw what they should |
| The mouse | Each button, Shift with the left one, and where the pointer goes |
| Two drives | A pack in each, and taken out |
| By itself | A run with nobody there ends, and does the same twice |

Pictures are compared by a sum of part of them, in `sums.txt`. **Each was looked at before its sum went in.** `run.py -show <directory>` saves the pictures, and prints the sums, for when one has changed and is right.

The tests were tried with an ALU function spoilt : 8 of them failed.

MadTest's picture is torn during some of its parts, so its test looks again until it isn't.
