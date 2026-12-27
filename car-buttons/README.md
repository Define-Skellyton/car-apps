# Car Buttons

Shows the car's buttons on the centre screen as you press them, and keeps a log of them. For Volvo Sensus head units
(built to run on IHU 3.0 and 3.2).

**Not tried in a car yet.** Tested in an emulator with a made-up car only.

## Use it

Install it as [Hello World](../hello-world/README.md#put-it-on-the-car), or from `usb/CarButto_v0.1.0.vbf`. Open it while
parked.

| Button | When it shows |
|---|---|
| Next, previous, play / pause | After you tap **Start**. The car gives these only to the app that has its sound, so the radio is quiet until you tap **Stop**. |
| Voice, on the steering wheel | As soon as the app is open, if its tile says "ready". The button still does its normal job. The method is known not to work in every car. |

The car gives apps no way that is known to see the others, such as volume, home, cruise control or the lights. A button that does
reach the app but is not known to it shows as "Unknown" with its code.

## The log

Tap **Log** for the newest 200 presses, with date and time by the car's clock. It stays when the app is closed, and only grows
while the app runs. **Copy to USB** puts it on a USB stick as `CarButtons-log.csv`, which opens in Excel or Numbers.
**Clear**, tapped twice, empties it. On the unit it is `\HDD3\Qt\0x000000E9\data\buttons.csv`, at most 128 kB: then the older half goes.

If a button does not show, `view.log` in the same folder may say why: `[sound]`, `[voice]` and `[buttons]`.

## Change it

- `qml/main.qml`: the screen.
- `view/buttons.cpp`: takes the key presses. `view/voice.cpp`: the voice button. `view/sound.cpp`: having the car's sound.
  `view/log.cpp`: the log.

Raise `Version` and `VersionName` in `app.conf` for every release, then:

```sh
pip install ziglang==0.17.1
python car-buttons/build.py
```

## Licences

The program contains code from [SPAppstore](https://github.com/aaayd/SPAppstore) (PolyForm Noncommercial 1.0.0, so no
commercial use) and the OpenIHU SDK (MIT). Both licences are in the package. How the car is asked was learnt from
[Android Auto+](https://github.com/aaayd/SensusAndroidAutoPlus) and [Supernova](https://github.com/sakramentas/supernova);
no code of theirs is in here.
