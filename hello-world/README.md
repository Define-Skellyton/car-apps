# Hello World

Shows "Hello World" when you open it. For Volvo Sensus head units (built to run on IHU 3.0 and 3.2).
Version 1.0.0 worked in a car. Full screen, new in 1.1.0, has only been tested in an emulator.

## Put it on the car

In Homebrew (SPAppstore), while parked: **Repositories**, **Add repository**, type `Define-Skellyton/car-apps`, then
install Hello World from the list of apps. This needs the repository to be public on GitHub.

Or from a USB stick, with Homebrew 1.0.4 or later:

1. Copy `usb/HelloWor_v1.1.0.vbf` into a folder on a FAT32 stick, such as `apps/`. In the stick's root, the car's own
   software download would offer to install it.
2. While parked, open Homebrew, then **Repositories**, **Install from USB**, and pick the file.

If it does not open, the reason should be in `\HDD3\Qt\0x000000E7\data\view.log` on the unit.

## Full screen

It goes full screen a second after it is opened. Made small, it stays small until you tap it. In `qml/main.qml`:

- `fullScreenAsked()` asks the unit for full screen, from a button for example.
- `layoutState` tells what the unit gave: 3 on the home screen, 4 full screen.
- `safeX`, `safeY`, `safeWidth` and `safeHeight` are the place to draw in: 748 x 856 of the 768 x 1024 screen in full screen.

## Change it

The screen is `qml/main.qml`. Raise `Version` and `VersionName` in `app.conf` for every release, then:

```sh
pip install ziglang==0.17.1
python hello-world/build.py
```

## Licences

The program contains code from [SPAppstore](https://github.com/aaayd/SPAppstore) (PolyForm Noncommercial 1.0.0, so no
commercial use) and the OpenIHU SDK (MIT). Both licences are in the package.
