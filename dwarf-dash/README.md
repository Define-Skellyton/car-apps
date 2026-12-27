# Dwarf Dash

Shows a dwarf on the driver display, the one behind the steering wheel. For Volvo Sensus head units with IHU 3.2 and the
12.3-inch driver display. Use it while parked.

- **Small**, about 100 x 100 points, where the album cover goes. Worked in a car (0.3.0).
- **Big**, in the place of the navigation's map: about 460 x 370 points are free of the gauges. Not tried in a car yet,
  only in an emulator with a made-up car.

## Use it

In Homebrew (SPAppstore), while parked: **Repositories**, **Add repository**, type `Define-Skellyton/car-apps@dwarf`, then
install Dwarf Dash. Or install `usb/DwarfDas_v0.4.0.vbf` [from a USB stick](../hello-world/README.md#put-it-on-the-car).

**Big:** set the driver display to show the map, then tap **Show big dwarf**. The radio goes on. The app paints into the
memory that the navigation draws its map in, and again whenever the navigation has drawn over it, so it may flicker. **Hide
big dwarf** puts back what was there. If the app is closed without that, the dwarf stays until the navigation draws again or
the unit restarts.

**Small:** set the driver display to show what is playing, then tap **Show small dwarf**. The car shows a picture there only
for the app that has its sound, so the app takes the sound and plays silence. Hide it, or choose the radio, to end it.

The small line under the message says how each step went. The numbers after "big NO": 1 the unit lacks a function, 2 the
picture cannot be read, 3 the display has another size, 4 its memory cannot be written, 5 no memory. The lines with `[dash]`
and `[big]` in `\HDD3\Qt\0x000000E8\data\view.log` on the unit say more.

## Change it

- The dwarf is `art/dwarf.svg`. `python dwarf-dash/art/make-pictures.py` makes everything in `assets/` from it.
- The centre screen is `qml/main.qml`, the small dwarf `view/dash.cpp`, the big one `view/big.cpp`.

Raise `Version` and `VersionName` in `app.conf` for every release, then:

```sh
pip install ziglang==0.17.1
python dwarf-dash/build.py
```

## Licences

The program contains code from [SPAppstore](https://github.com/aaayd/SPAppstore) (PolyForm Noncommercial 1.0.0, so no
commercial use) and the OpenIHU SDK (MIT). Both licences are in the package. How the car is asked was learnt from
[Android Auto+](https://github.com/aaayd/SensusAndroidAutoPlus), [Supernova](https://github.com/sakramentas/supernova) and
[SensusCarPlay](https://github.com/klusekP/SensusCarPlay-Source); no code of theirs is in here.
