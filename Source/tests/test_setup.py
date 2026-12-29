import os,subprocess,tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[2]
out=Path(os.environ.get('BUILD_DIR',root/'bin')).resolve()
binary=(out/'PocketPFD.xpl').read_bytes()
installer=(out/'PocketPFD-Setup.exe').read_bytes()
def run(target,expected):
    cmd=[str(out/'install-test.exe'),str(target)]
    p=subprocess.run(cmd,capture_output=True,text=True)
    assert p.returncode==expected,(target,p.returncode,p.stdout,p.stderr)
    print('ok',expected,Path(target).name,p.stdout.strip())
assert installer.count(binary)==1
assert b'asInvoker' in installer and b'Microsoft.Windows.Common-Controls' in installer
assert '安装插件'.encode('utf-16le') in installer
with tempfile.TemporaryDirectory(prefix='测试（飞行模拟） ',dir=out) as p:
    home=Path(p)/'X-Plane 12'
    exe=home/'X-Plane.exe'
    plugins=home/'Resources'/'plugins'
    location=plugins/'PocketPFD'/'win_x64'/'PocketPFD.xpl'
    run('',2)
    run(home,4)
    home.mkdir();exe.write_bytes(b'fake executable for directory tests')
    run(exe,4)
    plugins.mkdir(parents=True)
    run(home,4)
    assert not (plugins/'PocketPFD').exists()
    (plugins/'XPLM_64.dll').write_bytes(b'placeholder for root identification')
    (plugins/'OtherPlugin').mkdir()
    before=(plugins/'OtherPlugin'/'notes.txt')
    before.write_bytes(b'not part of the installation')
    run(exe,0)
    assert location.read_bytes()==binary
    run('"'+str(home)+'\\"',1)
    assert not list(plugins.rglob('*.bak'))
    location.write_bytes(b'older mock plugin')
    run(home,0)
    assert location.read_bytes()==binary
    bak=list(plugins.rglob('*.bak'))
    assert len(bak)==1 and bak[0].read_bytes()==b'older mock plugin'
    run(home,1)
    assert before.read_bytes()==b'not part of the installation'
    assert not list(home.rglob('*.tmp'))
    wrong=Path(p)/'Wrong folder'
    (wrong/'Resources'/'plugins').mkdir(parents=True)
    (wrong/'X-Plane.exe').touch();(wrong/'Resources'/'plugins'/'XPLM_64.dll').touch()
    (wrong/'Resources'/'plugins'/'PocketPFD').write_bytes(b'regular file')
    run(wrong,6)
    assert (wrong/'Resources'/'plugins'/'PocketPFD').read_bytes()==b'regular file'
print('Installer payload, manifest, Chinese paths, wrong folder, repeated install and backup passed')
