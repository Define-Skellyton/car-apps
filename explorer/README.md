# Explorer

Lists the names of the functions in the head unit's own software libraries and puts the lists on a USB stick. They show what
the car's software can be asked for, which is where a new app begins. For Volvo Sensus head units (built to run on IHU 3.0 and 3.2).

**Not tried in a car yet**, only in an emulator with a made-up car.

## Use it

Install it as [Hello World](../hello-world/README.md#put-it-on-the-car), or from `usb/Explorer_v0.1.0.vbf`. While parked, plug in
a USB stick, open Explorer and tap **Start**. When it says so, the stick has:

| File | What is in it |
|---|---|
| `Explorer-functions.csv` | Library, function, and the topic that its name hints at. Qt's own functions are left out |
| `Explorer-libraries.csv` | Every library found, how it was read, and how many functions it has |
| `Explorer-programs.csv` | The programs that run, and which libraries each has loaded |
| `Explorer.log` | What went wrong, if anything did |

The numbers on the screen count names with a word like "speed" in them. That is a hint: "speed" can also be that of a fan.
Without a stick the lists stay on the unit, and **Copy to USB** copies them later.

## What it does to the unit

It calls none of the functions that it finds and changes no file but its own, in `\HDD3\Qt\0x000000EB\data`. Most libraries are read as files.
Those in the unit's ROM cannot be, so they are read from memory. If one is not loaded yet, it is loaded for that: four that other
apps use too in the normal way, all others only as data, so that nothing in them runs. If the app ends while it does that, it
leaves that library out the next time.

## Change it

- `qml/main.qml`: the screen.
- `view/explore.cpp`: the search, the topics and the lists. `view/images.cpp`: getting at a library.
  `view/exports.cpp`: reading its table of functions. `view/explorer.cpp`: between the search and the screen.

Raise `Version` and `VersionName` in `app.conf` for every release, then:

```sh
pip install ziglang==0.17.1
python explorer/build.py
```

## Licences

The program contains code from [SPAppstore](https://github.com/aaayd/SPAppstore) (PolyForm Noncommercial 1.0.0, so no
commercial use) and the OpenIHU SDK (MIT). Both licences are in the package.
