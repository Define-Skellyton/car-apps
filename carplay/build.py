#!/usr/bin/env python3
"""Builds CarPlay Large and lists it in this repository.

  pip install ziglang==0.17.1 pillow
  python carplay/build.py           the package folder, carplay/build/pkg, for the tests
  python carplay/build.py release   the same, then
                                      packages/0x000000ED-<version>.zip, listed in spappstore.json
                                      carplay/usb/*.vbf, for "Install from USB" in Homebrew

carplay-core/build.py makes the program, all from the source in this folder. The packing tools are SPAppstore's, fetched the way
hello-world/build.py does."""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
SUMMARY = "Shows CarPlay larger, 748 x 856. Experimental, not tried in a car. Remove other large CarPlay apps first."
AUTHOR = "nis057489 and Zephyre195, changed"

sys.path.insert(0, os.path.join(REPO, "hello-world"))
import build as hello  # noqa: E402


def run(*args):
    subprocess.check_call([sys.executable, *args])


def main():
    if sys.argv[1:] not in ([], ["release"]):
        sys.exit(__doc__)
    run(os.path.join(HERE, "carplay-core", "build.py"), "--app", HERE)
    if not sys.argv[1:]:
        return
    hello.fetch()
    sys.path.insert(0, os.path.join(hello.SPA, "ihu"))
    from manifest import read_conf
    version = read_conf(os.path.join(HERE, "app.conf"))["VersionName"]
    pkg, usb = os.path.join(HERE, "build", "pkg"), os.path.join(HERE, "usb")
    tool = os.path.join(hello.SPA, "tools", "repo-tool.py")
    run(tool, "add", REPO, pkg, "--version", version, "--summary", SUMMARY, "--author", AUTHOR, "--ihu", "3.2")
    run(tool, "check", REPO)
    shutil.rmtree(usb, ignore_errors=True)
    run(os.path.join(hello.SPA, "tools", "deploy-vbf.py"), "pack", pkg, usb, "--app-version", version)


if __name__ == "__main__":
    main()
