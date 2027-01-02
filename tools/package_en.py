"""Package a verified English build. Never collect unrelated local files."""
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile
from hashlib import sha256
import subprocess
import re

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build-en"
DEST = ROOT / "dist/en"
ARCHIVE = "PocketPFD-737-v4.2.0-Win64-EN.zip"

def manifest(files):
    return "".join(f"{sha256(data).hexdigest()}  {name}\n" for name, data in files.items()).encode()

def package():
    plugin = (BUILD / "PocketPFD.xpl").read_bytes()
    page = (BUILD / "page.html").read_bytes()
    installer = (BUILD / "PocketPFD-Setup.exe").read_bytes()
    helper = (BUILD / "PocketPFD-Android-USB.exe").read_bytes()
    notices = (BUILD / "ThirdParty.txt").read_bytes()
    if not all(x.startswith(b"MZ") for x in [plugin, installer, helper]):
        raise ValueError("Missing Windows executable")
    if installer.count(plugin) != 1 or not page or page not in plugin or b"4.2.0" not in plugin:
        raise ValueError("Rebuild the English installer and plugin together")
    if b'lang="en"' not in page or re.search(r"[\u3400-\u9fff]", page.decode()):
        raise ValueError("Unexpected web language")
    if "Browse…".encode("utf-16-le") not in installer or "USB connected.".encode("utf-16-le") not in helper:
        raise ValueError("English Windows resources missing")
    if notices.replace(b"\r\n",b"\n") != (ROOT / "PocketPFD/ThirdParty.txt").read_bytes().replace(b"\r\n",b"\n"):
        raise ValueError("Third-party notices differ")
    assets = {
        "PocketPFD-Setup-EN.exe": installer,
        "PocketPFD-Android-USB-EN.exe": helper,
        "PocketPFD-Guide.en.html": (ROOT / "docs/PocketPFD-Guide.en.html").read_bytes(),
    }
    contents = dict(assets)
    contents["PocketPFD/win_x64/PocketPFD.xpl"] = plugin
    contents["PocketPFD/ThirdParty.txt"] = notices
    contents["README-QuickStart.txt"] = (ROOT / "docs/README-QuickStart.txt").read_bytes()
    tracked = subprocess.check_output(["git","ls-files","-z","--","Source"], cwd=ROOT)
    for item in tracked.split(b"\0"):
        if not item:
            continue
        name = item.decode()
        path = BUILD / name
        if path.resolve()!=path or not name.startswith("Source/") or ".." in Path(name).parts:
            raise ValueError(name)
        contents[name] = path.read_bytes()
    if "Source/build.py" not in contents:
        raise ValueError("Missing localized source")
    contents["SHA256SUMS.txt"] = manifest(contents)
    DEST.mkdir(exist_ok=True,parents=True)
    with ZipFile(DEST / ARCHIVE,"w",ZIP_DEFLATED,compresslevel=9) as z:
        for name, data in contents.items():
            z.writestr(name,data)
    with ZipFile(DEST / ARCHIVE) as z:
        if z.testzip() or list(contents)!=z.namelist() or any(z.read(k)!=v for k,v in contents.items()):
            raise ValueError("Archive verification failed")
    for name,data in assets.items():
        (DEST / name).write_bytes(data)
    assets[ARCHIVE] = (DEST / ARCHIVE).read_bytes()
    checksums = manifest(assets)
    (DEST / "SHA256SUMS-EN.txt").write_bytes(checksums)
    print("Verified",len(contents),"entries in",ARCHIVE)
    print(checksums.decode(),end="")

if __name__ == "__main__":
    package()
