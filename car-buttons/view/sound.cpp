/* sound.cpp - having the car's sound.
 *
 * The unit passes next, previous and play only to the app that has the car's sound. So this app asks for it, as a
 * music player does, and plays silence. The radio is quiet meanwhile. As soon as the car gives the sound to somebody
 * else, this app stops and does not ask again until it is told to.
 *
 * All of it goes through the unit's own QtVictoriaIF.dll, loaded while running. The same as in Dwarf Dash
 * (dwarf-dash/view/dash.cpp), without the picture. The functions and what they expect were learnt from
 * Android Auto+ (aaayd) and Supernova (sakramentas); the code is written anew. */
#include "buttons.h"

volatile int sound_state = SOUND_OFF, sound_wanted;

/* ---- whose the sound is ---- */

static volatile int ours;
static void on_other(void *, int) {}
static void on_answer(void *, int yes) { ours = yes & 0xFF; }
static void on_given_back(void *, int) { ours = 0; }

/* the unit's class AbstractQVICIFResourceStatCallBack: a destructor and 13 calls, of which 4 to 6 are about the
 * sound of music. They may come on any thread, the answer to a question mostly before the question returns. */
typedef void (*callback)(void *, int);
static const callback calls[24] = {
  on_other, on_other, on_other, on_other, on_answer, on_given_back, on_answer, on_other,
  on_other, on_other, on_other, on_other, on_other, on_other, on_other, on_other,
  on_other, on_other, on_other, on_other, on_other, on_other, on_other, on_other
};
static const callback *const listener[1] = { calls };

/* ---- the unit's functions. A bool comes back in the low byte only ---- */

static void *(*get_resources)();
static void *(*get_media)();
static int (*listen)(void *, const void *);
static int (*ask_sound)(void *);
static int (*report_stopped)(void *);
static int (*wave_device)(void *, int kind, DWORD *id);

struct WaveFormat { WORD tag, channels; DWORD rate, bytes_per_second; WORD block, bits, extra; };
struct WaveHeader { char *data; DWORD length, recorded, user; volatile DWORD flags; DWORD loops; void *next; DWORD reserved; };
static int (*wave_open)(HANDLE *, DWORD, const WaveFormat *, DWORD, DWORD, DWORD);
static int (*wave_prepare)(HANDLE, WaveHeader *, unsigned);
static int (*wave_unprepare)(HANDLE, WaveHeader *, unsigned);
static int (*wave_write)(HANDLE, WaveHeader *, unsigned);
static int (*wave_reset)(HANDLE);
static int (*wave_close)(HANDLE);

struct Function { void *slot; const wchar_t *name; };

static bool load(const wchar_t *dll, const Function *f, int count)
{
  HANDLE m = LoadLibraryW(dll);
  if (!m) { ihu_log(L"[sound] %s cannot be loaded, error %u", dll, GetLastError()); return false; }
  for (int i = 0; i < count; i++) {
    void *at = (void *)GetProcAddressW(m, f[i].name);
    if (!at) { ihu_log(L"[sound] %s has no %s", dll, f[i].name); return false; }
    *(void **)f[i].slot = at;
  }
  return true;
}

static void *resources, *media;

static bool connect_unit()
{
  static const Function unit[] = {
    { &get_resources, L"?GetInstance@QVICIFResourceStat@@SAPAV1@XZ" },
    { &get_media, L"?GetInstance@QVICIFMedia@@SAPAV1@XZ" },
    { &listen, L"?SetOnEventCallback@QVICIFResourceStat@@QAA_NPAVAbstractQVICIFResourceStatCallBack@@@Z" },
    { &ask_sound, L"?RequestAudioOutputEntertainment@QVICIFResourceStat@@QBA_NXZ" },
    { &report_stopped, L"?ReportStoppedOutEntertainment@QVICIFResourceStat@@QBA_NXZ" },
    { &wave_device, L"?GetWaveDeviceId@QVICIFMedia@@QBA_NW4QVICIF_SOUND_WAVE_DEVICE_TYPE@1@PAK@Z" },
  };
  static const Function wave[] = {
    { &wave_open, L"waveOutOpen" }, { &wave_prepare, L"waveOutPrepareHeader" }, { &wave_unprepare, L"waveOutUnprepareHeader" },
    { &wave_write, L"waveOutWrite" }, { &wave_reset, L"waveOutReset" }, { &wave_close, L"waveOutClose" },
  };
  if (!load(L"QtVictoriaIF.dll", unit, sizeof unit / sizeof *unit) || !load(L"coredll.dll", wave, sizeof wave / sizeof *wave)) return false;
  void *r = get_resources();
  media = get_media();
  if (!r || !media) { ihu_log(L"[sound] the unit has nobody to ask"); return false; }
  if (!(listen(r, listener) & 0xFF)) { ihu_log(L"[sound] the unit does not take our listener"); return false; }
  resources = r;
  ihu_log(L"[sound] connected to the unit");
  return true;
}

/* ---- silence ---- */

enum { RATE = 48000, FRAMES = 4800, BLOCKS = 4, DONE = 1 };     /* 100 ms each */
static short silence[FRAMES * 2];
static WaveHeader header[BLOCKS];

static HANDLE silence_open()
{
  HANDLE out = 0;
  DWORD id = 0xFFFFFFFFu;                                  /* any device */
  int told = wave_device(media, 4 /* of music */, &id) & 0xFF;
  if (!told) id = 0xFFFFFFFFu;
  WaveFormat f = { 1, 2, RATE, RATE * 4, 4, 16, 0 };
  int e = wave_open(&out, id, &f, 0, 0, 0);
  ihu_log(L"[sound] sound device %d: %d (0 is good)", (int)id, e);
  if (e) return 0;
  for (int i = 0; i < BLOCKS; i++) {
    memset(&header[i], 0, sizeof header[i]);
    header[i].data = (char *)silence;
    header[i].length = sizeof silence;
    e = wave_prepare(out, &header[i], sizeof header[i]);
    if (e) {
      ihu_log(L"[sound] waveOutPrepareHeader: %d", e);
      while (i--) wave_unprepare(out, &header[i], sizeof header[i]);
      wave_close(out);
      return 0;
    }
    header[i].flags |= DONE;
  }
  return out;
}

static bool silence_feed(HANDLE out)                       /* hands in again every block that has been played */
{
  for (int i = 0; i < BLOCKS; i++) {
    if (!(header[i].flags & DONE)) continue;
    header[i].flags &= ~(DWORD)DONE;
    int e = wave_write(out, &header[i], sizeof header[i]);
    if (e) { header[i].flags |= DONE; ihu_log(L"[sound] waveOutWrite: %d", e); return false; }
  }
  return true;
}

static void silence_close(HANDLE out)
{
  wave_reset(out);
  for (int i = 0; i < BLOCKS; i++) wave_unprepare(out, &header[i], sizeof header[i]);
  wave_close(out);
}

/* ---- having it ---- */

static int have_it()                                       /* until it is not wanted or not possible any more; the state then */
{
  int accepted = ask_sound(resources) & 0xFF;
  for (int i = 0; i < 40 && !ours; i++) Sleep(25);
  ihu_log(L"[sound] asked for the sound: %d, it is %s", accepted, ours ? L"ours" : L"another's");
  if (!ours) return SOUND_FAILED;

  int end = SOUND_OFF;
  DWORD asked_at = GetTickCount();
  HANDLE out = silence_open();
  if (!out) end = SOUND_FAILED;
  else {
    sound_state = SOUND_OURS;
    for (; sound_wanted; Sleep(20)) {
      if (!ours) { end = SOUND_TAKEN; break; }
      if (!silence_feed(out)) { end = SOUND_FAILED; break; }
      if (GetTickCount() - asked_at > 1000) { asked_at = GetTickCount(); ask_sound(resources); }      /* once a second, as Android Auto+ does to keep it */
    }
    silence_close(out);
  }
  int told = report_stopped(resources) & 0xFF;
  ours = 0;
  ihu_log(L"[sound] ended, state %d, the unit is told: %d", end, told);
  return end;
}

DWORD sound_thread(void *)
{
  bool tried = false;
  for (;; Sleep(50)) {
    if (!sound_wanted) continue;
    sound_state = SOUND_ASKING;
    if (!tried) { tried = true; connect_unit(); }
    int end = resources ? have_it() : SOUND_FAILED;
    if (end != SOUND_OFF) sound_wanted = 0;                /* else it was switched off, and may be wanted again since */
    sound_state = end;
  }
  return 0;
}
