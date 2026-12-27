# Restart

Restarts the head unit when you hold a button for two seconds. For Volvo Sensus head units (built to run on IHU 3.0 and 3.2).

**Not tried in a car yet.** In an emulator it makes the right request, but whether a real unit accepts it is not known.

## Use it

Install it as [Hello World](../hello-world/README.md#put-it-on-the-car), or from `usb/Restart_v0.1.0.vbf`. Only use it while
parked: the screen, sound and camera are off until the unit is back.

A tap does nothing, and neither does opening the app. Letting go early or sliding off the button cancels.

If the unit refuses, the app says so and shows the unit's two answers. With a USB stick plugged in, it also puts `Restart.log`
on it, which lists the power states that the unit does know.

Without the app: hold the home button below the screen until the Volvo logo shows.

## How it asks

`view/restart.cpp` asks the power manager: `SetSystemPowerState(NULL, POWER_STATE_RESET, POWER_FORCE)`, and if that is refused,
the same for the state named `reboot`. SPAppstore's own attempt was
[refused by an IHU 3.2](https://github.com/aaayd/SPAppstore/blob/main/docs/the-unit.md#reboot--not-working-yet). It gave the name
`reset`, and with a name the flag is ignored
([Microsoft](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ee497735(v=winembedded.60))).

## Change it

The screen is `qml/main.qml`; `holdTime` is how long to hold. Raise `Version` and `VersionName` in `app.conf` for every release, then:

```sh
pip install ziglang==0.17.1
python restart/build.py
```

## Licences

The program contains code from [SPAppstore](https://github.com/aaayd/SPAppstore) (PolyForm Noncommercial 1.0.0, so no
commercial use) and the OpenIHU SDK (MIT). Both licences are in the package.
