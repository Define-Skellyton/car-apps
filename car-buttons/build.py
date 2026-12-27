#!/usr/bin/env python3
"""Builds the app for a Volvo Sensus head unit and lists it in this repository.

  pip install ziglang==0.17.1
  python car-buttons/build.py

Makes, from app.conf, qml/, view/ and assets/:
  packages/0x000000E9-<version>.zip      the package, listed in spappstore.json
  car-buttons/usb/CarButto_v<version>.vbf  the same app for "Install from USB" in Homebrew

The compiler set-up, the code that talks to the unit's screen manager and the packing tools are
SPAppstore's (https://github.com/aaayd/SPAppstore, PolyForm Noncommercial 1.0.0), fetched at one fixed
commit into .spappstore/ on the first run."""
import glob
import hashlib
import io
import os
import shutil
import subprocess
import sys
import tarfile
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
OUT = os.path.join(HERE, "build")
COMMIT = "aa73a13bdce41a96cf593c0fb5aa926001167533"
SPA = os.path.join(REPO, ".spappstore", COMMIT)
SUMMARY = "Shows which of the car's buttons you press, and keeps a log."


def fetch():
    if os.path.isdir(SPA):
        return
    print("fetching SPAppstore", COMMIT[:7])
    with urllib.request.urlopen("https://codeload.github.com/aaayd/SPAppstore/tar.gz/" + COMMIT, timeout=120) as r:
        data = r.read()
    tmp = SPA + ".part"
    shutil.rmtree(tmp, ignore_errors=True)
    with tarfile.open(fileobj=io.BytesIO(data)) as t:
        t.extractall(tmp, filter="data")
    os.rename(os.path.join(tmp, os.listdir(tmp)[0]), SPA)
    os.rmdir(tmp)


def compile_view(conf):
    import toolchain
    sdk = os.path.join(SPA, "ihu", "openihu")
    tc = toolchain.Ihu(sdk, os.path.join(OUT, "ihu"))
    tc.imports("coredll", [os.path.join(sdk, "spec", "coredll.spec"), os.path.join(SPA, "ihu", "coredll_store.spec"),
                          os.path.join(HERE, "view", "coredll_buttons.spec")])
    tc.cxx_imports("qt", os.path.join(SPA, "view", "qt.imports"))
    tc.cxx_imports("qtkeys", os.path.join(HERE, "view", "qtkeys.imports"))
    # the Store's shell.cpp as it is, but for the name that it gives the collapsed tile
    with open(os.path.join(SPA, "view", "shell.cpp"), encoding="utf-8") as f:
        text = f.read()
    if text.count('L"Homebrew"') != 1:
        sys.exit("shell.cpp is not as expected: the tile's name was not found once")
    shell = os.path.join(OUT, "shell.cpp")
    with open(shell, "w", encoding="utf-8") as f:
        f.write(text.replace('L"Homebrew"', 'L"%s"' % conf["ApplicationName"]))
    objs = []
    for src in sorted(glob.glob(os.path.join(HERE, "view", "*.cpp"))) + [shell]:
        objs.append(os.path.join(OUT, os.path.basename(src) + ".o"))
        subprocess.check_call(tc.cxx + tc.cflags + tc.cxxflags + ["-Wall", "-I", os.path.join(SPA, "view"), "-c", src, "-o", objs[-1]])
    return tc.link(conf["ViewProcess"], objs, ["coredll", "qt", "qtkeys"])


def main():
    fetch()
    sys.path.insert(0, os.path.join(SPA, "ihu"))
    import manifest
    conf = manifest.read_conf(os.path.join(HERE, "app.conf"))
    shutil.rmtree(OUT, ignore_errors=True)
    pkg = os.path.join(OUT, "pkg")
    os.makedirs(pkg)
    shutil.copy(compile_view(conf), pkg)
    shutil.copytree(os.path.join(HERE, "qml"), os.path.join(pkg, "qml"))
    for f in glob.glob(os.path.join(HERE, "assets", "*.png")):
        shutil.copy(f, pkg)
    shutil.copy(os.path.join(SPA, "LICENSE.md"), pkg)              # of the parts that are compiled in: these go with every copy
    shutil.copy(os.path.join(SPA, "ihu", "openihu", "LICENSE"), os.path.join(pkg, "LICENSE-OpenIHU.txt"))
    manifest.write_manifest(conf, os.path.join(pkg, "ManifestFile.ini"))

    tool = [sys.executable, os.path.join(SPA, "tools", "repo-tool.py")]
    subprocess.check_call(tool + ["add", REPO, pkg, "--version", conf["VersionName"], "--summary", SUMMARY])
    subprocess.check_call(tool + ["check", REPO])
    usb = os.path.join(HERE, "usb")
    shutil.rmtree(usb, ignore_errors=True)
    subprocess.check_call([sys.executable, os.path.join(SPA, "tools", "deploy-vbf.py"), "pack", pkg, usb, "--app-version", conf["VersionName"]])
    for f in sorted(os.listdir(usb)):
        with open(os.path.join(usb, f), "rb") as h:
            print(f, hashlib.sha256(h.read()).hexdigest())


if __name__ == "__main__":
    main()
