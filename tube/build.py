#!/usr/bin/env python3
"""Builds the car's part of Tube and lists it in this repository.

  pip install pillow
  python tube/build.py

Makes, from app.conf and web/tube.html:
  packages/0x000000EC-<version>.zip   the package, listed in spappstore.json
  tube/usb/Tube_v<version>.vbf        the same app for "Install from USB" in Homebrew

The program in it is the Supernova browser (https://github.com/sakramentas/supernova, MIT), taken unchanged
from its own published package. Only the page it opens, the name, the number and the icons are ours. The
packing tools are SPAppstore's, see hello-world/build.py."""
import hashlib
import io
import os
import re
import shutil
import subprocess
import sys
import urllib.request
import zipfile

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
OUT = os.path.join(HERE, "build")
sys.path.insert(0, os.path.join(REPO, "hello-world"))
import build as hello  # noqa: E402  for SPAppstore's tools at their fixed commit

SUPERNOVA = "https://raw.githubusercontent.com/sakramentas/supernova/store/packages/0x000000E3-0.7.4.zip"
SUPERNOVA_SHA256 = "174c98b688afb64d7739796995ea2726d77ceb2093c3b2efcd41cca96262d4ec"
SUPERNOVA_LICENCE = "https://raw.githubusercontent.com/sakramentas/supernova/main/LICENSE"
SUMMARY = "Shows YouTube from your own computer at home. Needs Tube running there. Only while parked."
# What an app of one page needs of the browser
TAKEN = re.compile(r"web\.exe|runtime\.bin|entities\.bin|font-\w+\.ttf|qml/main\.qml|LICENSES\.txt"
                   r"|web/(media\.html|media\.js|streaming\.html|shared/supernova\.css)")
ICONS = {"app_pane.png": (84, 62), "icon.png": (84, 62), "mini.png": (80, 60), "tile.png": (176, 126)}


def download(url):
    with urllib.request.urlopen(url, timeout=120) as r:
        return r.read()


def manifest(text, conf):
    """Supernova's ManifestFile.ini with our name and numbers"""
    changes = {"PackageID": "0x%08X" % int(conf["PackageID"], 0), "PartNumber": '"%s"' % conf["PartNumber"],
               "ApplicationVersion": conf["Version"], "BuildVersion": '"v%s"' % conf["VersionName"]}
    for key, value in changes.items():
        text, count = re.subn(r"(?m)^%s( *=).*$" % key, lambda m: key + m.group(1) + " " + value, text)
        if count != 1:
            sys.exit("Supernova's manifest is not as expected: %s" % key)
    return text.replace('"Supernova"', '"%s"' % conf["ApplicationName"])


def icon(size, tile):
    """A television with an aerial, on orange"""
    s = 4                                                     # drawn larger, for smooth edges
    im = Image.new("RGBA", (size * s, size * s))
    d = ImageDraw.Draw(im)
    left = (size - tile) * s / 2
    u = tile * s / 24

    def at(*xy):
        return [left + v * u for v in xy]
    d.rounded_rectangle(at(0, 0, 24, 24), 5 * u, fill="#c2410c")
    d.line(at(8, 4, 12, 9, 16, 4), fill="white", width=round(1.6 * u))
    d.rounded_rectangle(at(4, 8.5, 20, 19.5), 2 * u, fill="white")
    d.rounded_rectangle(at(6, 10.5, 18, 17.5), u, fill="#c2410c")
    return im.resize((size, size), Image.LANCZOS)


def main():
    hello.fetch()
    sys.path.insert(0, os.path.join(hello.SPA, "ihu"))
    from manifest import read_conf
    conf = read_conf(os.path.join(HERE, "app.conf"))
    data = download(SUPERNOVA)
    if hashlib.sha256(data).hexdigest() != SUPERNOVA_SHA256:
        sys.exit("Supernova's package is not the one that was checked")
    shutil.rmtree(OUT, ignore_errors=True)
    pkg = os.path.join(OUT, "pkg")
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        for name in z.namelist():
            if TAKEN.fullmatch(name):
                z.extract(name, pkg)
        text = manifest(z.read("ManifestFile.ini").decode("utf-16"), conf)
    with open(os.path.join(pkg, "ManifestFile.ini"), "wb") as f:
        f.write(b"\xff\xfe" + text.encode("utf-16-le"))
    with open(os.path.join(pkg, "LICENSE"), "wb") as f:
        f.write(download(SUPERNOVA_LICENCE))
    shutil.copy(os.path.join(HERE, "web", "tube.html"), os.path.join(pkg, "web"))
    for name, words in (("site.txt", "app://local/tube.html"), ("name.txt", conf["ApplicationName"])):
        with open(os.path.join(pkg, name), "w", encoding="utf-8") as f:
            f.write(words)
    for name, (size, tile) in ICONS.items():
        icon(size, tile).save(os.path.join(pkg, name))

    tool = [sys.executable, os.path.join(hello.SPA, "tools", "repo-tool.py")]
    subprocess.check_call(tool + ["add", REPO, pkg, "--version", conf["VersionName"], "--summary", SUMMARY, "--ihu", "3.2"])
    subprocess.check_call(tool + ["check", REPO])
    usb = os.path.join(HERE, "usb")
    shutil.rmtree(usb, ignore_errors=True)
    subprocess.check_call([sys.executable, os.path.join(hello.SPA, "tools", "deploy-vbf.py"), "pack", pkg, usb,
                           "--app-version", conf["VersionName"]])


if __name__ == "__main__":
    main()
