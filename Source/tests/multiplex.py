"""Verify per-display crops, multiplexing, deltas, fairness and independent clients."""
from frames import *
sys.path.insert(0,str(here.parent))
from screens import DISPLAYS
# Check the radio mapping independently of the crop loop. Verified in both
# 737s with the active/standby VHF frequencies and the two NAV/ILS tunes.
observed={k:b for k,_,_,b,*_ in DISPLAYS}
assert observed['com1']==(1721,731,2045,782)
assert observed['com2']==(1721,623,2045,674)
assert observed['nav1']==(1721,677,2045,728)
assert observed['nav2']==(1721,569,2045,620)
def message(r):
    name='message';data=b''
    while True:
        line=r.readline(9200000)
        assert line,'Closed'
        if line==b'\n':return name,data
        if line.startswith(b'event: '):name=line[7:].strip().decode()
        if line.startswith(b'data: '):data=line[6:].strip()
def receive(r,expected,timeout=6):
    bag={}
    deadline=time.monotonic()+timeout
    while time.monotonic()<deadline and len(bag)<len(expected):
        key,data=message(r)
        if key in ('reset','wait','message','pulse'):continue
        assert key in expected,(key,expected)
        if key not in bag:
            bag[key]=base64.b64decode(data,validate=True)
    assert set(bag)==set(expected),set(expected)-set(bag)
    return bag
def exact(bag,candidate=None,is_lu=False,empty=False):
    if candidate is None:candidate=panel
    result={}
    for key,_,_,bounds,*other in DISPLAYS:
        if key not in bag:continue
        x,y,right,top=other[0] if is_lu and other else bounds
        im=Image.open(io.BytesIO(bag[key]))
        assert im.size==(right-x,top-y) and im.mode=='RGB' and im.format=='PNG'
        target=bytes(3*(right-x)*(top-y)) if empty else candidate.crop((x,2048-top,right,2048-y)).convert('RGB').tobytes()
        assert im.tobytes()==target,(key,im.size)
        result[key]=hashlib.sha256(bag[key]).hexdigest()
    return result
def test():
    title,sig,desc=[C.create_string_buffer(256) for _ in range(3)]
    assert P.XPluginStart(title,sig,desc)==1
    start()
    try:
        assert H.x_gl(int('--hardware' in sys.argv),2048)==1
        assert status()['displays']==len(DISPLAYS)
        for address in ['/feed','/feed?list=','/feed?list=foo','/feed?list=nd,nd','/feed?list=capt,','/feed?x=capt','/feed?list=capt%2cfo','/feed?list=capt&debug=1']:
            assert req(address)[0]==400,address
        assert req('/feed?list=nd',headers={'Origin':'https://example.org'})[0]==403
        assert req('/feed?list=capt,nd',method='POST')[0]==405
        assert req('/feed?list=nd',headers={'Sec-Fetch-Site':'cross-site'})[0]==403
        keys=[s[0] for s in DISPLAYS]
        model('Aircraft/B737-800X/b738_4k.acf')
        upload(True)
        inputs=['capt','nd','upper','lower','cdu','isfd','mcp','efb']
        a=connect('feed?list='+','.join(keys))
        b=connect('feed?list='+','.join(inputs))
        c=connect('feed?list=ndfo,fo,clockfo')
        pump(.55)
        data=status()
        log('Connected',data)
        assert data['requested']==(1<<len(keys))-1 and data['clients']==3
        packets=receive(a,keys)
        hashes=exact(packets)
        assert all(v==packets[k] for k,v in receive(b,inputs).items())
        assert all(v==packets[k] for k,v in receive(c,['ndfo','fo','clockfo']).items())
        log('Exact RGB for',len(hashes),'sources in one SSE stream, matching two other independent layouts')
        pump(.8)
        assert event(b,'pulse')==b'live'
        model('Aircraft/737NG Series_V2.S1/737_80NG.acf')
        upload(False)
        pump(.57)
        packets=receive(a,keys)
        fo=exact(packets,is_lu=True)
        assert fo['efb']!=hashes['efb']
        log('LevelUp UVs correct, changed EFB geometry, successful live model change')
        receive(b,inputs);receive(c,['ndfo','fo','clockfo'])
        upload(True,True);pump(.44)
        changed=[k for k in keys if Image.open(io.BytesIO(packets[k])).getbbox()]
        dark=receive(a,changed)
        exact({**packets,**dark},is_lu=True,empty=True)
        log('Black instrument faces remain unmodified and already-dark tiles are not retransmitted',len(changed))
        a.close();b.close();pump(.3)
        assert status()['clients']==1
        assert status()['requested']==(1<<1)|(1<<3)|(1<<10)
        c.close();pump(1.08)
        assert status()['clients']==0 and status()['requested']==0 and not H.x_registered()
        upload()
        model('Aircraft/B737-800X/b738.acf')
        (out/'screen-digests.json').write_text(json.dumps(hashes))
        if '--browser' in sys.argv:browser((hashes['capt'],hashes['fo']))
    finally:
        P.XPluginDisable();P.XPluginStop();H.x_close_gl()
    assert H.x_callbacks()==H.x_registered()==H.x_thread()==0
    log('Multiplex suite passed')
if __name__=='__main__':test()
