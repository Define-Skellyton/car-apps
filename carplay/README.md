# CarPlay Large

Shows the iPhone's CarPlay at 748 x 856 instead of the car's own 748 x 480. For Volvo Sensus head units with IHU 3.2 that have
CarPlay already.

It is a changed copy of [CarPlay Full](https://github.com/nis057489/Sensus_Fullscreen_Carplay) and
[CarPlay Core](https://github.com/nis057489/Sensus-CarPlay-Core) by **nis057489**, which were made from
[Lysview](https://github.com/Zephyre195/lysviewv2.0) by **Zephyre195**. They did the hard work. See [what is changed](#what-is-changed).

> [!CAUTION]
> **Unofficial software can permanently damage your car's head unit.** There is no warranty, and you use it at your own risk.
> **This version has not been tried in a car**, only in an emulator with a made-up car. CarPlay Full, which it is made from,
> has run in one car, an XC40 with IHU 3.2. Not affiliated with Volvo or Apple.

## Before you install it

- **The car's CarPlay program has to be one of two builds:** `4971FD1F`, or `0F5D5C05`, which has not been tried in a car with
  this code. With any other build the app says so and changes nothing. You cannot see beforehand which one you have; the app finds out.
- **Uninstall every other app that changes CarPlay**, such as Lysview, Lysview CarPlay or CarPlay Full. Only one can run.
- Do not use it together with the big dwarf of Dwarf Dash while the map on the driver display is on: both use the same place.
- Install it and try it while parked.

## Install it

1. In Homebrew, open **Repositories**, **Add repository**, and type `Define-Skellyton/car-apps@claude/project-thread-nqhvuy`.
   Once this is merged, `Define-Skellyton/car-apps` is enough.
2. Install **CarPlay Large**. Or install `usb/CarPlayL_v0.1.0.vbf` [from a USB stick](../hello-world/README.md#put-it-on-the-car).
3. Unplug the iPhone and restart the head unit.
4. Open **CarPlay Large**, and wait until it says **Connect the iPhone.**
5. Connect the iPhone. CarPlay opens by itself.

After that, open the app and connect the iPhone. The home button leaves full view, and a tap on the tile leads back.

If CarPlay fills only the middle of the screen, unplug the iPhone and connect it again. If it stays small, do steps 3 to 5 again.

## Undo it

Uninstall the app and restart the head unit. The larger size is only in the head unit's memory; no file of the car is changed.

## The iPhone's map on the driver display

An experiment, and **off** until you turn it on in the app. It may stutter, freeze or stop CarPlay, and the head unit may restart.
It does not work with the build `0F5D5C05`. The driver display has to be set to show the car's map, with no route in the car's own
navigation. Unplug the iPhone, choose **On**, then connect it.

## Find out why there are few pictures a second

The app asks the iPhone for 60 pictures a second, but only 31 to 35 came in one run in a car. The log now tells whether the iPhone
sends few, or sends them unevenly.

1. Make a folder named `CarPlay-logs` on a FAT32 USB stick, and put the stick in the car. The app copies its log there and sends it
   nowhere else.
2. While parked, with the driver display's map off, do each of these for half a minute: leave CarPlay still, move the map, scroll a
   long list fast.
3. If you want to compare, do the same with the driver display's map on.
4. Look for the lines with `[speed]` and `[pace]` in the log. Mostly gaps of 17 ms mean 60 a second, 33 ms mean 30.

## What is changed

On 28 December 2026, from CarPlay Full 0.5.1 and CarPlay Core at commit `cfc112a`. In `carplay-core/core/carplay.c`:

- The size is set in the screen that the iPhone is really told about, so it should not stay small after a second connection. The
  idea is from Lysview 2.0 by Zephyre195.
- The size is set again if the car's CarPlay program restarts.
- If that program cannot be opened at once, the app tries up to five times.
- With no iPhone connected, the app looks less often, so it uses less of the processor.
- The log has the `[pace]` lines.

`carplay-core/tests/test_unit.py` has four more stories for this. The app has its own name, number, icon and button colour. The rest is
as it was.

## Build and test it

```sh
pip install ziglang==0.17.1 pillow PySide6 "unicorn>=2"
python carplay/build.py
python carplay/tests/test_page.py
APP_PKG=carplay/build/pkg python carplay/carplay-core/tests/test_unit.py
```

For a release, raise `Version` and `VersionName` in `app.conf`, and run `python carplay/build.py release`.

## Licences

- The app and CarPlay Core are under the [GPL 2.0](LICENSE). All of the source is in this folder. See [NOTICE.txt](NOTICE.txt).
- `carplay-core/ihu/`, the build tools by aaayd, is under the [PolyForm Noncommercial License 1.0.0](carplay-core/ihu/LICENSE.md): no
  commercial use. `carplay-core/ihu/openihu/` is from the OpenIHU SDK, under the [MIT licence](carplay-core/ihu/openihu/LICENSE).
- `carplay-core/third_party/ffmpeg/` is part of FFmpeg 7.1.6, unchanged, under the
  [LGPL 2.1 or later](carplay-core/third_party/ffmpeg/COPYING.LGPLv2.1).

Thanks also to zengchao0215, sls13n, X119 and the OpenIHU contributors.
