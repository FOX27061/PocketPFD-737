"""Exercise only our own hidden installer window, using the shipping executable."""
import ctypes as c
from ctypes import wintypes as w
import os, subprocess, time, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[2]
out=Path(os.environ.get('BUILD_DIR',root/'bin')).resolve()
user=c.WinDLL('user32',use_last_error=True);gdi=c.WinDLL('gdi32',use_last_error=True)
def bind(lib,name,ret,*args):
    f=getattr(lib,name);f.restype=ret;f.argtypes=args;return f
handle=w.HANDLE
ptr=c.c_void_p
integer=c.c_int
message=bind(user,'SendMessageW',c.c_ssize_t,handle,w.UINT,c.c_size_t,c.c_ssize_t)
find=bind(user,'FindWindowW',handle,w.LPCWSTR,w.LPCWSTR)
pid=bind(user,'GetWindowThreadProcessId',w.DWORD,handle,ptr)
child=bind(user,'GetDlgItem',handle,handle,integer)
capture=bind(user,'PrintWindow',w.BOOL,handle,handle,w.UINT)
getrect=bind(user,'GetClientRect',w.BOOL,handle,ptr)
send=bind(user,'PostMessageW',w.BOOL,handle,w.UINT,c.c_size_t,c.c_ssize_t)
getdc=bind(user,'GetDC',handle,handle)
releasedc=bind(user,'ReleaseDC',integer,handle,handle)
memdc=bind(gdi,'CreateCompatibleDC',handle,handle)
deldc=bind(gdi,'DeleteDC',w.BOOL,handle)
obj=bind(gdi,'SelectObject',handle,handle,handle)
delobj=bind(gdi,'DeleteObject',w.BOOL,handle)
bitmap=bind(gdi,'CreateDIBSection',handle,handle,ptr,w.UINT,ptr,handle,w.DWORD)
class Info(c.Structure):
    _fields_=[('size',w.DWORD),('width',w.LONG),('height',w.LONG),('planes',w.WORD),('bits',w.WORD),
                ('comp',w.DWORD),('image',w.DWORD),('x',w.LONG),('y',w.LONG),('used',w.DWORD),('important',w.DWORD)]
def screenshot(win,stem):
    from PIL import Image
    r=w.RECT();assert getrect(win,c.byref(r))
    dc=getdc(win);mem=memdc(dc)
    data=ptr()
    info=Info(40,r.right,-r.bottom,1,32,0,0,0,0,0,0)
    image=bitmap(dc,c.byref(info),0,c.byref(data),None,0);assert image
    old=obj(mem,image)
    assert capture(win,mem,3)
    gdi.GdiFlush()
    img=Image.frombytes('RGB',(r.right,r.bottom),c.string_at(data,r.right*r.bottom*4),'raw','BGRX')
    (root/'reports').mkdir(exist_ok=True)
    img.save(root/'reports'/f'{stem}.png')
    obj(mem,old);delobj(image);deldc(mem);releasedc(win,dc)
def run(p):
    h=None
    owner=w.DWORD()
    for _ in range(100):
        hwnd=find('PocketPFD.Install.1',None)
        if hwnd and pid(hwnd,c.byref(owner)) and owner.value==p.pid:
            h=hwnd;break
        if p.poll() is not None:break
        time.sleep(.05)
    assert h and p.poll() is None,('Installer launch',p.returncode)
    path,go=child(h,101),child(h,103)
    assert path and go
    offered=c.create_unicode_buffer(2048)
    message(path,0x000D,len(offered),c.addressof(offered))
    print('Installer detected',offered.value,flush=True)
    if 'EXPECTED_XP' in os.environ:
        assert Path(offered.value)==Path(os.environ['EXPECTED_XP'])
    with tempfile.TemporaryDirectory(dir=out,prefix='中文界面验证 ') as tmp:
        home=Path(tmp)/'X-Plane 12'
        plugins=home/'Resources'/'plugins'
        plugins.mkdir(parents=True)
        (home/'X-Plane.exe').touch()
        (plugins/'XPLM_64.dll').touch()
        text=c.create_unicode_buffer(str(home))
        assert message(path,0x000C,0,c.addressof(text))
        readback=c.create_unicode_buffer(2048)
        message(path,0x000D,len(readback),c.addressof(readback))
        assert readback.value==str(home),readback.value
        time.sleep(.2)
        screenshot(h,'setup-start')
        assert send(h,0x0111,103,go)
        buf=c.create_unicode_buffer(64)
        for _ in range(80):
            message(go,0x000D,len(buf),c.addressof(buf))
            if buf.value=='完成':break
            time.sleep(.04)
        assert buf.value=='完成',buf.value
        screenshot(h,'setup-done')
        dest=plugins/'PocketPFD'/'win_x64'/'PocketPFD.xpl'
        assert dest.read_bytes()==(out/'PocketPFD.xpl').read_bytes()
        assert send(h,0x0111,103,go)
        assert p.wait(timeout=6)==0
    print('Shipping installer window: startup, Unicode target, payload, success screen, clean quit OK')
if __name__=='__main__':
    si=subprocess.STARTUPINFO()
    si.dwFlags|=subprocess.STARTF_USESHOWWINDOW;si.wShowWindow=subprocess.SW_HIDE
    p=subprocess.Popen([str(out/'PocketPFD-Setup.exe')],cwd=out,startupinfo=si)
    try:run(p)
    finally:
        if p.poll() is None:p.terminate();p.wait(timeout=5)
