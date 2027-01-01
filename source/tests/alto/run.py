# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   The tests
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py [micro] [-show [directory]]
#
#       The first part needs only a C compiler. The second, which "micro" leaves out, needs build/alto, its ROMs, and the disk
#       packs that getroms.py -disks puts in build/disks. Without them it isn't done, and says so. -show prints each picture's
#       sum, and saves them in the directory, for when one has changed and is right : its sum goes in sums.txt.
#
# *******************************************************************************************
# *******************************************************************************************

import concurrent.futures,glob,os,shutil,signal,subprocess,sys,tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE,"../..")
BUILD = os.path.join(SOURCE,"../build")
PROGRAM = os.path.join(BUILD,"alto")
DISKS = os.path.join(BUILD,"disks")
sys.path.insert(0,HERE)
from machine import Machine,KEYS

PICTURES = sys.argv[sys.argv.index("-show") + 1] if "-show" in sys.argv[:-1] else None
wrong = 0
def Check(name,ok,why = ""):
    global wrong
    wrong += not ok
    print("{0:<76} {1} {2}".format(name,"ok" if ok else "WRONG","" if ok and "-show" not in sys.argv else why),flush = True)
def Same(m,name,which,top = 0,bottom = 808):
    """Part of the picture is what it was when somebody looked at it."""
    got = m.Sum(top,bottom)
    if PICTURES: m.Save(os.path.join(PICTURES,which + "-" + str(m.port) + ".ppm"))
    Check(name,got == SUMS.get(which),which + " : " + got)

# *******************************************************************************************
#
#                                   Part 1 : the processor
#
# *******************************************************************************************

def PartOne(work):
    r = subprocess.run([ "gcc","-O2","-Wall","-Wno-unused-function","-DRUNTIME","-fno-crossjumping","-fno-gcse","-fno-reorder-blocks-and-partition" ] +
                       [ "-I" + os.path.join(SOURCE,d) for d in ("components/altocpu/include","shared/systems/common/include","shared/runtime/include") ] +
                       [ os.path.join(HERE,"micro.c") ] + glob.glob(os.path.join(SOURCE,"components/altocpu/src/*.c")) + [ "-o",os.path.join(work,"micro") ])
    if r.returncode != 0: sys.exit("The processor's test can't be compiled")
    r = subprocess.run([ os.path.join(work,"micro") ],stdout = subprocess.PIPE,universal_newlines = True)
    Check("A million microinstructions, against a plain model",r.returncode == 0,r.stdout)

# *******************************************************************************************
#
#                       Part 2 : the machine, with Xerox's own programs
#
# *******************************************************************************************

class Card:
    """A new storage, with a copy of these packs."""
    def __init__(self,work,port,*packs):
        self.port,self.name = port,os.path.join(work,str(port))
        os.makedirs(os.path.join(self.name,"software/xerox-alto"))
        for p in packs: shutil.copy(os.path.join(DISKS,p + ".dsk"),os.path.join(self.name,"software/xerox-alto"))
        self.first = "/software/xerox-alto/" + packs[0] + ".dsk" if packs else None
    def Machine(self,*options,**more): return Machine(PROGRAM,self.port,self.name,*options,pack = more.pop("pack",self.first),**more)

def Text(path):                                                                 # A pack's data, with the bytes as the Alto has them
    with open(path,"rb") as f: d = bytearray(f.read())
    d[0::2],d[1::2] = d[1::2],d[0::2]
    return bytes(d)

def Starts(work,port):
    for n,pack in enumerate(("nonprog","bravox54","games","xmsmall","diag","bcpl")):
        m = Card(work,port + n,pack).Machine()
        m.Run(700)
        Same(m,"The operating system starts : " + pack,"start-" + pack,90,130)
        m.Close()

def Ways(work,port):
    card = Card(work,port,"nonprog")
    m = card.Machine();m.Run(700);usual = m.Sum(90,340)
    m.Do("BUTTON");m.Run(700);Check("The reset button starts it again",m.Sum(90,340) == usual)
    for which in (0,1):
        m.Do("SET","CONTROL",str(which));m.Do("RESET");m.Run(700)
        Check("The other sizes of microcode memory : {0}".format(which),m.Sum(90,340) == usual)
    m.Do("SET","CONTROL","2");m.Do("SET","FAST","0");m.Do("RESET");m.Run(1500)
    Check("With the disk as slow as it was",m.Sum(90,340) == usual)
    m.Do("TURBO","1");m.Do("RESET");m.Run(1500);Check("and the processor as fast as it can be",m.Sum(90,340) == usual)
    m.Close()

def Bravo(work,port):
    card = Card(work,port,"nonprog")
    m = card.Machine();m.Run(700)
    m.Type("bravo\n",500);m.Type("iThe quick brown fox, 1973 : (a+b)*c = \"Jumps!\"\nA second line.",30);m.Key(KEYS["esc"],frames = 6);m.Run(60)
    m.Type("p",30);m.Type("check.txt");m.Key(KEYS["esc"]);m.Run(300)
    m.Type("q",30);m.Type("\n",400);m.Settle()
    data = Text(os.path.join(card.name,"software/xerox-alto/nonprog.dsk"))
    Check("Bravo : what was typed and stored is on the pack",b"The quick brown fox, 1973 : (a+b)*c = \"Jumps!\"\rA second line." in data)
    m.Do("RESET");m.Run(700);m.Type("type check.txt\n",200)
    Same(m,"and it is there after it was turned off","type",200,340)
    m.Close()

#
#       Its errors are lines between "ether packets" and the rubbish below, and they stay there. In turbo, as the display has no
#       time in some of its tests, and is torn. (As the real one's would be.) So it is looked at until it isn't : with an error
#       it never is the same.
#
def MadTest(work,port,control):
    m = Card(work,port,"diag").Machine("-turbo","-control-memory",str(control))
    m.Run(700);m.Type("madtest\n",5000)
    for i in range(20):
        if m.Sum(100,290) == SUMS.get("mad"): break
        m.Run(130)
    Same(m,"MadTest, Xerox's test of the processor, finds nothing wrong : {0}".format(control),"mad",100,290)
    m.Close()

def Games(work,port):
    m = Card(work,port,"games").Machine()
    m.Run(700);m.Type("chess\n",3000)
    Same(m,"Chess, in Mesa : the board","chess",270,740)
    m.Do("RESET");m.Run(700);m.Type("bootfrom galaxian.boot\n",600)
    Check("Galaxian",m.Ink() > 400000,str(m.Ink()))
    m.Do("RESET");m.Run(700);m.Type("invaders\n",3000)
    Check("Invaders, once it has given up the network",m.Ink(60,620) > 150000,str(m.Ink(60,620)))
    m.Close()

def Smalltalk(work,port):
    m = Card(work,port,"xmsmall").Machine()
    m.Run(700);m.Type("resume xmsmall.boot\n",1500)
    Same(m,"Smalltalk-76, with 256K of memory","smalltalk")
    m.Close()

def Mouse(work,port):
    m = Card(work,port,"diag").Machine()
    m.Run(700);m.Type("keytest\n",300)
    first = m.Lines()
    for name,button in ("left",1),("middle",4),("right",2):
        m.Point(100,700,0);still = m.Sum(690,725);m.Point(100,700,button)
        Check("The mouse's button is seen : " + name,m.Sum(690,725) != still)
    m.Point(300,650,0);x,y,_,_ = [ int(w,16) for w in m.Do("WHERE").split() ]
    Check("and where it is",(x,y) == (300,650),str((x,y)))
    m.Point(100,700,0);still = m.Sum(690,725);m.Do("KEYS","2");m.Do("POINT","64","2BC","1");m.Run(6);shift = m.Sum(690,725)
    m.Do("KEYS","0");m.Point(100,700,0);m.Point(100,700,4);middle = m.Sum(690,725)
    Check("Shift and the left one is the middle one",shift == middle != still)
    m.Close()

def Drives(work,port):
    card = Card(work,port,"nonprog","games")
    m = card.Machine(second = "/software/xerox-alto/games.dsk");m.Run(700)
    Check("Both drives have a pack",m.Do("DISK","1") == b"/software/xerox-alto/games.dsk".hex().upper() or bytes.fromhex(m.Do("DISK","1")) == b"/software/xerox-alto/games.dsk")
    m.Do("DISK","1","-".encode().hex());Check("and it can be taken out",m.Do("DISK","1") == "")
    m.Close()

def Batch(work,port):
    card = Card(work,port,"nonprog")
    shots = []
    for n in range(2):
        shot = os.path.join(card.name,"shot%d" % n)
        r = subprocess.run([ PROGRAM,"-storage",card.name,"-headless","-speed","0","-frames","700","-disk",card.first,"-screenshot",shot ],stdout = subprocess.DEVNULL)
        shots.append(open(shot,"rb").read() if r.returncode == 0 else n)
    Check("A run with nobody there ends by itself, twice with the same picture",shots[0] == shots[1])

SUMS = {}
with open(os.path.join(HERE,"sums.txt")) as f:
    for line in f:
        if ":" in line and not line.startswith("#"): SUMS[line.split(":")[0].strip()] = line.split(":")[1].strip()

signal.signal(signal.SIGTERM,lambda *a : sys.exit("Stopped"))
work = tempfile.mkdtemp(prefix = "alto")
try:
    PartOne(work)
    if "micro" not in sys.argv:
        if not os.path.exists(PROGRAM): sys.exit("There is no build/alto : make -C source/alto emulator")
        if not os.path.isdir(DISKS) or not os.path.isdir(os.path.join(BUILD,"roms/xerox-alto")): sys.exit("The rest needs source/scripts/getroms.py -disks")
        with concurrent.futures.ThreadPoolExecutor(4) as pool:                  # (A port each)
            jobs = [ pool.submit(f,work,*a) for f,*a in ((MadTest,6600,2),(MadTest,6601,0),(MadTest,6603,1),(Games,6602),(Starts,6610),(Ways,6620),(Bravo,6621),(Smalltalk,6622),
                                                         (Mouse,6623),(Drives,6624),(Batch,6625)) ]
            for j in jobs:
                try: j.result()
                except Exception as e: Check("A test stopped",False,repr(e))
finally:                                                                        # Nothing is left running
    for m in list(Machine.running): m.Close()
    shutil.rmtree(work)
print("Nothing is wrong" if wrong == 0 else "{0} wrong".format(wrong))
sys.exit(wrong != 0)
