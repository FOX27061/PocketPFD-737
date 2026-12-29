# Build the setup application's original, scalable horizon glyph without dependencies.
import struct,math
from pathlib import Path
def icon():
    chunks=[]
    sizes=(16,24,32,48,64,96,128)
    writer=struct.pack
    entries=[writer('<HHH',0,1,len(sizes))]
    offset=6+len(sizes)*16
    def dist(x,y,ax,ay,bx,by):
        u=max(0,min(1,((x-ax)*(bx-ax)+(y-ay)*(by-ay))/((bx-ax)**2+(by-ay)**2)))
        return math.hypot(x-(ax+u*(bx-ax)),y-(ay+u*(by-ay)))
    def color(x,y):
        if math.hypot(max(abs(x)-11,0),max(abs(y)-11,0))>6.5:return (0,0,0,0)
        x=abs(x)
        light=(abs(math.hypot(x,y)-12.6)<1.2 and abs(y)>3.6) or dist(x,y,0,3.1,5,0)<1.35 or dist(x,y,5,0,15,0)<1.35 or dist(x,abs(y),0,11,0,15.2)<1.05
        return (200,226,92,255) if light else (31,23,13,255)
    for side in sizes:
        rgba=bytearray()
        for iy in range(side-1,-1,-1):
            for ix in range(side):
                subs=[color((ix+(i+.5)/3)*36/side-18,(iy+(j+.5)/3)*36/side-18) for i in range(3) for j in range(3)]
                rgba.extend(round(sum(ch)/9) for ch in zip(*subs))
        data=writer('<IiiHHIIiiII',40,side,side*2,1,32,0,len(rgba),0,0,0,0)+rgba+bytes(((side+31)//32)*4*side)
        entries.append(writer('<BBBBHHII',side,side,0,0,1,32,len(data),offset))
        chunks.append(data);offset+=len(data)
    Path(__file__).with_name('pocket.ico').write_bytes(b''.join(entries+chunks))
if __name__=='__main__':icon()
