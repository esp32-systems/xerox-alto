#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the Alto in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

from control import *

NAME = "Alto"
GREETING = "ALTOCONTROL"
ROMS = "xerox-alto"
HAS = "start turbo profile regs type mouse menu"
FRAME_RATE = 60
CPU = "The processor"
REGISTERS = [ "AC0","AC1","AC2","AC3","PC","C","IR" ] + [ "R{0:o}".format(n) for n in range(32) ] + [ "T","L","TASK" ]
REGISTER_ROW = [7,8,8,8,8,3]
FLAGS = None
ADDRESS_DIGITS = 6
LOAD_AT = None
TYPING = None                                                                   # It says how many are left
START_DIRECTORY = "/software/xerox-alto"
DRIVES = { "0":"0","1":"1" }

SETTINGS = { "control":"the microcode's memory, when it restarts : 0 is 1K of ROM and 1K of RAM, 1 is 2K and 1K, 2 is 1K and 3K",
             "shown":"0 on a display of 1152 x 864, dot for dot, 1 on 1280 x 720","colours":"0 to 3","fast":"1 if the disks are faster than they were" }
BUTTONS = { "left":1,"right":2,"middle":4 }

def Buttons(words):                                                             # left+middle, or a number
    if not words: return []
    if words[0].isdigit(): return [ words[0] ]
    if any(b not in BUTTONS for b in words[0].split("+")): raise ControlError("The buttons are " + " ".join(BUTTONS))
    return [ "{0:X}".format(sum(BUTTONS[b] for b in words[0].split("+"))) ]

@Command("point [x y] [buttons]","where the pointer is, or put it at a place in the machine's picture, from the top left, and hold buttons : left, middle, right, or left+middle ; 0 is none","input",(0,3))
def PointCommand(link,storage,words,args):
    if words:
        Need(words,2,3,"point <x> <y> [buttons]")
        link.Command("POINT",*[ "{0:X}".format(int(w)) for w in words[:2] ],*Buttons(words[2:]))
    print("{0},{1} of {2} x {3}".format(*[ int(n,16) for n in link.Command("WHERE").split() ]))

@Command("click <x> <y> [button] [button]","press a button there, then the other as well if there are two, and let go","input",(2,4))
def ClickCommand(link,storage,words,args):
    x,y = [ "{0:X}".format(int(w)) for w in words[:2] ]
    link.Command("POINT",x,y,"0")
    time.sleep(0.1)
    names = words[2:] or [ "left" ]
    for n in range(len(names)):
        link.Command("POINT",x,y,*Buttons([ "+".join(names[:n + 1]) ]))
        time.sleep(0.1)
    link.Command("POINT",x,y,"0")
    time.sleep(0.1)

@Command("button","its reset button")
def ButtonCommand(link,storage,words,args):
    link.Command("BUTTON")

@Command("busy","if something is still to be written on the disk","media")
def BusyCommand(link,storage,words,args):
    n = int(link.Command("BUSY"),16)
    print(("Yes" if n & 1 else "No") + (", and something couldn't be written" if n & 2 else ""))

@Command("disk [drive] [name | -]","what is in the drives (0 1), or change it. The machine isn't restarted, though the menu does that : to start from a new disk, reset after it","media",(0,2))
def DiskCommand(link,storage,words,args):
    Disk(link,storage,words,args)

@Command("set <what> [n]","a setting, or change it. " + " ; ".join("{0} : {1}".format(n,w) for n,w in SETTINGS.items()),words = (1,2))
def SetCommand(link,storage,words,args):
    if words[0].lower() not in SETTINGS: raise ControlError("set <" + " ".join(SETTINGS) + "> [n]")
    print(int(link.Command("SET",words[0].upper(),*[ "{0:X}".format(int(w)) for w in words[1:] ]),16))

@Command("bootkeys <address> [ether]","turn it off and on with these keys held : a disk address, in octal, and ether for the network","machine",(1,2))
def BootCommand(link,storage,words,args):
    link.Command("BOOT","{0:X}".format(int(words[0],8)),"1" if words[1:] == [ "ether" ] else "0")
