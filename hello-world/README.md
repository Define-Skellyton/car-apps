# Hello World

Shows "Hello World" when you open it. For Volvo Sensus head units (built to run on IHU 3.0 and 3.2).
Tested in an emulator only, not in a car yet.

## Put it on the car

In Homebrew (SPAppstore), while parked: **Repositories**, **Add repository**, type `Define-Skellyton/car-apps`, then
install Hello World from the list of apps. This needs the repository to be public on GitHub.

Or from a USB stick, with Homebrew 1.0.4 or later:

1. Copy `usb/HelloWor_v1.0.0.vbf` into a folder on a FAT32 stick, such as `apps/`. In the stick's root, the car's own
   software download would offer to install it.
2. While parked, open Homebrew, then **Repositories**, **Install from USB**, and pick the file.

If it does not open, the reason should be in `\HDD3\Qt\0x000000E7\data\view.log` on the unit.

## Change it

The screen is `qml/main.qml`. Raise `Version` and `VersionName` in `app.conf` for every release, then:

```sh
pip install ziglang==0.17.1
python hello-world/build.py
```

## Licences

The program contains code from [SPAppstore](https://github.com/aaayd/SPAppstore) (PolyForm Noncommercial 1.0.0, so no
commercial use) and the OpenIHU SDK (MIT). Both licences are in the package.
