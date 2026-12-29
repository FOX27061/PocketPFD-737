"""4.2 regression checks on an isolated SDK host, never a running simulator."""
import concurrent.futures,frames as host
from frames import *
sys.path.insert(0,str(here.parent))
from commands import all_bindings,LAMPS
from tablet import EFB,AVITAB
H.x_value.argtypes=[C.c_char_p,C.c_int,C.c_double,C.c_char_p]
H.x_read.argtypes=[C.c_char_p];H.x_read.restype=C.c_float
H.x_link.argtypes=[C.c_wchar_p,C.c_wchar_p]
H.x_command.restype=C.c_char_p
always=b'sim/private/controls/panel/always_render'
external=b'sim/graphics/view/view_is_external'
def value(k,v,t=2):
    assert H.x_value(k.encode() if isinstance(k,str) else k,t,v,b'')
def tab(k,v,t=2):value('laminar/B738/'+k,v,t)
def fake(menu=255,pad=0,screen=1):
    for k,v in [('panel_enabled',0),('is_in_menu',0),('panel_powered',1)]:value('avitab/'+k,v,1)
    for field,flag in [('nav',1),('nav2',1),('info',1)]:tab('tab_manip/'+field,flag)
    for field,flag in [('menu',menu),('line',1023 if menu==0 else 0),('perf',65535 if menu==0 else 0)]:tab('tab_manip/'+field,flag,8)
    for field,v in [('numpad_act',pad),('arrows_enable',1),('arrows_left',1),('arrows_right',1),('power',screen),('boot_active',0),('page',1),('menu_page',1)]:tab('tab/'+field,v)
def system():
    for desc,title,expected in [('Wireless LAN','WiFi',0),('Remote NDIS based Internet Sharing Device','Ethernet 2',1),
         ('USB RNDIS 6','以太网',1),('Apple Mobile Device Ethernet','USB',2),
         ('Windows adapter','iPhone USB',2),('CDC-NCM','Ethernet 3',3),('USB 2.0 Adapter','local',3)]:
        assert H.x_link(desc,title)==expected
    assert H.x_usb(-1,1)==3 and H.x_usb(-1,0)==2 and H.x_usb(3,1)==2
    log('USB driver identification passed. Skipped Wi-Fi and unassigned addresses.')
    H.x_menu(9);pump(.1,None)
    H.x_menu(1);pump(.1,None)
    fake()
    for k in LAMPS.values():value(k,0)
    value(always,0);value(external,0,1)
    view='sim/graphics/view/view_type'
    value(view,1026,1)
    for xyz in 'xyz':value('sim/flightmodel/position/local_'+xyz,100,4)
    value('sim/flightmodel/position/psi',90,2)
    # Reinitialize the plugin as simulator view refs are persistent at startup.
    P.XPluginDisable();H.x_avitab(1);start()
    assert H.x_registered()==1
    initial=status()['samples'];pump(.13)
    assert status()['samples']==initial
    model('Aircraft/B737-800X/b738.acf')
    f=connect('capt')
    pump(.25);assert status()['state']==3 and H.x_writes()==0
    pose=(C.c_float*7)()
    for i in range(1,6):
        H.x_menu(20+i);pump(.12)
        assert H.x_camera(pose)==1 and status()['camera']==i and 20<sum((pose[k]-100)**2 for k in range(3))**.5<47
    H.x_menu(26);pump(.08);assert not H.x_camera(pose)
    for rate in [60,30,20,60]:
        H.x_menu(11);pump(.10);assert status()['limit']==rate
    value(external,1,1);value(view,1017,1)
    pump(.68,None);pump(.15)
    assert status()['camera']==1 and status()['continuous']==1
    H.x_menu(10);pump(.07)
    assert status()['autoPanel']==0 and not H.x_camera(pose)
    value(external,1,1);value(view,1018,1)
    pump(2.2,None);assert event(f,'held')==b'0'
    assert status()['camera']==0
    H.x_menu(10);pump(.15)
    value(view,1018,1);value(external,1,1)
    pump(.68,None);pump(.13)
    assert status()['camera']==5 and H.x_camera(pose)
    model('Aircraft/unrelated.acf');assert not H.x_camera(pose)
    f.close();pump(.15);value(external,0,1);value(view,1026,1)
    assert H.x_writes()==0
    log('Live view geometry, native fallback, rate cycling, held signal and aircraft reset passed. No dataref writes.')
def tablet():
    model('Aircraft/Laminar Research/737NG Series_V2.S1/737_80NG.acf')
    f=connect('feed?list=capt,mcp,cdu,efb&controls=1')
    pool=concurrent.futures.ThreadPoolExecutor(max_workers=2)
    def lights():
        pump(.2);v=json.loads(event(f,'lamps'));assert v['page'] and v['family']==2
        assert len(v['map'])==len(all_bindings())
        return v
    def issue(key,v,page=True):
        h={'Origin':host.url.rstrip('/'),'X-Pocket-Key':'local','X-Pocket-Epoch':str(v['epoch']),'X-Pocket-Action':key}
        if page:h['X-Pocket-Page']=str(v['page'])
        return req('/press','POST',h)[0]
    try:
        state=lights()
        assert issue('m_heading_up',state,False)==409 and issue('f1_menu',state,False)==409
        assert issue('e_menu1',state,False)==409
        assert issue('e_numpad_0',state)==404
        assert issue('e_power',state)==404
        assert issue('e_unsupported',state)==400
        n=H.x_count();tested=set()
        def action(key,v):
            nonlocal n
            f0=pool.submit(issue,'e_'+key,v)
            until=time.monotonic()+2
            while not f0.done() and time.monotonic()<until:pump(.015)
            code=f0.result(3)
            assert code==204,(key,code,status())
            pump(.118)
            n+=1;assert H.x_count()==n
            assert H.x_command().decode()==('AviTab/'+key[4:] if key.startswith('avi_') else 'laminar/B738/tab/'+key)
            tested.add(key)
        for key in EFB:
            if key.startswith('menu') or key in ('back','home','info','left','right','spec'):action(key,state)
        stale=state;fake(menu=0)
        state=lights()
        assert stale['page']!=state['page']
        assert issue('e_menu1',stale)==409
        for key in EFB:
            if key.startswith(('line','perf')):action(key,state)
        fake(menu=0,pad=1);state=lights()
        assert issue('e_home',state)==404 and issue('e_perf1',state)==404 and issue('e_line1',state)==404
        for key in EFB:
            if key.startswith('numpad_'):action(key,state)
        fake(screen=0);state=lights()
        assert issue('e_menu1',state)==404 and state['power']==0
        action('power',state)
        assert tested==set(EFB) and H.x_count()==n
        fake();tab('tab/menu_page',11);state=lights()
        assert issue('e_avi_zoom_in',state)==404
        value('avitab/panel_enabled',1,1);state=lights()
        for key in AVITAB:action('avi_'+key,state)
        assert issue('e_menu4',state)==404 and issue('e_info',state)==404
        value('avitab/is_in_menu',1,1);state=lights()
        assert issue('e_avi_pan_right',state)==404
        value('avitab/is_in_menu',0,1);value('avitab/panel_powered',0,1)
        state=lights();assert issue('e_avi_zoom_out',state)==404
        assert H.x_count()==n
        log('Seven AviTab commands and their visibility gates passed.')
        fake();state=lights()
        job=pool.submit(issue,'e_menu1',state)
        time.sleep(.035);fake(pad=1);pump(.14)
        assert job.result(3)==409 and H.x_count()==n
        log('All 56 EFB targets passed. No stale, obscured, unsupported or unrelated controls executed.')
    finally:pool.shutdown();f.close();pump(.12)
def browser():
    fake();H.x_auto(1)
    model('Aircraft/B737-800X/b738.acf')
    proc=subprocess.Popen(['node',str(here/'features.cjs'),host.url,str(reports)],cwd=here)
    deadline=time.monotonic()+120
    try:
        while proc.poll() is None and time.monotonic()<deadline:
            pump(.018)
            if H.x_command()==b'laminar/B738/tab/menu7':
                tab('tab/menu_page',11);value('avitab/panel_enabled',1,1)
            elif H.x_command()==b'laminar/B738/tab/home':
                tab('tab/menu_page',1);value('avitab/panel_enabled',0,1)
        assert proc.poll()==0,'EFB browser or mechanical switch test failed'
    finally:
        if proc.poll() is None:proc.terminate();proc.wait(4)
def main():
    assert P.XPluginStart(*[C.create_string_buffer(256)for _ in range(3)])==1
    start()
    try:
        assert H.x_gl(int('--hardware' in sys.argv),2048)==1
        upload()
        if '--browser-only' in sys.argv:
            fake()
            for k in LAMPS.values():value(k,0)
            value(always,0);value(external,0,1)
        else:system();tablet()
        if '--browser' in sys.argv:browser()
        value(always,0);value(external,1,1)
        f=connect('capt');pump(.22);assert H.x_read(always)==0
        P.XPluginDisable();f.close()
        assert H.x_read(always)==0 and H.x_thread()==0 and H.x_registered()==0
        log('Plugin disable left the renderer unchanged, no off-thread XPLM calls.')
    finally:
        P.XPluginDisable();P.XPluginStop();H.x_close_gl()
if __name__=='__main__': main()
