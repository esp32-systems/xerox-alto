# ROMs and disks

**None of them is part of this**, in the program or its repository. They are Xerox's.

One command, `getroms.py`, fetches them. Then they are copied to the SD card : the ROMs to `/systems/roms/xerox-alto`, and the disks to `/software/xerox-alto`, with the one to start with called `alto.dsk`. On the PC that is `build/roms/xerox-alto`, and disks can be anywhere in the storage directory.

```
python3 source/scripts/getroms.py -disks            to build/roms/xerox-alto and build/disks
python3 source/scripts/getroms.py -disks card       or to another directory
```

`getroms.py` is in each download too, beside the documents. `install.md` says what to copy where.

It fetches them from ContrAlto 2's repository, https://github.com/jdersch/Contralto2, commit `9180a49d01d756aa6decae5c30a646f60b6beebc`, and checks each one's SHA-256 against those below. (The sums were worked out from what was fetched on 27th December 2026, which is what the emulator was tried with.) Without `-disks` it fetches only the ROMs. For the board, `control.py roms` sends them to the card.

## May they be published?

**No, not by us.** The Computer History Museum has permission from the Palo Alto Research Center, and says :

- "With the permission of the Palo Alto Research Center, the Computer History Museum is pleased to make available, **for non-commercial use only**, snapshots of Alto source code, executables, documentation, font files, and other files from 1975 to 1987." (https://computerhistory.org/blog/xerox-alto-source-code/)
- PARC "has authorized the Computer History Museum to provide public viewing of the software, documents, and other files on this web site, and to provide these same files to private individuals and non-profit institutions with the same rights granted to CHM and subject to the same obligations undertaken by CHM." (https://xeroxalto.computerhistory.org/)

So a person may get them, and use them, but not commercially. It doesn't clearly say that somebody else may hand them on, and we haven't found the page with the obligations themselves. This emulator's licence, MIT, allows selling it, so they can't be in it. Everybody fetches their own.

The licence of ContrAlto itself is for its own code, and says nothing of these files.

## The ROMs

`U` and `C` are the chips' places on the real boards. Each file is one chip, with a nibble in the low half of each byte. All 20 are needed.

| Chips | Bytes each | What |
| --- | --- | --- |
| `U52`-`U55`, `U60`-`U65`, `U70`-`U75` | 1024 | The microcode : two banks of 1024 words, each 32 bits. The second is only used with 2K of ROM |
| `C0`-`C3` | 256 | 256 constants of 16 bits |

| | SHA-256 |
| --- | --- |
| `C0` | `b9a3a7a0db67649b9c41f9f4b29e3d91c87f28ab828bce1ad73fa8fe7029302d` |
| `C1` | `a71c0c643b6f23fdee24b57e9f62097e89b595916d6614536c0879c816018b55` |
| `C2` | `63ccfc51c809fc13ca3617da27345c214a35eef8fdaa734869e59651d6c169ee` |
| `C3` | `b9f02ba2b43078b98890213adea47fc0cd583dd37fb1861497c7829c82636a7b` |
| `U52` | `7230f373b234736cddd7056288e71210a12afa848a118b783d770d36ea828887` |
| `U53` | `b9e2e9ddbdbdf44cda379fc140bcf750af09fa31d1de423adf7d6e091332df67` |
| `U54` | `f377946f19e00fe1f1c2a9326affab9dca871c6e0644eedec33f853da0dfc437` |
| `U55` | `beca4e339d37adff2fb0c8182ab18a878993d739a6ab7697382b7f6b5471c1ed` |
| `U60` | `35658fb0c573cfe55176b15ca0070c12042008495de3199ef801ad063839ca7d` |
| `U61` | `f546a2e66bf7eb641612c8743889baaea69acc277391b101b2b716cf7e82ae1d` |
| `U62` | `5cd64339d6a2935d198ff3149635d00db001a30750b49cb8495f8c981623f4f5` |
| `U63` | `972a287d0941f9c7c25280133a5b68189d4e639ae61eb324e0ef549062cf331c` |
| `U64` | `4ae4a6929d2ca8548ffa1509e9e54a2691d49d0944e594acfa491c028dc59b82` |
| `U65` | `da3ec1ea008eadbf3ae68575a4397e067bb0da1331cd7f02e4473593814d219b` |
| `U70` | `d7bd181e1dc0a6a62a36e97b6b30f7879d9a5ddb5786c703f6da75cd6e185205` |
| `U71` | `1173599a35fd1633ffc3c15ea2a2129966d792c2009c2ee5d77a5926236b087a` |
| `U72` | `f5dbbab88e7227c37e401de5a8c8a75083ad11d771708b019b0dc70d9ea79c96` |
| `U73` | `8af1b8483cf7ee62a7abd803dff1f9d836c4a2d96df509958777dba834fb9cb9` |
| `U74` | `5f028346c764ed1d689f73b624d63930e558cf8e3120b7580908d237e7b1948b` |
| `U75` | `7aae579e2c30657369a97e308281b2a3720141ffdab8851ba54fb38a1a5378d7` |

## The disks

A pack is 2,601,648 bytes, for a Diablo 31, or 5,203,296 for a Diablo 44, whose name ends in `.dsk44`. Any that ContrAlto uses will do. These eight are fetched :

| | What | SHA-256 |
| --- | --- | --- |
| `nonprog.dsk` | For those who don't program : the Executive, Bravo 7.5, Draw | `2696bc0da29400430b1c829d8a0f6c3a67c1764380cdca5431a29fc0f97da289` |
| `bravox54.dsk` | BravoX 5.4, a later editor | `084ae38d5651f16cdec19b350f4e6f0ce757917a4de6eb34019226ca49adda61` |
| `games.dsk` | Chess, in Mesa, and many games | `8a69f80ee7c8d1a5fa3365a9cd97b3852e7898cf5b65d8456351fea7b0174cbe` |
| `xmsmall.dsk` | Smalltalk-76 | `1b7d31b72022427052401c55f76e01d0e1fe80e67292ac0c92cab16e7a0c5bbe` |
| `diag.dsk` | Xerox's tests of the machine | `0ef1276f000da811d125e5b6bcc9da2413ed203a90c6fc8adfdc8efcbce5d319` |
| `bcpl.dsk` | The BCPL compiler, and the assembler | `ac753588a2712a72a0ff8bf844f767f17a2110e90636b78951e9b25a2a0e2d4f` |
| `animation.dsk` | Animation. It asks the date | `fbc4742e1e2c61e16337c258bd13082e64d38c8e739e824967a87f688c0437dd` |
| `music.dsk` | Music. It asks the date | `9f0f78b7fd603acf3d97403b14e77056fb522453d502796ea6ea429882b39e08` |

**What you do is written to the file**, so keep a copy of any that you want as it was.
