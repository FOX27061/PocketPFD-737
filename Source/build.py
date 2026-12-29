"""Windows x64 build. Python 3.9+, Zig 0.14.1, Laminar's SDK headers + import library."""
from pathlib import Path
import os,sys,subprocess,shutil,html as markup
here=Path(__file__).resolve().parent
root=here.parent
os.chdir(here)
out=Path(os.environ.get('BUILD_DIR',root/'bin')).resolve()
out.mkdir(exist_ok=True,parents=True)
zig=os.environ.get('ZIG') or shutil.which('zig') or str(root/'compiler'/'ziglang'/'zig.exe')
sdk=Path(os.environ.get('XPSDK_DIR',root/'SDK')).resolve()
os.environ.setdefault('ZIG_GLOBAL_CACHE_DIR',str(out/'global-cache'))
os.environ.setdefault('ZIG_LOCAL_CACHE_DIR',str(out/'cache'))
def run(*args):
    print('Building '+Path(args[-1]).name,flush=True)
    result=subprocess.run([str(a) for a in args])
    if result.returncode:raise SystemExit(result.returncode)
def licenses():
    lic=(here/'vendor'/'qrcodegen.h').read_text('utf-8').split('*/',1)[0].splitlines()[1:]
    qr='\n'.join(line.lstrip().removeprefix('*').removeprefix(' ').rstrip() for line in lic).strip()
    sdk=(here/'vendor'/'XPSDK-LICENSE.txt').read_text('utf-8').strip()
    lz=(here/'vendor'/'libdeflate'/'COPYING').read_text('utf8').strip()
    return qr+'\n\nX-Plane Plugin SDK\n'+sdk+'\n\nlibdeflate 1.24\n'+lz+'\n'
def web():
    from screens import generate
    from commands import generate_controls
    labels=generate(out)
    controls=generate_controls(out)
    read=lambda f:(here/'web'/f).read_text(encoding='utf-8')
    html=read('index.html').replace('/*STYLE*/',read('style.css')+'\n'+read('deck.css')+'\n'+read('hardware.css')).replace('/*APP*/',read('app.js').replace('/*DECK*/',read('deck.js')+'\n'+read('hardware.js')+'\n'+read('tablet.js'))).replace('/*DISPLAYS*/',labels).replace('/*CONTROLS*/',controls)
    return html.replace('<!--THIRD_PARTY-->',markup.escape(licenses())).encode('utf8')
def embed(name,blob,dest):
    with (out/dest).open('w',encoding='ascii') as f:
        f.write('static const unsigned char '+name+'[] = {\n')
        for pos in range(0,len(blob),32):f.write(','.join(map(str,blob[pos:pos+32]))+',\n')
        f.write('};\n')
def assets():
    page=web()
    (out/'page.html').write_bytes(page)
    (out/'ThirdParty.txt').write_text(licenses(),encoding='utf-8')
    embed('WEB_PAGE',page,'page.inc')
def cc(*args):
    run(zig,'cc','-target','x86_64-windows-gnu','-mcpu=baseline','-std=c11','-O2','-DNDEBUG',
        '-Wall','-Wextra','-Werror','-fno-math-errno','-fno-strict-aliasing','-s','-I'+str(out),*args)
xflags=['-DIBM=1','-DAPL=0','-DLIN=0','-DXPLM200','-DXPLM210','-DXPLM300','-DXPLM301','-DXPLM303','-I'+str(sdk/'CHeaders'/'XPLM')]
def plugin():
    assets()
    lib=here/'vendor'/'libdeflate'/'lib'
    sources=[lib/(n+'.c') for n in ('adler32','crc32','deflate_compress','utils','x86/cpu_features','zlib_compress')]
    cc(*xflags,'-shared','-Wno-unused-parameter','-Wno-sign-compare','plugin.c','capture.c','web.c','control.c','vendor/qrcodegen.c',*sources,sdk/'Libraries'/'Win'/'XPLM_64.lib',
        '-lws2_32','-liphlpapi','-lopengl32','-lgdi32','-lbcrypt','-o',out/'PocketPFD.xpl')
def installer():
    from icon import icon
    icon()
    embed('PLUGIN_FILE',(out/'PocketPFD.xpl').read_bytes(),'payload.inc')
    cc('-DUNICODE','-D_UNICODE','-municode','-Wl,--subsystem,windows','setup.c','setup.rc','-lcomdlg32','-luser32','-lshell32','-lgdi32','-lole32','-lversion','-o',out/'PocketPFD-Setup.exe')
def cable():
    from icon import icon
    icon()
    cc('-DUNICODE','-D_UNICODE','-municode','-Wl,--subsystem,windows','cable.c','cable.rc','-lwinhttp','-lcomdlg32','-luser32','-o',out/'PocketPFD-Android-USB.exe')
def cabletest():
    cc('-DUNICODE','-D_UNICODE','-DTEST_CABLE','cable.c','-lwinhttp','-o',out/'cable-test.exe')
def testhost():
    from screens import generate
    generate(out)
    cc(*xflags,'-DXPLM=1','-shared','tests/host.c','-lopengl32','-lgdi32','-luser32','-o',out/'XPLM_64.dll')
def readtest():
    from screens import generate
    generate(out)
    cc('tests/readback.c','-o',out/'readback-test.exe')
def installtest():
    cc('-DUNICODE','-D_UNICODE','-DTEST_INSTALL','-municode','setup.c','-lcomdlg32','-luser32','-lshell32','-lgdi32','-lole32','-lversion','-o',out/'install-test.exe')
def layout():
    cc('-DUNICODE','-D_UNICODE','-DTEST_LAYOUT','-municode','-Wl,--subsystem,windows','setup.c','setup.rc','-lcomdlg32','-luser32','-lshell32','-lgdi32','-lole32','-lversion','-o',out/'setup-layout.exe')
if __name__=='__main__':
    actions={'readtest':readtest,'cable':cable,'cabletest':cabletest,'web':assets,'plugin':plugin,'setup':installer,'host':testhost,'testsetup':installtest,'layout':layout}
    for arg in sys.argv[1:] or ['plugin','setup','cable']:actions[arg]()
