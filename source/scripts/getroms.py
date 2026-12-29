#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      getroms.py
#       Purpose :   Finds the Atom's ROMs in a zip file or a directory, whatever they are called.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 getroms.py <zip file or directory> [directory]
#
#       The second is build/roms/acorn-atom if not given, where the PC's emulator looks as well as in
#       /systems/roms/acorn-atom on its storage. "control.py roms" sends them from there to the SD card. They are
#       known by their SHA-256. Any that aren't there are listed. See documents/roms.md.
#
import hashlib,os,sys,zipfile

TARGET = os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../build/roms/acorn-atom")
MOST = 131072                                                                   # Bigger files aren't looked at
ROMS = {                                                                        # Their SHA-256s
    "2ad04edcde7c8ec7d1fe00422a9975d6bf08d613d336476f8435570053363fe6":"abasic.ic20",
    "391ba8f8734469ed276cc60b8a9932feac13d59dea81b1693058abb0bc5f1a85":"afloat.ic21",
    "7be2584f45b0452a6fc37a74a79f5b3a45d60c93888fba9606ad4a77819b324a":"dosrom.ic15",
}
NEEDED = "abasic.ic20"                                                          # It can do without the others

def Files(source):
    if os.path.isdir(source):
        for directory,_,names in os.walk(source):
            for name in names:
                path = os.path.join(directory,name)
                if os.path.isfile(path) and os.path.getsize(path) <= MOST: yield open(path,"rb").read()
    else:
        with zipfile.ZipFile(source) as z:
            for i in z.infolist():
                if i.file_size <= MOST: yield z.read(i)

if len(sys.argv) < 2: sys.exit("getroms.py <zip file or directory> [directory]")
target = sys.argv[2] if len(sys.argv) > 2 else TARGET
os.makedirs(target,exist_ok = True)
found = set()
for data in Files(sys.argv[1]):
    name = ROMS.get(hashlib.sha256(data).hexdigest())
    if name is None: continue
    with open(os.path.join(target,name),"wb") as f: f.write(data)
    found.add(name)
for name in sorted(set(ROMS.values()) - found): print(name,"isn't there")
print("{0} of {1} ROMs, in {2}".format(len(found),len(ROMS),target))
sys.exit(NEEDED not in found)
