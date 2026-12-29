"""Test the shipping plugin with a locally supplied 2048 px panel image, without launching XP."""
from pathlib import Path
from PIL import Image
import sys,os,io,base64,ctypes as C,http.client,time,socket,json,subprocess,hashlib,threading
here=Path(__file__).resolve().parent
work=here.parents[1]
out=Path(os.environ.get('BUILD_DIR',work/'bin')).resolve()
reports=work/'reports'
reports.mkdir(exist_ok=True)
os.add_dll_directory(str(out))
H=C.CDLL(str(out/'XPLM_64.dll'))
P=C.CDLL(str(out/'PocketPFD.xpl'))
P.XPluginReceiveMessage.argtypes=[C.c_int,C.c_int,C.c_void_p]
P.XPluginReceiveMessage.restype=P.XPluginDisable.restype=P.XPluginStop.restype=None
H.x_model.argtypes=[C.c_char_p]
H.x_upload.argtypes=[C.c_void_p,C.c_int]
H.x_draw.argtypes=[C.c_void_p,C.c_int]
H.x_address.restype=H.x_lines.restype=C.c_char_p
log=lambda *s:print(*s,flush=True)
assert H.x_thread()==0
panel=Image.open(sys.argv[1]).convert('RGBA')
assert panel.size==(2048,2048)
# Native GL RGBA row order for either projection direction. Do not resample or process instrument pixels.
raw=panel.tobytes()
inv=b''.join(raw[i*8192:i*8192+8192] for i in reversed(range(2048)))
blank=bytes(len(raw))
def upload(reverse=False,empty=False):
    assert H.x_upload(blank if empty else inv,reverse)==1
def model(name):
    H.x_model(name.encode('utf8'));P.XPluginReceiveMessage(0,102,None)
    assert H.x_tick()==1
def req(path='/',method='GET',headers=None):
    c=http.client.HTTPConnection('127.0.0.1',port,timeout=3)
    c.request(method,path,headers=headers or {})
    r=c.getresponse();body=r.read();status=r.status;c.close()
    return status,body
def status():
    rc,b=req('/status');assert rc==200
    return json.loads(b)
def connect(which):
    c=http.client.HTTPConnection('127.0.0.1',port,timeout=5)
    c.request('GET','/'+which,headers={'Origin':url.rstrip('/')})
    r=c.getresponse();assert r.status==200 and 'event-stream' in r.headers['Content-Type']
    return r
def event(r,kind='message'):
    start=time.monotonic()
    while time.monotonic()-start<3:
        name='message';data=b''
        while True:
            line=r.readline(5000000);assert line,'Closed'
            if line==b'\n':break
            if line.startswith(b'event: '):name=line[7:].strip().decode()
            if line.startswith(b'data: '):data=line[6:].strip()
        if name==kind and data:return data
    raise RuntimeError('No '+kind)
def check(r,side,black=False):
    data=base64.b64decode(event(r),validate=True)
    im=Image.open(io.BytesIO(data))
    im.load()
    assert im.format=='PNG' and im.mode=='RGB' and im.size==(496+side,498)
    source=panel.crop((15,1544-side*512,511+side,2042-side*512)).convert('RGB').tobytes() if not black else bytes((496+side)*498*3)
    assert im.tobytes()==source,('Pixel mismatch',side,im.getpixel((253,227)),black)
    log('Exact RGB match',('CAPT','FO')[side],len(data),'PNG bytes, SHA256',hashlib.sha256(data).hexdigest()[:14])
    if not black:(reports/('mirror-'+('capt','fo')[side]+'.png')).write_bytes(data)
    return hashlib.sha256(data).hexdigest()
def pump(sec=.2,phase=2,w=2048,h=2048):
    end=time.monotonic()+sec
    while time.monotonic()<end:
        assert H.x_tick()==1
        n=H.x_gauge(phase,w,h) if phase is not None else 0
        assert n>=0,n
        time.sleep(.010)
def start():
    global url,port
    assert P.XPluginEnable()==1
    assert P.XPluginEnable()==1 and H.x_callbacks()==1
    address=H.x_address().decode()
    log('Local link',address)
    port=int(address.rstrip('/').split(':')[-1])
    url='http://127.0.0.1:%d/'%port
def test_qr():
    H.x_menu(1);pump(.15,None);H.x_menu(1)
    b=C.create_string_buffer(512*280*3)
    reference=None
    for face in (0,1,2):
        rc=H.x_draw(b,face)
        assert rc==1,(rc,face)
        if reference is None:reference=bytes(b)
        assert reference==bytes(b),('QR raster changed with cull state',face)
    log('QR matches with CW, CCW and culling disabled')
    im=Image.frombytes('RGB',(512,280),bytes(b),'raw','RGB',0,-1)
    if b'SCAN ON' in H.x_lines():
        sys.path.insert(0,str(work/'tools'))
        import zxingcpp
        qr=zxingcpp.read_barcode(im)
        assert qr
        link,separator,key=qr.text.partition('#k=')
        assert link==H.x_address().decode() and separator and len(key)==32 and all(c in '0123456789abcdef' for c in key)
        assert key.encode() not in H.x_lines() and key.encode() not in (out/'page.html').read_bytes()
        log('QR code decoded, private pairing fragment and plain menu URL OK')
        return key
def basic():
    assert not H.x_registered()
    rc,b=req();assert rc==200 and b==(out/'page.html').read_bytes()
    assert b'<canvas' not in b and b'pfd.js' not in b and b'data:image/png' in b
    assert req('/data.json')[0]==404
    assert req('/','POST')[0]==405
    assert req('/fo',headers={'Origin':'https://example.org'})[0]==403
    assert req('/capt',headers={'Host':'bad.example'})[0]==403
    assert req('/status',headers={'Sec-Fetch-Site':'cross-site'})[0]==403
    log('Read-only endpoints and cross-origin checks OK')
    for name,expected in [('b738.acf',1),('b738_4k.acf',1),('737_60NG.acf',2),('737_70NG.acf',2),('737_80NG.acf',2),('737_90NG.acf',2),('737_9ENG.acf',2),('Baron.acf',0),('Boeing 737-800/b738.acf',0)]:
        model('Aircraft/'+name);assert status()['family']==expected,(name,status())
    a=connect('capt');f=connect('fo')
    pump(.12);assert H.x_registered()==0
    assert event(a,'wait')==b'0'
    model('Aircraft/Laminar Research/737NG Series_V2.S1/737_80NG.acf')
    pump(.16,2,2048,1024);assert status()['state']!=3
    upload(False);pump(.31)
    assert status()['pass']==2,status()
    ac=check(a,0);fo=check(f,1)
    assert ac!=fo
    assert H.x_registered()==1
    model('Aircraft/Laminar Research/B737-800X/b738_4k.acf')
    upload(True);pump(.23,1)
    assert check(a,0)==ac and check(f,1)==fo
    assert status()['pass']==1
    pump(.85,1);assert event(a,'pulse')==b'live'
    upload(True,True);pump(.65,1)
    check(a,0,True);check(f,1,True)
    upload(False);pump(.3)
    check(a,0);check(f,1)
    log('Both Y modes, real cold/dark, unchanged frame pulse and layer selection OK')
    for m in range(6,9):
        H.x_menu(m);pump(.12,(m-5)%3);assert status()['state']!=3
        pump(.20,m-6);assert status()['pass']==m-6
        check(a,0);check(f,1)
    H.x_menu(5);pump(.2)
    check(a,0);check(f,1)
    model('Aircraft/Unrelated plane.acf');pump(.83)
    assert not H.x_registered() and event(a,'wait')==b'0'
    a.close();f.close();pump(.15)
    model('Aircraft/B737-800X/b738.acf')
    assert status()['capt']==status()['fo']==0
    log('Stopped on aircraft switch; manual modes OK')
    # Streaming is bounded and idle callbacks unregister.
    sockets=[connect('capt') for _ in range(8)]
    assert req('/fo')[0]==503
    pump(.19)
    for s in sockets:s.close()
    pump(.99)
    assert H.x_registered()==0 and status()['capt']==0
    log('Eight-reader limit and idle capture suspension OK')
    return ac,fo
def browser(hashes):
    fixture=out/'state-test.txt'
    fixture.write_text('normal')
    proc=subprocess.Popen(['node',str(here/'live.cjs'),url,str(reports),*hashes],cwd=here)
    try:
        end=time.monotonic()+110
        old=''
        while proc.poll() is None and time.monotonic()<end:
            cur=fixture.read_text().strip()
            if cur and cur!=old:
                if cur=='other':model('Aircraft/Other.acf')
                elif cur=='normal':model('Aircraft/B737-800X/b738.acf');upload(False)
                elif cur=='off':H.x_menu(3)
                elif cur=='on':H.x_menu(3)
                old=cur
            pump(.015,None if old in ('delay','off') else 2)
        assert proc.poll()==0,proc.poll()
    finally:
        if proc.poll() is None:proc.terminate();proc.wait(6)
def main():
    name,sig,desc=[C.create_string_buffer(256) for _ in range(3)]
    assert P.XPluginStart(name,sig,desc)==1 and name.value==b'PocketPFD 737'
    start()
    try:
        test_qr()
        rc=H.x_gl(int('--hardware' in sys.argv),2048)
        log('GL context',rc);assert rc==1
        upload(False)
        hashes=basic()
        if '--browser' in sys.argv:
            log('Run tests/multiplex.py --hardware --browser for the complete multi-screen browser suite.')
        H.x_menu(3);pump(.04)
        assert not H.x_registered()
        H.x_menu(3);pump(.12)
        assert status()['version']=='4.2.0'
        P.XPluginDisable()
        assert not H.x_callbacks()
        start();pump(.15)
        assert H.x_thread()==0
    finally:
        P.XPluginDisable();P.XPluginStop()
        H.x_close_gl()
    assert H.x_callbacks()==H.x_registered()==H.x_thread()==0
    log('Clean stop and re-enable. No off-thread simulator calls.')
if __name__=='__main__':main()
