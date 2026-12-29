"""Load two unmodified tiles from a local 2048px panel into a WGL texture in
alternate slots. Check CRCs, continuity, readback time and socket throughput."""
from frames import *
import statistics
names=['capt','fo']
tiles=[inv[:2048*4*512],inv[2048*4*512:2048*4*1024]]
tiles=[b''.join(t[n:n+2048] for n in range(0,len(t),8192)) for t in tiles]
expected=[]
for target in (0,1):
    expected.append({hashlib.sha256(panel.crop((15,1544-512*i,511+target,2042-512*i)).convert('RGB').tobytes()).digest() for i in (0,1)})
    assert len(expected[-1])==2
reports=[[],[]];exceptions=[]
stop=threading.Event()
def client(i,r):
    try:
        while not stop.is_set():
            packet=base64.b64decode(event(r),validate=True)
            im=Image.open(io.BytesIO(packet))
            sig=hashlib.sha256(im.tobytes()).digest()
            assert sig in expected[i],('Bad pixels',i,im.size,sig.hex())
            reports[i].append((time.monotonic(),sig,len(packet)))
    except Exception as e:
        if not stop.is_set():exceptions.append(e)
    finally:r.close()
H.x_tile.argtypes=[C.c_void_p,C.c_int]
def test():
    vals=[C.create_string_buffer(256) for _ in range(3)]
    assert P.XPluginStart(*vals)==1
    start()
    try:
        assert H.x_gl(1,2048)==1
        upload(False)
        model('Aircraft/Laminar Research/737NG Series_V2.S1/737_80NG.acf')
        threads=[threading.Thread(target=client,args=(i,connect(names[i]))) for i in (0,1)]
        for t in threads:t.start()
        lat=[];steps=0;t0=time.monotonic();freq=60
        while not exceptions and time.monotonic()-t0<7:
            if steps%4==0:
                for side in (0,1):assert H.x_tile(tiles[(steps//4+side)%2],side)==1
            assert H.x_tick()==1
            t1=time.perf_counter_ns()
            assert H.x_gauge(2,2048,2048)==1
            lat.append((time.perf_counter_ns()-t1)/1e6)
            steps+=1
            time.sleep(max(0,t0+steps/freq-time.monotonic()))
        duration=time.monotonic()-t0
        stop.set()
        for t in threads:t.join(3)
        assert not exceptions,exceptions
        log('Draw callback time (ms, including state validation): mean %.3f p95 %.3f max %.3f'%(statistics.mean(lat),sorted(lat)[int(.95*len(lat))],max(lat)))
        for i,report in enumerate(reports):
            sig=[p[1] for p in report]
            changes=sum(a!=b for a,b in zip(sig[:-1],sig[1:]))
            log(names[i],len(report),'frames',changes,'transitions',round(len(report)/duration,1),'FPS',round(sum(q[2] for q in report)/1024/1024,2),'MiB PNG')
            assert changes>duration*9 and set(sig)==expected[i]
    finally:
        stop.set();P.XPluginDisable();P.XPluginStop();H.x_close_gl()
    assert H.x_thread()==0
if __name__=='__main__':test()
