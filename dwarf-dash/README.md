# Dwarf Dash

Shows a dwarf on the driver display, the one behind the steering wheel. For Volvo Sensus head units with IHU 3.2 and the
12.3-inch driver display. An 8-inch display and an IHU 3.0 show the name only, without the picture.

**Not tried in a car yet.** Tested in an emulator with a made-up car only.

## Use it

In Homebrew (SPAppstore), while parked: **Repositories**, **Add repository**, type `Define-Skellyton/car-apps@dwarf`, then
install Dwarf Dash. Or install `usb/DwarfDas_v0.3.0.vbf` [from a USB stick](../hello-world/README.md#put-it-on-the-car).

Open it, and it goes full screen on the centre screen after a second. Tap **Show the dwarf**. The driver display has to show what is playing, not the map.

The car shows a picture there only for the app that has its sound. So the app takes the sound, plays silence, and hands the
dwarf over as if it were an album cover. The radio is quiet meanwhile. Tap **Hide the dwarf**, or choose the radio, to end it.

If nothing shows, the small line under the message says which step failed. The lines with `[dash]` in `\HDD3\Qt\0x000000E8\data\view.log` on the unit say more.

## Change it

- The picture is `assets/dwarf.png`, 200 x 200 points and at most 150 kB; the car makes it about 100 x 100. It was drawn as
  `art/dwarf.svg`. `assets/dwarf_big.png` is the one on the centre screen.
- The screen is `qml/main.qml`, the driver display `view/dash.cpp`.

Raise `Version` and `VersionName` in `app.conf` for every release, then:

```sh
pip install ziglang==0.17.1
python dwarf-dash/build.py
```

## Licences

The program contains code from [SPAppstore](https://github.com/aaayd/SPAppstore) (PolyForm Noncommercial 1.0.0, so no
commercial use) and the OpenIHU SDK (MIT). Both licences are in the package. How the car is asked was learnt from
[Android Auto+](https://github.com/aaayd/SensusAndroidAutoPlus) and [Supernova](https://github.com/sakramentas/supernova);
no code of theirs is in here.
