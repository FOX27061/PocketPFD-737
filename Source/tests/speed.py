"""60Hz changing cockpit tiles. Decode and compare every frame on two
independent clients. Unlike continuous.py, the content changes every tick."""
from frames import *
import statistics
H.x_tile.argtypes=[C.c_void_p,C.c_int]
def test():
    # Rotate through a set of simulated updates with a different marker each
    # frame so the encoder cannot suppress a legitimate change. Real display
    # data remains unchanged in shipped code.
    import zlib
    tile=b''.join(inv[i:i+2048] for i in range(0,512*8192,8192))
    textures=[];expected=[{},{}]
    for n in range(32):
        m=bytearray(tile)
        for y in range(50,68):
            offset=2048*y+4*64
            m[offset:offset+72]=bytes([n*8,100,240,255])*18
        t=bytes(m)
        textures.append(t)
        sample=Image.frombytes('RGBA',(512,512),t,'raw','RGBA',0,-1)
        for i in (0,1):
            rgb=sample.crop((15,8,511+i,506)).convert('RGB').tobytes()
            expected[i][zlib.crc32(rgb)]=n
    assert len(expected[0])==len(expected[1])==32
    stop=threading.Event()
    errors=[];samples=[[],[]]
    def read(i,r):
        try:
            while not stop.is_set():
                b=base64.b64decode(event(r),validate=True)
                im=Image.open(io.BytesIO(b))
                crc=zlib.crc32(im.tobytes())
                assert crc in expected[i],('Bad frame',i,crc)
                samples[i].append((time.perf_counter(),expected[i][crc],len(b)))
        except Exception as e:
            if not stop.is_set():errors.append(str(e))
        finally:r.close()
    assert P.XPluginStart(*[C.create_string_buffer(256)for _ in range(3)])==1
    start()
    try:
        assert H.x_gl(1,2048)==1
        upload(False)
        model('Aircraft/Laminar Research/737NG Series_V2.S1/737_80NG.acf')
        threads=[threading.Thread(target=read,args=(i,connect(k)),daemon=True)for i,k in enumerate(['capt','fo'])]
        for t in threads:t.start()
        lat=[];n=0;t0=time.perf_counter();dur=8
        while not errors and time.perf_counter()-t0<dur:
            for i in (0,1):assert H.x_tile(textures[(n+i)%32],i)==1
            assert H.x_tick()==1
            t1=time.perf_counter()
            assert H.x_gauge(2,2048,2048)==1
            lat.append((time.perf_counter()-t1)*1000)
            n+=1;time.sleep(max(0,t0+n/60-time.perf_counter()))
        now=time.perf_counter()
        end=status()
        stop.set()
        for t in threads:t.join(1)
        assert not errors,errors
        report=dict(version=end['version'],sourceHz=round(n/(now-t0),2),samples=end.get('samples'),p95ms=round(sorted(lat)[int(.95*n)],3),meanMs=round(statistics.mean(lat),3),maxMs=round(max(lat),3),clients=[])
        for i,s in enumerate(samples):
            assert len(s)>dur*6,(i,len(s))
            dt=sorted([(a[0]-b[0])*1000 for a,b in zip(s[1:],s)])
            report['clients'].append(dict(fps=round(len(s)/(now-t0),2),count=len(s),p95gap=round(dt[int(.95*len(dt))],1),mib=round(sum(e[2]for e in s)/2**20,2)))
        log(json.dumps(report))
        (reports/('speed-'+end['version']+'.json')).write_text(json.dumps(report,indent=2))
    finally:
        stop.set();P.XPluginDisable();P.XPluginStop();H.x_close_gl()
    assert H.x_thread()==0
if __name__=='__main__':test()
