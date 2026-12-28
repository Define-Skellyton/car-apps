# Tube

YouTube on the car's screen, played by your own computer at home. For Volvo Sensus head units, while parked.

YouTube's own app cannot run in the car, and its web page needs a newer browser than the car can have. So a Chrome window
at home opens the real YouTube, with its advertisements and your account if you like, and films itself. The car gets the
picture and the sound, and sends your taps back.

**Not tried in a car yet.** It has been tested on one computer (Linux) with a stand-in page in place of YouTube and
Chrome in place of the car. What is open: YouTube's real pages, a Mac or Windows at home, Tailscale, and the car.

## What you need

- A computer that stays on and awake while you watch: Mac, Windows or Linux
- [Google Chrome](https://www.google.com/chrome/) and [Node.js](https://nodejs.org) 20 or newer
- [Tailscale](https://tailscale.com/download), free for personal use. Its *Funnel* gives the computer an address that the
  car can reach. The car lets only `https` on port 443 out, and that is what Funnel uses.
- An upload speed at home of 3 Mbit/s or more. The car uses about 0.75 GB of mobile data an hour.

## At home, once

1. Install the three programs, and sign in to Tailscale.
2. Download this repository (**Code**, **Download ZIP** on GitHub) and unpack it.
3. Open Terminal (on Windows: PowerShell) in its folder `tube/home`.
4. To use your YouTube account, run `node start.mjs --sign-in`, sign in, and quit that Chrome. You can leave this out.
5. Run `node start.mjs`. It opens two Chrome windows and shows an **address** and a **code**.
6. In a second Terminal window, run `tailscale funnel --bg 8765`. The first time it gives a link where you allow Funnel.
   A new address can take ten minutes to work.

On a Mac the command may be `/Applications/Tailscale.app/Contents/MacOS/Tailscale` instead of `tailscale`.

To check it without the car, turn off Wi-Fi on your phone, open `https://` and the address there, and type the code.
Browsing works in any browser. The video needs one that plays HLS, such as Safari on an iPhone.

## In the car, once

1. In Homebrew, add this repository and install **Tube**. Or install `usb/Tube_v0.1.0.vbf` from a USB stick.
2. Open Tube, make it large, type the address and the code, and tap **Connect**.

## Every time

At home, `node start.mjs` has to be running, and both Chrome windows open. They may lie behind others, but not minimised.
In the car, open Tube, search or tap a video, and wait about ten seconds. If the car does not know whether it is parked,
it asks you.

- Taps on the video go to YouTube, for example on **Skip**. They arrive some seconds late.
- **-10 s** and **+10 s** take a few seconds, because the stream begins anew.
- Without a word from the car for three minutes, the video at home stops.

## Who else can get in

With Funnel on, anyone on the internet can reach the program, but it does nothing without the code. Keep the code to
yourself: whoever has it can use that YouTube window. It is in `.tube-for-the-car/code.txt` in your home folder. Delete
that file, and the next start makes a new one. `tailscale funnel reset` closes the way in.

## How it works

| Part | What it does |
|---|---|
| `home/start.mjs` | The server for the car, on this computer only until Funnel is on |
| `home/chrome.mjs` | Starts Chrome with a profile of its own, apart from your everyday one |
| `home/remote.mjs` | Works the YouTube window: pictures of the page to browse, full screen to watch |
| `home/capture.html` | Films the window: H.264, 854 x 480, 1.5 Mbit/s |
| `home/stream.mjs` | Cuts the film into a live HLS stream |
| `web/tube.html` | The car's screen |

`TUBE_VIDEO_KBPS=800 node start.mjs` makes a smaller stream for a weak signal (Mac and Linux).

The browser that shows `tube.html` in the car hides the video while the car moves. Still pictures of the page change only
for a few seconds after a tap.

## Change it

Raise `Version` and `VersionName` in `app.conf`, then `pip install pillow` and `python tube/build.py`.

## Licences

The program in the package is [Supernova](https://github.com/sakramentas/supernova) 0.7.4 (MIT), unchanged, with FFmpeg
(LGPL 2.1 or later) and others. `LICENSE` and `LICENSES.txt` are in the package. Tube has no connection with YouTube,
Google or Volvo.
