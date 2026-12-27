# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   Work an emulated Alto from a test, for run.py
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       It is paused all the time, and run for so many frames, so that what it does is the same each time.
#
# *******************************************************************************************
# *******************************************************************************************

import hashlib,os,socket,subprocess,time

SHIFT = "2"
KEYS = { "esc":"29","ctrl-p":"13","f1":"3A" }

class Machine:
    """One that is running, with this pack in its first drive, and its control link."""
    running = []                                                                # run.py closes what a test leaves
    def __init__(self,program,port,card,*options,pack = None,second = None):
        self.card,self.port = card,port
        self.process = subprocess.Popen([ program,"-storage",card,"-headless","-control",str(port),*options ],stdout = subprocess.DEVNULL,
                                        stderr = subprocess.DEVNULL,stdin = subprocess.DEVNULL)
        Machine.running.append(self)
        end = time.time() + 10
        while True:
            try: self.link = socket.create_connection(("localhost",port),timeout = 30);break
            except OSError:
                if time.time() > end: raise
                time.sleep(0.05)
        self.rest = b""
        self.Do("HELLO");self.Do("PAUSE");self.Do("SPEED","0")
        if pack is not None: self.Do("DISK","0",pack.encode().hex())
        if second is not None: self.Do("DISK","1",second.encode().hex())
        self.Do("RESET")
    def Do(self,*words):
        self.link.sendall((" ".join(words) + "\n").encode())
        while b"\n" not in self.rest:
            more = self.link.recv(65536)
            if not more: raise Exception("It has closed")
            self.rest += more
        line,self.rest = self.rest.split(b"\n",1)
        line = line.decode().strip()
        if not line.startswith("OK"): raise Exception("{0} : {1}".format(" ".join(words)[:60],line))
        return line[2:].strip()
    def Run(self,frames):
        self.Do("RUN","{0:X}".format(frames))
        while self.Do("STATUS").split()[1] != "0": time.sleep(0.005)
    def Type(self,text,then = 10):
        self.Do("TYPE",text.encode("latin-1").hex())
        while self.Do("TYPE") != "0": self.Run(10)
        self.Run(then)
    def Key(self,code,modifiers = "0",frames = 6):
        self.Do("KEYS",modifiers,code);self.Run(frames);self.Do("KEYS","0");self.Run(6)
    def Point(self,x,y,buttons = 0):
        self.Do("POINT","{0:X}".format(x),"{0:X}".format(y),str(buttons));self.Run(20)
    def Click(self,x,y,buttons = 1):                                            # 1 left, 2 right, 4 middle
        for b in (0,buttons,0): self.Point(x,y,b)
    def Settle(self):                                                           # Until the pack has everything
        self.Run(5)
        while int(self.Do("BUSY"),16) & 1: self.Run(2);time.sleep(0.01)
    def Lines(self,top = 0,bottom = 808):                                       # Its picture : for each line, where it changes
        rows = []
        for y in range(top,bottom):
            text = self.Do("LINE","{0:X}".format(y + 28))
            above = y + 27
            while text == "=" and not rows: text = self.Do("LINE","{0:X}".format(above));above -= 1
            rows.append(rows[-1] if text == "=" else text)
        return rows
    def Save(self,name):                                                        # All of it, as a .ppm
        with open(name,"wb") as f:
            f.write(b"P6\n606 808\n255\n")
            for line in self.Lines():
                row = b"".join(bytes.fromhex(line[i + 3:i + 9]) * int(line[i:i + 3],16) for i in range(0,len(line),9))
                f.write(row[273 * 3:879 * 3])
    def Sum(self,top = 0,bottom = 808):                                         # A picture's name, near enough
        return hashlib.sha256("\n".join(self.Lines(top,bottom)).encode()).hexdigest()[:12]
    def Ink(self,top = 0,bottom = 808):                                         # Black dots in the Alto's part
        n = 0
        for line in self.Lines(top,bottom):
            x = 0
            for i in range(0,len(line),9):
                length = int(line[i:i + 3],16)
                if line[i + 3:i + 9] == "000000": n += max(0,min(x + length,879) - max(x,273))
                x += length
        return n
    def Close(self):
        if self in Machine.running: Machine.running.remove(self)
        self.process.terminate();self.process.wait()
