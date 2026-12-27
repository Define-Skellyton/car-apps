/* dash.cpp - the small picture on the driver display, and what the QML has to do with both.
 *
 * The unit has a call for "what is playing now": four lines of text and the path of a picture. The driver
 * display shows them for the app that has the car's sound. So to show a picture, this app asks for the
 * sound, as a music player does, plays silence, and gives the picture as its album cover. The radio is
 * quiet meanwhile. As soon as the car gives the sound to somebody else, this app stops and does not ask again.
 *
 * All of it goes through the unit's own QtVictoriaIF.dll, loaded while running. The functions and what they
 * expect were learnt from Android Auto+ (aaayd) and Supernova (sakramentas); the code is written anew.
 * On an 8-inch driver display, and on an IHU 3.0, the unit shows the text but no picture. */
#include "dash.h"

enum { HIDDEN, STARTING, SHOWN, TAKEN, FAILED };           /* dashState in qml/main.qml */
static volatile int state = HIDDEN, wanted;

/* How each step went, for the small print on the screen: a car has no easier way to tell. -1: not tried */
enum { UNIT, SOUND, SPEAKER, PICTURE, STEPS };
static const char *const step_names[STEPS] = { "stepUnit", "stepSound", "stepSpeaker", "stepPicture" };
static volatile int step[STEPS] = { -1, -1, -1, -1 };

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

struct Text { const char *p; unsigned n; };                /* QVICIF_Common_String, handed over by address */

static void *(*get_resources)();
static void *(*get_media)();
static void *(*get_display)();
static int (*listen)(void *, const void *);
static int (*ask_sound)(void *);
static int (*report_stopped)(void *);
static int (*wave_device)(void *, int kind, DWORD *id);
static void (*display_begin)(void *);
static int (*display_show)(void *, const Text *, const Text *, const Text *, const Text *, const Text *picture);

struct WaveFormat { WORD tag, channels; DWORD rate, bytes_per_second; WORD block, bits, extra; };
struct WaveHeader { char *data; DWORD length, recorded, user; volatile DWORD flags; DWORD loops; void *next; DWORD reserved; };
static int (*wave_open)(HANDLE *, DWORD, const WaveFormat *, DWORD, DWORD, DWORD);
static int (*wave_prepare)(HANDLE, WaveHeader *, unsigned);
static int (*wave_unprepare)(HANDLE, WaveHeader *, unsigned);
static int (*wave_write)(HANDLE, WaveHeader *, unsigned);
static int (*wave_reset)(HANDLE);
static int (*wave_close)(HANDLE);

bool load(const wchar_t *dll, const Function *f, int count)
{
  HANDLE m = LoadLibraryW(dll);
  if (!m) { ihu_log(L"[dash] %s cannot be loaded, error %u", dll, GetLastError()); return false; }
  for (int i = 0; i < count; i++) {
    void *at = (void *)GetProcAddressW(m, f[i].name);
    if (!at) { ihu_log(L"[dash] %s has no %s", dll, f[i].name); return false; }
    *(void **)f[i].slot = at;
  }
  return true;
}

static void *resources, *media, *display;

static bool connect_unit()
{
  static const Function unit[] = {
    { &get_resources, L"?GetInstance@QVICIFResourceStat@@SAPAV1@XZ" },
    { &get_media, L"?GetInstance@QVICIFMedia@@SAPAV1@XZ" },
    { &get_display, L"?GetInstance@QVICIFBuiltInDIM@@SAPAV1@XZ" },
    { &listen, L"?SetOnEventCallback@QVICIFResourceStat@@QAA_NPAVAbstractQVICIFResourceStatCallBack@@@Z" },
    { &ask_sound, L"?RequestAudioOutputEntertainment@QVICIFResourceStat@@QBA_NXZ" },
    { &report_stopped, L"?ReportStoppedOutEntertainment@QVICIFResourceStat@@QBA_NXZ" },
    { &wave_device, L"?GetWaveDeviceId@QVICIFMedia@@QBA_NW4QVICIF_SOUND_WAVE_DEVICE_TYPE@1@PAK@Z" },
    { &display_begin, L"?Initialize@QVICIFBuiltInDIM@@QAAXXZ" },
    { &display_show, L"?RequestSetNowPlayingInfo@QVICIFBuiltInDIM@@QBA_NUQVICIF_Common_String@@0000@Z" },
  };
  static const Function wave[] = {
    { &wave_open, L"waveOutOpen" }, { &wave_prepare, L"waveOutPrepareHeader" }, { &wave_unprepare, L"waveOutUnprepareHeader" },
    { &wave_write, L"waveOutWrite" }, { &wave_reset, L"waveOutReset" }, { &wave_close, L"waveOutClose" },
  };
  if (!load(L"QtVictoriaIF.dll", unit, sizeof unit / sizeof *unit) || !load(L"coredll.dll", wave, sizeof wave / sizeof *wave)) return false;
  void *r = get_resources();
  media = get_media();
  display = get_display();
  if (!r || !media || !display) { ihu_log(L"[dash] the unit has nobody to ask"); return false; }
  if (!(listen(r, listener) & 0xFF)) { ihu_log(L"[dash] the unit does not take our listener"); return false; }
  display_begin(display);
  resources = r;
  ihu_log(L"[dash] connected to the unit");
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
  ihu_log(L"[dash] sound device %d: %d (0 is good)", (int)id, e);
  step[SPEAKER] = e;
  if (e) return 0;
  for (int i = 0; i < BLOCKS; i++) {
    memset(&header[i], 0, sizeof header[i]);
    header[i].data = (char *)silence;
    header[i].length = sizeof silence;
    e = wave_prepare(out, &header[i], sizeof header[i]);
    if (e) {
      ihu_log(L"[dash] waveOutPrepareHeader: %d", e);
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
    if (e) { header[i].flags |= DONE; ihu_log(L"[dash] waveOutWrite: %d", e); return false; }
  }
  return true;
}

static void silence_close(HANDLE out)
{
  wave_reset(out);
  for (int i = 0; i < BLOCKS; i++) wave_unprepare(out, &header[i], sizeof header[i]);
  wave_close(out);
}

/* ---- showing ---- */

static char picture[300];                                  /* the path of dwarf.png, in plain letters */

/* The 0 at the end counts: the unit copies that many bytes and then reads on to a 0. */
static Text text_of(const char *s) { Text t = { s, (unsigned)strlen(s) }; if (t.n) t.n++; return t; }

static bool show(bool on)
{
  Text name = text_of(on ? "Dwarf Dash" : ""), maker = text_of(on ? "Dwarf Dash" : ""), album = text_of(on ? "Driver display" : ""), title = text_of(on ? "Dwarf" : ""), path = text_of(on ? picture : "");
  int ok = display_show(display, &name, &maker, &album, &title, &path) & 0xFF;
  ihu_log(L"[dash] picture %s: %s", on ? L"given" : L"cleared", ok ? L"taken" : L"refused");
  return ok != 0;
}

static int run()                                           /* until it is not wanted or not possible any more; the state then */
{
  int accepted = ask_sound(resources) & 0xFF;
  for (int i = 0; i < 40 && !ours; i++) Sleep(25);
  ihu_log(L"[dash] asked for the sound: %d, it is %s", accepted, ours ? L"ours" : L"another's");
  step[SOUND] = ours != 0;
  if (!ours) return FAILED;

  int end = HIDDEN, given = 0, refused = 0;
  DWORD given_at = 0, asked_at = GetTickCount();
  HANDLE out = silence_open();
  if (!out) end = FAILED;
  else for (;;) {
    if (!ours) { end = TAKEN; break; }
    if (!wanted) break;
    if (!silence_feed(out)) { end = FAILED; break; }
    DWORD now = GetTickCount();
    /* The unit drops what it is given while it is busy, without a word, and the display may be off and come on later: so it is
     * given twice at first, and then every ten seconds. */
    if (!given_at || now - given_at > (given < 2 ? 3000u : 10000u)) {
      given_at = now | 1;
      bool taken = show(true);
      step[PICTURE] = taken;
      if (taken) { given++; refused = 0; state = SHOWN; }
      else if (++refused == 3) { end = FAILED; break; }
    }
    if (now - asked_at > 1000 && ours) { asked_at = now; ask_sound(resources); }      /* once a second, as Android Auto+ does to keep it */
    Sleep(20);
  }
  if (out) silence_close(out);
  if (end != TAKEN) show(false);
  int told = report_stopped(resources) & 0xFF;
  ours = 0;
  ihu_log(L"[dash] ended, state %d, the unit is told: %d", end, told);
  return end;
}

static DWORD dash_thread(void *)
{
  bool tried = false;
  for (;; Sleep(50)) {
    if (!wanted) { if (state == SHOWN || state == STARTING) state = HIDDEN; continue; }
    state = STARTING;
    if (!tried) { tried = true; step[UNIT] = connect_unit(); }
    step[SOUND] = step[SPEAKER] = step[PICTURE] = -1;
    int end = resources ? run() : FAILED;
    if (end != HIDDEN) wanted = 0;                         /* else it was hidden, and may have been asked for again since */
    state = end;
  }
  return 0;
}

/* ---- between the QML and the thread: an object with four slots, its meta-object written out by hand as in shell.cpp ---- */

static const struct { QByteArrayData data[6]; char chars[48]; } dash_strings = {
  { { -1, 8, 0, 6 * 16 - 0 * 16 + 0 },                     /* 0 "DashLink" */
    { -1, 6, 0, 6 * 16 - 1 * 16 + 9 },                     /* 1 "onShow" */
    { -1, 0, 0, 6 * 16 - 2 * 16 + 16 },                    /* 2 "" */
    { -1, 6, 0, 6 * 16 - 3 * 16 + 17 },                    /* 3 "onHide" */
    { -1, 9, 0, 6 * 16 - 4 * 16 + 24 },                    /* 4 "onBigShow" */
    { -1, 9, 0, 6 * 16 - 5 * 16 + 34 } },                  /* 5 "onBigHide" */
  "DashLink\0onShow\0\0onHide\0onBigShow\0onBigHide\0"
};
static const unsigned dash_data[] = {
  7, 0, 0, 0, 4, 14, 0, 0, 0, 0, 0, 0, 0, 0,               /* revision 7, four methods from 14 on, nothing else */
  1, 0, 34, 2, 0x0a,                                       /* name, argc, parameters, tag, public slot */
  3, 0, 35, 2, 0x0a,
  4, 0, 36, 2, 0x0a,
  5, 0, 37, 2, 0x0a,
  43, 43, 43, 43,                                          /* all return void */
  0
};

static void dash_metacall(QObject *, QMetaObject::Call c, int id, void **)
{
  if (c != QMetaObject::InvokeMetaMethod) return;
  ihu_log(L"[dash] tapped: %s, %s", id < 2 ? L"small" : L"big", id % 2 ? L"hide" : L"show");
  if (id < 2) wanted = id == 0; else big_wanted = id == 2;
}
static QMetaObject dash_meta = { { 0 /* QObject's, set at start */, &dash_strings, dash_data, dash_metacall, 0, 0 } };

class DashLink : public QObject {
public:
  explicit DashLink(QObject *r) : QObject(0), root(r), told(-1), big_told() { for (int i = 0; i < STEPS; i++) steps_told[i] = -1; startTimer(200, Qt::CoarseTimer); }
  const QMetaObject *metaObject() const override { return &dash_meta; }
  int qt_metacall(QMetaObject::Call c, int id, void **a) override
  {
    id = QObject::qt_metacall(c, id, a);
    if (id < 0) return id;
    if (c == QMetaObject::InvokeMetaMethod) { if (id < 4) dash_metacall(this, c, id, a); id -= 4; }
    return id;
  }
protected:
  void timerEvent(QTimerEvent *) override                  /* properties may only be set on this thread */
  {
    int now = state;
    if (now != told) { told = now; root->setProperty("dashState", QVariant(now)); }
    static const char *const names[BIG] = { "bigState", "bigError", "bigRedrawn" };
    const int big[BIG] = { big_state, big_error, big_redrawn };
    for (int i = 0; i < BIG; i++) if (big[i] != big_told[i]) { big_told[i] = big[i]; root->setProperty(names[i], QVariant(big[i])); }
    for (int i = 0; i < STEPS; i++) {
      int v = step[i];
      if (v != steps_told[i]) { steps_told[i] = v; root->setProperty(step_names[i], QVariant(v)); }
    }
  }
private:
  enum { BIG = 3 };
  QObject *root;
  int told, big_told[BIG], steps_told[STEPS];
};

void dash_start(QQuickView *view)
{
  static wchar_t path[300];
  QObject *root = reinterpret_cast<QObject *>(view->rootObject());
  if (!root) return;
  wsprintfW(path, L"%sapp\\dwarf.png", g_base);
  for (int i = 0; i < 299 && path[i]; i++) picture[i] = (char)path[i];       /* the package folder has a plain name */
  dash_meta.d.superdata = qobject_meta_import;
  DashLink *link = new (ihu_alloc(sizeof(DashLink) + 64)) DashLink(root);
  bool a = QObject::connect(root, "2showAsked()", link, "1onShow()", Qt::AutoConnection).d_ptr != 0;
  bool b = QObject::connect(root, "2hideAsked()", link, "1onHide()", Qt::AutoConnection).d_ptr != 0;
  bool c = QObject::connect(root, "2bigShowAsked()", link, "1onBigShow()", Qt::AutoConnection).d_ptr != 0;
  bool d = QObject::connect(root, "2bigHideAsked()", link, "1onBigHide()", Qt::AutoConnection).d_ptr != 0;
  HANDLE t = CreateThread(0, 0, dash_thread, 0, 0, 0), u = CreateThread(0, 0, big_thread, 0, 0, 0);
  ihu_log(L"[dash] buttons: %d %d %d %d, threads: %d %d", a, b, c, d, t != 0, u != 0);
  if (t) CloseHandle(t);
  if (u) CloseHandle(u);
}
