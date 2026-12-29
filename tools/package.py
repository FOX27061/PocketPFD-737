"""Assemble the 4.2.0 Windows distribution from a clean checkout and a local build.
Run from the repository root after building with Source/build.py. No network needed.
"""
import argparse
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED, ZipInfo
import os
import subprocess

ROOT = Path(__file__).resolve().parent.parent
FILES = ("PocketPFD-Setup.exe", "PocketPFD-Android-USB.exe", "PocketPFD-Guide.zh-CN.html")
ARCHIVE = "PocketPFD-737-v4.2.0-Win64.zip"
SUFFIXES = {".md", ".py", ".js", ".cjs", ".h", ".c", ".inc", ".css", ".rc", ".manifest", ".txt", ".html"}


def manifest(files, newline="\r\n"):
    return "".join(f"{sha256(b).hexdigest()}  {k}{newline}" for k, b in files.items()).encode("utf-8")


def source_files():
    paths = subprocess.check_output(["git", "ls-files", "-z", "--", "Source"], cwd=ROOT)
    paths = [Path(name.decode("utf-8")) for name in paths.split(b"\0") if name]
    if not paths:
        raise RuntimeError("Run from a Git checkout with Source tracked.")
    for path in sorted(paths, key=lambda p: tuple(s.casefold() for s in p.parts)):
        source = ROOT / path
        if (source.is_symlink() or not source.resolve().is_relative_to(ROOT / "Source")
                or (path.suffix not in SUFFIXES and path.name != "COPYING")):
            raise ValueError(f"Review unrecognized source path: {path}")
        yield path.as_posix(), source.read_bytes()


def package(build, dest):
    payload = {name: (build / name).read_bytes() for name in FILES[:2]}
    payload[FILES[2]] = (ROOT / "docs" / FILES[2]).read_bytes()
    plugin = (build / "PocketPFD.xpl").read_bytes()
    if not plugin.startswith(b"MZ") or payload[FILES[0]].count(plugin) != 1 or b"4.2.0" not in plugin:
        raise ValueError("Rebuild both the plugin and the installer for this version.")
    if (build / "page.html").read_bytes() not in plugin:
        raise ValueError("Plugin does not match the built web page.")
    notices = (build / "ThirdParty.txt").read_bytes()
    if notices != (ROOT / "PocketPFD" / "ThirdParty.txt").read_bytes():
        raise ValueError("Check third-party notices before releasing.")
    payload["PocketPFD/win_x64/PocketPFD.xpl"] = plugin
    payload["PocketPFD/ThirdParty.txt"] = notices
    quick = "README-快速开始.txt"
    payload[quick] = (ROOT / "docs" / quick).read_bytes()
    payload.update(source_files())
    payload["SHA256SUMS.txt"] = manifest(payload)
    dest.mkdir(parents=True, exist_ok=True)
    path = dest / ARCHIVE
    with ZipFile(path, "w") as bundle:
        for name, data in payload.items():
            entry = ZipInfo(name, (2026, 12, 29, 0, 0, 0))
            entry.create_system = 0
            bundle.writestr(entry, data, compress_type=ZIP_DEFLATED, compresslevel=9)
    with ZipFile(path) as check:
        if check.testzip() or any(check.read(k) != data for k, data in payload.items()):
            raise RuntimeError("ZIP verification failed.")
    release = {ARCHIVE: path.read_bytes()}
    for name in FILES:
        (dest / name).write_bytes(payload[name])
        release[name] = payload[name]
    (dest / "SHA256SUMS.txt").write_bytes(manifest(release, "\n"))
    print(f"Checked {len(payload)} entries in {path.name}")
    print(manifest(release, "\n").decode("ascii"), end="")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=Path(os.environ.get("BUILD_DIR", ROOT / "bin")))
    parser.add_argument("--out", type=Path, default=ROOT / "dist")
    args = parser.parse_args()
    package(args.build.resolve(), args.out.resolve())
