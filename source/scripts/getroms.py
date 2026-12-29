# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      getroms.py
#       Purpose :   Fetch the Alto's ROMs, and disk packs, from where they are published
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       getroms.py [-disks] [directory]
#
#       The ROMs are what was in 20 chips. They go in build/roms/xerox-alto, where the PC's emulator looks as well as
#       in /systems/roms/xerox-alto on its storage, and "control.py roms" sends them from there to the SD card. With -disks the disk
#       packs are fetched as well, into build/disks. They are Xerox's, and not for selling : see documents/roms.md. What is
#       there already isn't fetched. With a directory they go in it, and not in build.
#
import hashlib,os,sys,urllib.request

SITE = "https://raw.githubusercontent.com/jdersch/Contralto2/9180a49d01d756aa6decae5c30a646f60b6beebc/"
BUILD = os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../build")
ROMS = {                                                                        # SHA-256 of each
    "C0":"b9a3a7a0db67649b9c41f9f4b29e3d91c87f28ab828bce1ad73fa8fe7029302d",
    "C1":"a71c0c643b6f23fdee24b57e9f62097e89b595916d6614536c0879c816018b55",
    "C2":"63ccfc51c809fc13ca3617da27345c214a35eef8fdaa734869e59651d6c169ee",
    "C3":"b9f02ba2b43078b98890213adea47fc0cd583dd37fb1861497c7829c82636a7b",
    "U52":"7230f373b234736cddd7056288e71210a12afa848a118b783d770d36ea828887",
    "U53":"b9e2e9ddbdbdf44cda379fc140bcf750af09fa31d1de423adf7d6e091332df67",
    "U54":"f377946f19e00fe1f1c2a9326affab9dca871c6e0644eedec33f853da0dfc437",
    "U55":"beca4e339d37adff2fb0c8182ab18a878993d739a6ab7697382b7f6b5471c1ed",
    "U60":"35658fb0c573cfe55176b15ca0070c12042008495de3199ef801ad063839ca7d",
    "U61":"f546a2e66bf7eb641612c8743889baaea69acc277391b101b2b716cf7e82ae1d",
    "U62":"5cd64339d6a2935d198ff3149635d00db001a30750b49cb8495f8c981623f4f5",
    "U63":"972a287d0941f9c7c25280133a5b68189d4e639ae61eb324e0ef549062cf331c",
    "U64":"4ae4a6929d2ca8548ffa1509e9e54a2691d49d0944e594acfa491c028dc59b82",
    "U65":"da3ec1ea008eadbf3ae68575a4397e067bb0da1331cd7f02e4473593814d219b",
    "U70":"d7bd181e1dc0a6a62a36e97b6b30f7879d9a5ddb5786c703f6da75cd6e185205",
    "U71":"1173599a35fd1633ffc3c15ea2a2129966d792c2009c2ee5d77a5926236b087a",
    "U72":"f5dbbab88e7227c37e401de5a8c8a75083ad11d771708b019b0dc70d9ea79c96",
    "U73":"8af1b8483cf7ee62a7abd803dff1f9d836c4a2d96df509958777dba834fb9cb9",
    "U74":"5f028346c764ed1d689f73b624d63930e558cf8e3120b7580908d237e7b1948b",
    "U75":"7aae579e2c30657369a97e308281b2a3720141ffdab8851ba54fb38a1a5378d7",
}
DISKS = {
    "nonprog.dsk":"2696bc0da29400430b1c829d8a0f6c3a67c1764380cdca5431a29fc0f97da289",
    "bravox54.dsk":"084ae38d5651f16cdec19b350f4e6f0ce757917a4de6eb34019226ca49adda61",
    "games.dsk":"8a69f80ee7c8d1a5fa3365a9cd97b3852e7898cf5b65d8456351fea7b0174cbe",
    "xmsmall.dsk":"1b7d31b72022427052401c55f76e01d0e1fe80e67292ac0c92cab16e7a0c5bbe",
    "diag.dsk":"0ef1276f000da811d125e5b6bcc9da2413ed203a90c6fc8adfdc8efcbce5d319",
    "bcpl.dsk":"ac753588a2712a72a0ff8bf844f767f17a2110e90636b78951e9b25a2a0e2d4f",
    "animation.dsk":"fbc4742e1e2c61e16337c258bd13082e64d38c8e739e824967a87f688c0437dd",
    "music.dsk":"9f0f78b7fd603acf3d97403b14e77056fb522453d502796ea6ea429882b39e08",
}

def Fetch(place,directory,wanted):
    os.makedirs(directory,exist_ok = True)
    for name,sha in wanted.items():
        target = os.path.join(directory,name)
        if os.path.exists(target): continue                                     # (A pack that has been used is different)
        print("Fetching",name)
        with urllib.request.urlopen(SITE + place + name,timeout = 120) as r: data = r.read()
        if hashlib.sha256(data).hexdigest() != sha: sys.exit(name + " isn't the right one, so it hasn't been kept")
        with open(target,"wb") as f: f.write(data)
    print("They are all in",os.path.normpath(directory))

for w in sys.argv[1:]:
    if w.startswith("-") and w != "-disks": sys.exit("getroms.py [-disks] [directory]     fetches the ROMs, and the disk packs")
words = [ w for w in sys.argv[1:] if w != "-disks" ]
Fetch("ContraltoLib/ROM/AltoII/",os.path.join(words[0] if words else BUILD,"roms/xerox-alto"),ROMS)
if "-disks" in sys.argv: Fetch("Contralto/Disks/",os.path.join(words[0] if words else BUILD,"disks"),DISKS)
