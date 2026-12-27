# Logger

Shows the car's buttons on the centre screen as you press them, and keeps a log of them. For Volvo Sensus head units
(built to run on IHU 3.0 and 3.2).

Next, previous, play / pause and the voice button work in a car with an IHU 3.2 (version 0.1.1). The other buttons, new in
0.2.0, have only been tested in an emulator with a made-up car.

## Use it

Install it as [Hello World](../hello-world/README.md#put-it-on-the-car), or from `usb/Logger_v0.2.0.vbf`. Open it while
parked.

| Button | When it shows |
|---|---|
| Next, previous, play / pause | After you tap **Start**. The car gives these only to the app that has its sound, so the radio is quiet until you tap **Stop**. |
| Voice, on the steering wheel | As soon as the app is open, if its tile says "ready". The button still does its normal job. The method is known not to work in every car. |
| Home, and maybe others | As soon as the app is open. Home has its name, another shows as "Button" and its number. |

The last row reads along with the messages that the car's own programs get about buttons, and changes nothing about them. Which
buttons come that way is not known yet. One that also comes another way, as Next may, shows twice.

### Finding out which button is which

Open the app, press each button once, with about five seconds between, and write down the order. Then tap **Log** and
**Copy to USB**. Besides `Logger.csv` the stick then has `Logger-signals.csv`: a sample of all messages between the car's programs
in that time, a few numbers of each. A button that shows nowhere on the screen can often be found there.

## The log

Tap **Log** for the newest 200 presses, with date and time by the car's clock. It stays when the app is closed, and only grows
while the app runs. **Copy to USB** puts it on a USB stick as `Logger.csv`, which opens in Excel or Numbers.
**Clear**, tapped twice, empties both files. On the unit it is `\HDD3\Qt\0x000000E9\data\buttons.csv`, at most 128 kB: then the older half goes.

If a button does not show, `view.log` in the same folder may say why: `[sound]`, `[voice]`, `[panel]` and `[buttons]`.

## Change it

- `qml/main.qml`: the screen.
- `view/buttons.cpp`: takes the key presses. `view/voice.cpp`: the voice button.
  `view/panel.cpp`: the messages between the car's programs. `view/sound.cpp`: having the car's sound.
  `view/log.cpp`: the log.

Raise `Version` and `VersionName` in `app.conf` for every release, then:

```sh
pip install ziglang==0.17.1
python logger/build.py
```

## Licences

The program contains code from [SPAppstore](https://github.com/aaayd/SPAppstore) (PolyForm Noncommercial 1.0.0, so no
commercial use) and the OpenIHU SDK (MIT). Both licences are in the package. How the car is asked was learnt from
[Android Auto+](https://github.com/aaayd/SensusAndroidAutoPlus) and [Supernova](https://github.com/sakramentas/supernova);
the messages about buttons from [ce-touch-console](https://github.com/sls13n/sensus-ihu). No code of theirs is in here.
