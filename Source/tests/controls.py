"""Exercise all hardware controls through the real plugin API on the fake host.
No commands go to a running simulator. The ephemeral test token is not logged."""
import frames as host
from frames import *
import concurrent.futures
sys.path.insert(0,str(here.parent))
from commands import bindings,LAMPS,all_bindings
H.x_value.argtypes=[C.c_char_p,C.c_int,C.c_double,C.c_char_p]
H.x_command.restype=C.c_char_p
H.x_missing.argtypes=[C.c_char_p]
def set_lamp(key,val,kind=2):
    assert H.x_value(LAMPS[key].encode(),kind,val,b'')
def test():
    title,sig,desc=[C.create_string_buffer(256) for _ in range(3)]
    assert P.XPluginStart(title,sig,desc)==1
    start()
    executor=concurrent.futures.ThreadPoolExecutor(max_workers=10)
    try:
        token=test_qr()
        addr=H.x_address().decode().rstrip('/')
        assert H.x_gl(int('--hardware' in sys.argv),2048)==1
        upload()
        headers={'Origin':host.url.rstrip('/'),'X-Pocket-Key':'local'}
        def local(method='POST',patch=None):
            return req('/unlock',method,dict(headers,**(patch or {})))[0]
        assert local()==204
        assert local('GET')==405 and local('DELETE')==405
        assert local(patch={'X-Pocket-Key':'bad'})==403 and local(patch={'Origin':'null'})==403
        assert local(patch={'Sec-Fetch-Site':'cross-site'})==403
        assert local(patch={'Origin':'http://localhost:'+str(host.port)})==403
        assert req('/unlock','POST',{'X-Pocket-Key':'local'})[0]==403
        assert req('/unlock','POST',{'Origin':headers['Origin']})[0]==403
        assert req('/unlock?key=bad','POST',headers)[0]==405
        assert req('/press','GET',headers)[0]==405
        assert req('/press','POST',headers)[0]==400
        assert req('/feed?list=capt&controls=1')[0]==400
        assert req('/feed?list=mcp,cdu&controls=1')[0]==400
        if token:
            assert local(patch={'X-Pocket-Key':token})==204
            assert token.encode() not in req('/status')[1]
            def lan(value):
                conn=http.client.HTTPConnection(addr.split('//')[1],timeout=3)
                conn.request('POST','/unlock',headers={'X-Pocket-Key':value,'Origin':addr})
                r=conn.getresponse();r.read();conn.close()
                return r.status
            assert lan('local')==403 and lan('bad')==403 and lan(token)==204
        log('Control authentication, loopback/LAN isolation and origin checks passed')
        items=bindings()
        def issue(action,epoch,code=None):
            payload=dict(headers,**{'X-Pocket-Action':action,'X-Pocket-Epoch':str(epoch)})
            if code:payload['X-Pocket-Key']=code
            return req('/press','POST',payload)[0]
        def finish(f,timeout=2):
            until=time.monotonic()+timeout
            while not f.done() and time.monotonic()<until:
                assert H.x_tick()
                assert H.x_gauge(2,2048,2048)>=0
                time.sleep(.005)
            return f.result(timeout=2)
        def read(s):
            v=json.loads(event(s,'lamps'))
            assert len(v['map'])==len(all_bindings())
            return v
        for name in LAMPS:set_lamp(name,0)
        set_lamp('bank',3,1);set_lamp('execL',1);set_lamp('cmd_a_press',1)
        model('Aircraft/B737-800X/b738.acf')
        assert issue('f1_A',100)==409
        assert issue('sim/operation/quit',1)==400
        assert issue('f2_tune',1)==400
        assert issue('m_heading_up','2x')==400
        assert issue('m_heading_up',2,'bad')==403
        assert H.x_count()==0
        a=connect('feed?list=cdu&controls=1');pump(.24)
        first=read(a);ep=first['epoch']
        assert first['map']=='1'*173+'0'*(len(all_bindings())-173)
        assert first['bank']==3 and first['known']==(1<<len(LAMPS))-1
        assert first['lit']==sum(1<<list(LAMPS).index(k) for k in ['cmd_a_press','execL'])
        assert issue('f2_A',ep)==409 and issue('m_heading_up',ep)==409
        assert issue('f1_A',ep+1)==409
        assert H.x_count()==0
        b=connect('feed?list=cdufo&controls=1');c=connect('feed?list=mcp&controls=1')
        pump(.2);assert read(b)['epoch']==read(c)['epoch']==ep
        set_lamp('execL',0);pump(.19)
        assert read(a)['lit']==1<<list(LAMPS).index('cmd_a_press')
        for n,(action,path,key) in enumerate(items):
            res=finish(executor.submit(issue,action,ep,token if n%2 else None))
            assert res==204 and H.x_count()==n+1,(action,res,H.x_count())
            assert H.x_command().decode()==path,(action,H.x_command())
        assert H.x_thread()==0
        log('All 173 commands, both CDUs, 35 MCP actions, lamp state and single execution passed')
        count=H.x_count()
        assert executor.submit(issue,'m_altitude_up',ep).result(timeout=2)==408
        pump(.16)
        assert H.x_count()==count
        # A queued key must not survive a change of user aircraft.
        f=executor.submit(issue,'f1_A',ep);time.sleep(.1)
        H.x_missing(b'laminar/B738/button/fmc2_A')
        model('Aircraft/737NG Series_V2.S1/737_80NG.acf')
        assert finish(f)==409
        pump(.25)
        v=read(a);assert v['epoch']!=ep
        assert v['map'][[i[0] for i in items].index('f2_A')]=='0'
        assert issue('f2_A',v['epoch'])==404 and issue('f1_A',ep)==409
        assert H.x_count()==count
        assert finish(executor.submit(issue,'f2_clr',v['epoch']))==204
        assert H.x_command()==b'laminar/B738/button/fmc2_clr'
        for s in (a,b,c):s.close()
        pump(.22)
        assert not status()['clients'] and issue('m_heading_up',v['epoch'])==409
        if '--browser' in sys.argv:
            assert token,'A private LAN address is needed for the isolated QR browser test'
            H.x_missing(b'')
            model('Aircraft/B737-800X/b738.acf')
            stream=connect('feed?list=cdu,cdufo,mcp');pump(.3)
            expected={}
            while len(expected)<3:
                name='';data=b''
                while True:
                    row=stream.readline(9100000)
                    assert row
                    if row==b'\n':break
                    if row.startswith(b'event: '):name=row[7:].strip().decode()
                    if row.startswith(b'data: '):data=row[6:].strip()
                if name in ('cdu','cdufo','mcp'):
                    expected[name]=hashlib.sha256(base64.b64decode(data)).hexdigest()
            stream.close()
            proc=subprocess.Popen(['node',str(here/'remote.cjs')],stdin=subprocess.PIPE,cwd=here)
            try:
                proc.stdin.write(json.dumps(dict(url=host.url,pair=addr+'/#k='+token,expected=expected,out=str(reports))).encode())
                proc.stdin.close()
                until=time.monotonic()+110
                while proc.poll() is None and time.monotonic()<until:pump(.016)
                assert proc.poll()==0,'Browser test failed'
            finally:
                if proc.poll() is None:proc.terminate();proc.wait(5)
        H.x_menu(3);pump(.06);H.x_menu(3);pump(.2)
        if token:
            assert lan(token)==403
            assert local(patch={'X-Pocket-Key':token})==403
        log('No delayed actions after timeout, disconnect, unavailable command or aircraft change. Key rotation passed')
    finally:
        executor.shutdown()
        P.XPluginDisable();P.XPluginStop();H.x_close_gl()
    assert H.x_callbacks()==H.x_registered()==H.x_thread()==0
    log('Control suite passed; no off-thread XPLM calls')
if __name__=='__main__':test()
