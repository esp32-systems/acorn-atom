# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Tests the Atom on the PC : BASIC, tapes, disks, the keyboard, sound, and time.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py      It needs build/roms/acorn-atom, and takes about half a minute.
#
#       What is on the screen is read from its memory, or a program leaves what it finds at WHERE.
#
# *******************************************************************************************
# *******************************************************************************************

import gzip,os,shutil,struct,subprocess,sys,tempfile,zlib
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE,"../../..")
PROGRAM = os.path.join(ROOT,"build/atom")
ROMS = os.path.join(ROOT,"build/roms")
EMPTY = b"UEF File!\0\x0A\x00"
WHERE = 0x3A00
SAVED = "10 REM {0}\\n20 ?#3A00=123;?#3A01=45\\n30 END\\n".format("X" * 50)
wrong = 0
everything = tempfile.TemporaryDirectory()                                      # All that is made is in here, and goes at the end

def Storage():
    storage = tempfile.mkdtemp(dir = everything.name)
    shutil.copytree(os.path.join(ROMS,"acorn-atom"),os.path.join(storage,"systems","roms","acorn-atom"))
    return storage

def Run(storage,frames,*options):
    """Run it, and give all of its memory."""
    dump = os.path.join(storage,"dump")
    subprocess.run([PROGRAM,"-storage",storage,"-headless","-speed","0","-frames",str(frames),"-dump",dump,*options],check = True,timeout = 60,
                   stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = dict(os.environ,SDL_AUDIODRIVER = "dummy"))
    return open(dump,"rb").read()

def Text(memory):
    """The screen, a line for each."""
    letters = "".join(chr(c & 63 | (0 if c & 32 else 64)) for c in memory[0x8000:0x8200])
    return [ letters[i:i + 32].rstrip() for i in range(0,512,32) ]

def Says(text,*options,frames = 1500):
    return Text(Run(Storage(),frames,"-type",text,*options))

def Chunks(tape):
    p = 12
    while p < len(tape):
        kind,size = struct.unpack("<HI",tape[p:p + 6])
        yield kind,tape[p + 6:p + 6 + size]
        p += 6 + size

def BASIC():
    lines = Says("PRINT 6*7\\n")
    yield "It starts, and does sums",lines[0] == "ACORN ATOM" and any(l.endswith("42>") for l in lines),lines
    lines = Says("FPRINT PI\\nFPRINT SIN(PI/6)\\n")
    yield "Floating point works","3.14159265>FPRINT SIN(PI/6)" in lines and any("5.00000000E-1" in l for l in lines),lines
    for size,top in ("2",0x8200),("12",0x2900),("40",0x2900):
        m = Run(Storage(),700,"-ram",size)
        yield "With {0}K, programs are at {1:04X}".format(size,top),m[0x12] << 8 == top and Text(m)[0] == "ACORN ATOM",hex(m[0x12] << 8)
    lines = Says("P.$8;?#E1=0\\nP.\\\"aBc!#)\\\"\\n".replace("\\\"",'"'))
    yield "Lower case and shifted keys are typed",any('P."' in l for l in lines),lines

def Tapes():
    storage = Storage()
    file = os.path.join(storage,"t.uef")
    open(file,"wb").write(EMPTY)
    Run(storage,3500,"-tape","/t.uef","-type",SAVED + 'SAVE"TEST"\\n')
    tape = open(file,"rb").read()
    data = b"".join(d for k,d in Chunks(tape) if k == 0x100)
    yield "It saves a file, with its name",data.count(b"****TEST\r") == 1 and b"X" * 50 in data,[ (hex(k),len(d)) for k,d in Chunks(tape) ]
    open(file,"wb").write(EMPTY)
    Run(storage,3500,"-tape","/t.uef","-realtape","-type",SAVED + 'SAVE"TEST"\\n ')
    slow = open(file,"rb").read()
    yield "At its real speed it saves the same",b"".join(d for k,d in Chunks(slow) if k == 0x100) == data,[ (hex(k),len(d)) for k,d in Chunks(slow) ]
    #
    #       The same tape in other ways : zipped, from other chunks, as a .tap, and as waves.
    #
    other = EMPTY + b"\x00\x00\x03\x00\x00\x00Hi\0" + b"\x17\x01\x02\x00\x00\x00" + struct.pack("<H",300)
    waves = []
    for k,d in Chunks(tape):
        if k == 0x100:
            other += b"\x04\x01" + struct.pack("<I",len(d) + 3) + b"\x08N\xFF" + d
            for byte in d:
                for bit in [ 0 ] + [ byte >> i & 1 for i in range(8) ] + [ 1 ]: waves += [ 9 ] * 16 if bit else [ 18 ] * 8
        else: other += struct.pack("<HI",k,len(d)) + d
        if k == 0x110: waves += [ 9 ] * (struct.unpack("<H",d)[0] * 2)
    csw = b"Compressed Square Wave\x1A\x02\x01" + struct.pack("<II",44100,len(waves)) + b"\x02\0\0" + b"\0" * 16 + zlib.compress(bytes(waves))
    old = b"Compressed Square Wave\x1A\x01\x01" + struct.pack("<H",44100) + b"\x01\0\0\0\0" + bytes(waves)
    head = data.index(b"\r") + 1
    program = data[head + 8:-1]
    tap = b"TEST".ljust(16,b"\0") + struct.pack("<HHH",0x2900,0xC2B2,len(program)) + program
    for name,what in ("t.uef",tape),("zipped.uef",gzip.compress(tape)),("other.uef",other),("t.tap",tap),("t.csw",csw),("old.csw",old):
        file = os.path.join(storage,name)
        open(file,"wb").write(what)
        for how in [],[ "-realtape" ]:
            m = Run(storage,3500,"-load",file,*how)
            yield "It loads {0}{1}, and runs it".format(name," at its real speed" if how else ""),m[WHERE:WHERE + 2] == b"\x7B\x2D",Text(m)

def Disks():
    storage = Storage()
    file = os.path.join(storage,"d.dsk")
    empty = bytearray(102400);empty[0x106:0x108] = b"\x01\x90"
    open(file,"wb").write(empty)
    for name,how in ("fast",[]),("at its real speed",[ "-realtape" ]):
        m = Run(storage,2500,"-a","/d.dsk","-type","*DOS\\n" + SAVED + 'SAVE"TEST"\\nNEW\\nLOAD"TEST"\\nRUN\\n*CAT\\n',*how)
        yield "A disk, {0} : it saves, and loads".format(name),m[WHERE:WHERE + 2] == b"\x7B\x2D" and any("TEST" in l and "LOAD" not in l and "SAVE" not in l for l in Text(m)),Text(m)
    d = open(file,"rb").read()
    yield "It is written to the file",d[8:12] == b"TEST" and b"X" * 50 in d,d[8:16]
    m = Run(storage,1500,"-load",file)
    yield "It starts what is on it",m[WHERE:WHERE + 2] == b"\x7B\x2D",Text(m)
    os.chmod(file,0o444)
    if not os.access(file,os.W_OK):
        m = Run(storage,2500,"-a","/d.dsk","-type",'*DOS\\nSAVE"OTHER"\\n')
        yield "One that is read only is protected",any("PROT" in l for l in Text(m)) and open(file,"rb").read() == d,Text(m)

def Time():
    program = [ "10 ?#B80B=0;WAIT;?#B804=#FF;?#B805=#FF","20 F.I=1TO60;WAIT;N.","30 T=?#B804+?#B805*256;!#3A00=T;END" ]
    left = struct.unpack("<H",Run(Storage(),900,"-type","\\n".join(program) + "\\nRUN\\n")[WHERE:WHERE + 2])[0]
    gone,want = 65535 - left,round(60 * 262 * 572 / 9) % 65536
    yield "60 WAITs are 60 frames, by the 6522",abs(gone - want) < 5000,"{0} and {1}".format(gone,want)
    storage = Storage()
    file = os.path.join(storage,"s")
    Run(storage,900,"-samples",file,"-type","PRINT $7\\n")
    s = struct.unpack("<{0}h".format(os.path.getsize(file) // 2),open(file,"rb").read())
    yield "$7 beeps",max(s) - min(s) > 1000,(min(s),max(s)) if s else ""

def Printer():
    storage = Storage()
    Run(storage,1200,"-type","PRINT $2,\\\"HELLO\\\"\\nPRINT $3\\n".replace("\\\"",'"'))
    file = os.path.join(storage,"software/acorn-atom/printer.txt")
    text = open(file).read() if os.path.exists(file) else ""
    yield "What is printed is in a file","HELLO" in text,repr(text)

def Turbo():
    loop = "F.I=1TO20000;N.;!#3A00=I\\n"
    done = [ struct.unpack("<I",Run(Storage(),1000,"-speed","1","-type",loop,*o)[WHERE:WHERE + 4])[0] for o in ([],[ "-turbo" ]) ]
    yield "Turbo is quicker",done[0] != 20001 and done[1] == 20001,done

if not os.path.exists(os.path.join(ROMS,"acorn-atom/abasic.ic20")): print("There are no ROMs, so nothing was checked");sys.exit(0)

with ThreadPoolExecutor(4) as pool:
    for job in [ pool.submit(lambda f: list(f()),f) for f in (BASIC,Tapes,Disks,Time,Printer,Turbo) ]:
        for name,ok,why in job.result():
            wrong += not ok
            print("{0:<60} {1}".format(name,"ok" if ok else "WRONG {0}".format(why)))
print("{0} wrong".format(wrong))
sys.exit(1 if wrong else 0)
