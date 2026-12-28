# How it works

All of this was read out of the programs of one IHU 3.2, and the numbers were measured in one car. The addresses are for the `DiPO.exe`
with the checksum `4971FD1F`; those of `0F5D5C05` are in `BUILDS`. The code is the reference: [core/carplay.c](../core/carplay.c), [core/video.c](../core/video.c).

## Who does what in the car

| | |
|---|---|
| `DiPO.exe`, with `DipoClient.dll` | talks to the iPhone, always loaded at `0x10000` |
| `DIPOQUEUEMEM` | shared memory with the H.264 stream, "the ring" |
| the car's player | takes the pictures from the ring, with a decoder that is set up for 748 × 480 |
| the menu | tells `DiPO.exe` with one call what is on the screen |

The core replaces none of them. It works on the memory of `DiPO.exe` with `ReadProcessMemory` and `WriteProcessMemory`.

## Before anything is written

`known()` reads the code from `0x1E000` to `0x38000` and makes a checksum of it (FNV-1a over 32-bit words). Two builds are known: `4971FD1F`, and
`0F5D5C05`, whose places are all `0x10` lower (found by zengchao0215 for Lysview). The code also has to use each of our places. If it is another one, nothing is
written, and `carplay_link` is `LINK_OTHER`. Then `alone()` takes the name `CarPlayCoreOwner`, so that only one app does all this.

## 1. The larger picture, and 60 a second

At `0xD038C` is a pointer to the client, and from there:

| From the client | What |
|---|---|
| `+0x3C`, then `+0x60` | the settings: width, height, both in millimetres, features, pictures a second |
| `+0x2C`, then `+0x18` | what each further iPhone is told: width, height, both in millimetres |
| `+0x2C`, then `+0x10` | what each further iPhone is told: pictures a second |

The first iPhone after a start of the head unit is told the settings, which are then noted down for all that follow. So both have to be
written, and before the iPhone connects. The core writes 748 × 856 pixels, 134 × 153 mm and 60 pictures a second. The settings also scale
touches, so they always have to fit the iPhone that is connected at the moment.

How many pictures really come is up to the iPhone.

## 2. Getting the picture

The iPhone sends video only while CarPlay is on the screen. The menu says so with a call through shared memory
(`UI_FUNCDB_QUEUE_FUNCTION_nn`, a lock and two events), and `say()` makes the same call. After its answer `DiPO.exe` waits for the first
event once more, **without a limit**. Whoever makes this call has to set that event again, or the car has no CarPlay any more until it restarts.

An iPhone that is still connecting (3 at `SESSION`, connected is 4) is not asked. Even after that, its first word is that the car has the screen. If
the core has asked before that, `DiPO.exe` takes back what the core has noted, and the menu switches to the car's own CarPlay page, which ends the
app. `DiPO.exe` writes 0, 1 or 2 at `INPUT + 0x40` with each such word, so the core puts a 3 there while the iPhone connects, and asks once that is
gone: not before one second, and after five in any case.

Before the call, `take()` notes the screen as the phone's already. Then `DiPO.exe` asks the iPhone, but does not ask the menu to switch to
the car's own CarPlay page, which would end the app.

When the menu says something else (camera, call, message), the screen is the car's. The core waits, and asks again afterwards.

Who has the screen is one state, `phase` in `core/carplay.c`: `IDLE` → `CONNECTING` → `WAITING` → `OURS` → `LENT` → `WAITING`. `LENT` is the camera, a call or a
dark screen. What leads from one to the next is what `DiPO.exe` has noted, which stays until the menu's next word. `DiPO.exe` gives no signal that
the core could wait for without taking it from the car, so the core looks every 4 ms whether the menu has made a call, and then reads what is noted; no step depends on how soon it sees it.

At the end of the camera or a call the menu sometimes says "CarPlay", though another app was there before. `DiPO.exe` then notes the screen as
the car's, asks the iPhone, and has the menu switch to the car's own CarPlay page as soon as the iPhone answers. This ended the app in 2 of 5
times in a car. It cannot be put right after that word without a race against the iPhone's answer. So it is done before: `DiPO.exe` passes over
a word that equals the one at `STATUS`, and the core notes "CarPlay" there while the camera still has the screen. The menu's "CarPlay" then
does nothing but set the mark at `INPUT + 0x38`. The core sees the mark, says "other", which gives the screen to the car, and asks as ever.

## 3. The ring

A record is its length, its data, and zeros up to a multiple of 4. Each picture is two records: 8 bytes of time, then H.264 in which each
unit has its length in front.

The core reads along without taking anything out. But the decoder of the car's player fails with a picture larger than 748 × 480. So `guard()`,
a thread that is more urgent than the player, takes large pictures out before the player sees them. The player then goes on waiting for its
first picture. Pictures in the car's own size are left to it.

## 4. Decoding and drawing

* The decoder is the car's: Renesas OpenMAX IL, `libomxr_core.dll`, component `OMX.RENESAS.VIDEO.DECODER.H264`.
* **Redraw on arrival.** Each decoded picture calls `video_came`. The example passes a queued Qt signal on to the window's thread, one at a time.
  There is no timer in between.
* **Copying.** The decoder's memory is slow to read. `copy_large()` reads 64 bytes with each access. As this may differ between head units,
  the first 60 pictures are copied in both ways in turn, and the faster way is kept.
* **Skipping.** If a newer picture has come out of the decoder already, the older one is not copied at all.
* **Three textures in turn.** The graphics may still be reading the last picture when the next one is written over it. Whether turns are faster is
  tried out with the first 480 pictures, and the faster way is kept. The `[draw]` lines of the log say how long each step takes. In a car all of them took 12 to 13 ms a picture, so shared memory (below) took their place.
* **Colours** are converted by the graphics chip, from two textures (brightness, and colour in pairs).
* **Anti-aliasing** is off in the example, as it costs a lot of drawing. If no picture was drawn at the last start, it is on again.

The unit's libraries take `float` arguments in other registers than this compiler puts them. So no function that takes a `float` is called.

Measured in the car:

| | |
|---|---|
| 748 × 856, before the faster copy, and with anti-aliasing on | 30 to 53 pictures a second came, about 30 were drawn, the decoder's queue was nearly empty |
| copying 30 pictures at 748 × 480 | 218 ms in the usual way, 135 ms with 64 bytes at a time |
| a touch, from the finger to `DiPO.exe` | 15 ms (median) |

The log has these numbers for every run, in the lines with `[speed]`, `[delay]` and `[video]`.

## 5. Touches

`DiPO.exe` gets all touches itself and keeps the last 60. It passes on those of the finger that it is told, counted from the corner of the
picture's place. So the core

* writes where the picture is (`0xD03AC`, then `+0xC`, and in the touch thread `+0xF0`),
* reads the kept touches, to find the finger that belongs to the press your page was told of, and
* names it with `IPI_DiPO::NotifyTouchEvent` of `IPILib.dll`.

The head unit does not tell the page of every swipe. So a swipe that begins on the picture is passed on without that. A tap that the page did not hear of is never passed on: it may
have been for something of the car's on top of the picture.

The times of the touches are 16 bits long and begin anew every 65.5 seconds. `whole()` takes care of that.

In the tile nothing is passed on, see the open questions.

### Shared memory

Handing a picture over to OpenGL (`glTexSubImage2D`) is a copy on Qt's drawing thread: 15 to 19 ms of each picture in a car, beside the map. So
`shared.c` takes four pieces of memory from the unit's `GraphicsLib.dll` and has the unit's EGL make images of them (`eglCreateImageKHR` with a native
pixmap: width, height, format, address; the format is 2 for four bytes a dot, though `GraphicsLib.dll` says 0). The decoder's pictures are copied there once, and the graphics read them from there. A dot of such a texture is four bytes of the picture side
by side, and a shader of its own takes them apart.

Nobody has described this for the unit, so it has to prove itself. Test pictures are drawn unseen and every dot is compared. Then it is timed beside the
other way, and stays only if it is faster (`data\share-good`, `share-bad`). If a start ends badly twice while it is new, it is not used again.
With the format that `GraphicsLib.dll` says, a car found every dot wrong and went on in the other way. With 2 (0.3.4)
every dot was right, and a picture took 2.9 ms of the drawing thread instead of 13.3.

**Without any copy.** Once shared memory is known to be good, the decoder is asked for three more output buffers than it needs, and the graphics get
textures of these buffers themselves. One decoded picture is held back and tried out unseen: 16 rows of it, as the graphics read them, against what the
processor reads. If they are the same, pictures are drawn straight from the decoder's memory. A buffer goes back to the decoder only when it
is neither the newest picture, nor the one on the screen, nor the one before that; and before the decoder closes, the graphics let go of all of them.
If anything of this fails, it stays with shared memory (`data\direct-good`, `direct-bad`, and two bad ends as above). In a car it was right at the
first try (0.3.5).

**Nothing kept back.** By itself the unit's decoder sorts pictures, and so gives each one out only when the next has come: in a car 17 ms and one more
picture's time after it came, and after a pause up to a second. The iPhone's pictures come in the order in which they are shown, so the decoder is told not to
sort (`OMX.RENESAS.INDEX.PARAM.VIDEO.REORDER`, 7F004000, read out of its `libomxr_mc_vdcmn.dll`). In a car (0.3.6) a picture was then decoded 11 to 15 ms after it came, not 35 to 57, and on the screen after 17 to 24.

## 6. The map on the driver display

Off until an app calls `dim_map()`. From [Lysview 2.0](https://github.com/Zephyre195/lysviewv2.0) by Zephyre195, whose author has run it in a car. With
the changes below it has run in an XC40 too.

* **Asking for it** (`inside.c`, `map.c`). An iPhone draws a map of its own for a car's instrument cluster if the car names a second screen when it
  connects. The car's `DipoClient.dll` does not, so a piece of code is put into `DiPO.exe`'s memory, and two pointers in the library's server, which
  it calls on the way, lead there. It adds the second screen, answers the iPhone's request for stream 111, reads that, has the library's own functions
  decrypt it, and puts it into a ring. Before this, 42 places of the library are compared by a checksum (`9962823B`).
* **Decoding** (`map_video.c`, `h264/`): on the processor, with FFmpeg's decoder, so that the video chip is CarPlay's alone. `dim_way(1)` has the chip do it.
* **Drawing** (`display.c`). The driver display's map is a layer of the unit's display chip. Its two addresses are led to memory of our own, and
  back at the end. The car goes on drawing its map, unseen.

**No picture may be left out.** The iPhone sends one whole picture by itself, the first. If it is gone, as when the app is opened while the iPhone is
connected, `ask_for_key()` in `map.c` asks for another with `forceKeyFrame`. The screen's `uuid` has to be in `params`: beside the type, as
Lysview 2.0 has it, the iPhone sends one of the middle screen, and CarPlay ended with that in a car
([reported here](https://github.com/Zephyre195/lysviewv2.0/issues/1)). It is asked three times at most, and never again if the middle screen's comes
or CarPlay ends. In a car the picture came 0.1 seconds after it was asked for.

**Only one route.** `carplay_route` says who guides one: the iPhone or the car's own navigation. The one that starts ends the other's: DiPO.exe
tells the iPhone (`notifyRouteGuideStatus`). So the driver display has to show the car's map, without a route in it. For that the car has a setting: **Settings**, **My Car**, **Displays**,
**Driver Display Information**, **Show Map**. Without it the map is there only while the car itself guides, and goes when the iPhone begins to.

**The middle screen comes first.** It is still asked for at 60 a second (Lysview goes down to 30), and the map's threads are less urgent than all of
its own. When ten of its pictures wait for the decoder for a tenth of a second, or two times five seconds in a row are bad (`dim_watch`), the map is not
drawn any more. If that does not help, it is not decoded either, until the iPhone's next connection.

The log says every five seconds how many pictures of the map came and were drawn, and what that took (`[map] a second: ...`).

With the `DiPO.exe` `0F5D5C05` there is no map: where it has the library's address is not known (`places.ui`).

## Another DiPO.exe

For another version, these have to be found again, and a row with its checksum added to `BUILDS`:

* the addresses in `places` of `carplay.c`, and the offsets behind them,
* the numbers of what the menu says (`SAID_...`) and of the screen's owner (`OWNER_...`),
* the form of the ring (`magic`) and of the call's queue (`QUEUE_ROOM`).

**Do not just change the checksum.** With wrong addresses this writes into the memory of a running program of the car.

## Open questions

* **The size after an update.** When the app was updated in the running car, the iPhone stayed at 748 × 480, even after it was connected again
  and although 748 × 856 was in the memory. A restart of the head unit without the iPhone helps: open the app, then connect the iPhone.
* **Drawn pictures.** Why only about 30 a second were drawn, although more were decoded.
* **Touches in the tile.** Passing them on works: the picture's place is then the tile's, moved up by the rows that are not shown. But the head
  unit gets the same swipes and turns the pages of its home screen with them, so both move (tried in a car). A way to keep the swipes from the
  head unit is not known. Taps alone could be passed on, with a button for full view: `screen_hole` leaves a place for one.
* **Another size while connected.** `DipoClient.dll` shows no sign of a way to do it.
