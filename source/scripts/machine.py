#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the Atom in control.py.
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

NAME = "the Atom"
GREETING = "ATOMCONTROL"
ROMS = "acorn-atom"
HAS = "turbo sound network profile regs load type joy"
FRAME_RATE = 3579545 / (262 * 227.5)   # 60.05 frames a second
REGISTERS = ["A","X","Y","S","P","PC"]
FLAGS = ("P","NV-BDIZC")
JOYSTICK = { "up":1,"down":2,"left":4,"right":8,"fire":16 }
PLAYERS = { "1":"1","2":"2" }
DRIVES = { "0":"0","1":"1","tape":"2" }

ALIASES.update({ "break":"resetkey" }) # An old word for it

SIZES = [ "2","12","40" ]                                                       # atom_machine.h's order, in K
SETTINGS = { "ram":SIZES,"disks":[ "off","on" ],"colour":[ "off","on" ],"fast":[ "off","on" ],"stick":None }

@Command("reset [disk | tape]","turn it off and on, perhaps to start the disk in drive 0, or the tape",words = (0,1))
def ResetCommand(link,storage,words,args):
    if any(w not in ("disk","tape") for w in words): raise ControlError("usage : reset [disk | tape]")
    link.Command("RESET","1" if "disk" in words else "2" if "tape" in words else "0")

@Command("resetkey","press BREAK","input")
def ResetkeyCommand(link,storage,words,args):
    link.Command("BREAK")

@Command("set <ram | disks | colour | fast | stick> [<value>]","show or change a setting : ram 2, 12 or 40, stick a number, the others on or off",words = (1,2))
def SetCommand(link,storage,words,args):
    name = words[0].lower()
    if name not in SETTINGS: raise ControlError("it can be " + ", ".join(SETTINGS))
    values = SETTINGS[name]
    if len(words) > 1 and values is not None and words[1].lower() not in values: raise ControlError("it can be " + ", ".join(values))
    new = [] if len(words) < 2 else [ "{0:X}".format(int(words[1]) if values is None else values.index(words[1].lower())) ]
    now = int(link.Command("SETTING",name.upper(),*new),16)
    print(name,now if values is None else values[now])

@Command("socket [<ROM on its storage> | none]","show or change the ROM at A000. It is there after a reset",words = (0,1))
def SocketCommand(link,storage,words,args):
    name = [] if not words else [ ("-" if words[0] == "none" else words[0]).encode().hex() ]
    print(bytes.fromhex(link.Command("ROM",*name).strip()).decode() or "empty")

@Command("chips","the 8255's ports, and some of the 6522's and 8271's registers","memory")
def ChipsCommand(link,storage,words,args):
    d = bytes.fromhex(link.Command("CHIPS"))
    print("8255   port A {0:02X}, port C {1:02X}".format(*d[0:2]))
    print("6522   IFR {0:02X}, IER {1:02X}".format(*d[2:4]))
    print("8271   status {0:02X}, command {1:02X}".format(*d[4:6]))
