/* restart.cpp - restarts the head unit when the QML asks for it, and at no other time.
 *
 * An app may not restart Windows CE directly: KernelIoControl(IOCTL_HAL_REBOOT) is for the system only, and an IHU 3.2 has
 * refused it (SPAppstore, docs/the-unit.md). The power manager may, and does it for an app that asks for the state with
 * the flag POWER_STATE_RESET. The flag only counts if no name is given with it. SPAppstore gave the name "reset", which
 * the unit does not have (259, no more items). By name the state is usually "reboot", so that is the second try.
 *
 * There is also "coldreboot" on some devices. It is not used: it may make the unit forget its settings. */
#include "restart.h"

enum { POWER_STATE_RESET = 0x00800000, POWER_FORCE = 0x1000 };
enum { IDLE, ASKED, REFUSED, NOTHING_CAME };               /* result in qml/main.qml */

static volatile int result, saved;                         /* saved: view.log is on a USB stick */
static volatile DWORD answers[2];
static volatile int busy;

/* The names of the unit's power states, for the log: if the unit refuses, they tell what else there is to ask for */
static void log_states()
{
  typedef LONG (*enum_fn)(HANDLE, DWORD, wchar_t *, DWORD *, DWORD *, wchar_t *, DWORD *, void *);
  HANDLE dll = LoadLibraryW(L"coredll.dll"), states, one;
  enum_fn next = dll ? (enum_fn)GetProcAddressW(dll, L"RegEnumKeyExW") : 0;
  LONG e = next ? RegOpenKeyExW((HANDLE)0x80000002 /* HKEY_LOCAL_MACHINE */, L"System\\CurrentControlSet\\Control\\Power\\State", 0, 0, &states) : -1;
  if (e) { ihu_log(L"[restart] the unit's power states cannot be read, error %d", e); return; }
  for (DWORD i = 0; i < 40; i++) {
    wchar_t name[64];
    DWORD n = 64, flags = 0, size = sizeof flags;
    if (next(states, i, name, &n, 0, 0, 0, 0)) break;
    if (!RegOpenKeyExW(states, name, 0, 0, &one)) {
      if (RegQueryValueExW(one, L"Flags", 0, 0, &flags, &size)) flags = 0;
      RegCloseKey(one);
    }
    ihu_log(L"[restart] power state \"%s\", flags %x", name, flags);
  }
  RegCloseKey(states);
}

/* view.log to every USB stick plugged in, as Restart.log */
static bool log_to_stick()
{
  static BYTE piece[4096];
  WIN32_FIND_DATAW found;
  wchar_t path[320];
  bool any = false;
  HANDLE h = FindFirstFileW(L"\\UH*", &found);
  if (h == INVALID_HANDLE_VALUE) return false;
  do {
    if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
    DWORD n = 0, put = 0;
    wsprintfW(path, L"%sdata\\view.log", g_base);
    HANDLE a = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (a == INVALID_HANDLE_VALUE) break;
    wsprintfW(path, L"\\%s\\Restart.log", found.cFileName);
    HANDLE b = CreateFileW(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    bool ok = b != INVALID_HANDLE_VALUE;
    while (ok && ReadFile(a, piece, sizeof piece, &n, 0) && n) ok = WriteFile(b, piece, n, &put, 0) && put == n;
    if (b != INVALID_HANDLE_VALUE) { ok = FlushFileBuffers(b) && ok; CloseHandle(b); }
    CloseHandle(a);
    any = any || ok;
  } while (FindNextFileW(h, &found));
  FindClose(h);
  return any;
}

/* On a thread of its own: the power manager first tells all drivers, and the screen should go on meanwhile */
static DWORD restart_thread(void *)
{
  ihu_log(L"[restart] asking the power manager for a restart");
  Sleep(700);                                              /* so that the screen can say so */
  answers[0] = SetSystemPowerState(0, POWER_STATE_RESET, POWER_FORCE);
  ihu_log(L"[restart] by flag: answer %u", answers[0]);
  answers[1] = 0;
  if (answers[0]) {
    answers[1] = SetSystemPowerState(L"reboot", 0, POWER_FORCE);
    ihu_log(L"[restart] by name: answer %u", answers[1]);
  }
  bool refused = answers[0] && answers[1];
  if (!refused) {                                          /* agreed: normally this program does not live to see the end of it */
    Sleep(20000);
    ihu_log(L"[restart] the unit agreed, but has not restarted");
  }
  log_states();
  saved = log_to_stick();
  result = refused ? REFUSED : NOTHING_CAME;
  busy = 0;
  return 0;
}

/* ---- an object with one slot, its meta-object written out by hand as in SPAppstore's shell.cpp ---- */

static const struct { QByteArrayData data[3]; char chars[24]; } link_strings = {
  { { -1, 11, 0, 3 * 16 - 0 * 16 + 0 },                    /* 0 "RestartLink" */
    { -1, 7, 0, 3 * 16 - 1 * 16 + 12 },                    /* 1 "onAsked" */
    { -1, 0, 0, 3 * 16 - 2 * 16 + 20 } },                  /* 2 "" */
  "RestartLink\0onAsked\0"
};
static const unsigned link_data[] = {
  7, 0, 0, 0, 1, 14, 0, 0, 0, 0, 0, 0, 0, 0,               /* revision 7, one method from 14 on, nothing else */
  1, 0, 19, 2, 0x0a,                                       /* name, argc, parameters, tag, public slot */
  43,                                                      /* returns void */
  0
};

static void link_metacall(QObject *o, QMetaObject::Call c, int id, void **);
static QMetaObject link_meta = { { 0 /* QObject's, set at start */, &link_strings, link_data, link_metacall, 0, 0 } };

class RestartLink : public QObject {
public:
  explicit RestartLink(QObject *r) : QObject(0), root(r), shown(IDLE) {}
  const QMetaObject *metaObject() const override { return &link_meta; }
  int qt_metacall(QMetaObject::Call c, int id, void **a) override
  {
    id = QObject::qt_metacall(c, id, a);
    if (id < 0) return id;
    if (c == QMetaObject::InvokeMetaMethod) { if (id < 1) link_metacall(this, c, id, a); id -= 1; }
    return id;
  }

  void asked()
  {
    if (busy) return;
    busy = 1;
    result = ASKED;
    HANDLE t = CreateThread(0, 0, restart_thread, 0, 0, 0);
    if (t) CloseHandle(t);
    else {
      answers[0] = GetLastError();
      answers[1] = 0;
      ihu_log(L"[restart] no thread, error %u", answers[0]);
      result = REFUSED;
      busy = 0;
    }
    show();
  }

protected:
  void timerEvent(QTimerEvent *) override { show(); }      /* properties may only be set on this thread */

private:
  void show()
  {
    int now = result;
    if (now == shown) return;
    shown = now;
    root->setProperty("saved", QVariant(saved));
    root->setProperty("answer1", QVariant((int)answers[0]));
    root->setProperty("answer2", QVariant((int)answers[1]));
    root->setProperty("result", QVariant(now));
  }

  QObject *root;
  int shown;
};

static void link_metacall(QObject *o, QMetaObject::Call c, int id, void **)
{
  if (c == QMetaObject::InvokeMetaMethod && id == 0) static_cast<RestartLink *>(o)->asked();
}

void restart_ready(QQuickView *view)
{
  QObject *root = reinterpret_cast<QObject *>(view->rootObject());
  if (!root) return;
  link_meta.d.superdata = qobject_meta_import;
  RestartLink *link = new (ihu_alloc(sizeof(RestartLink) + 64)) RestartLink(root);
  QMetaObject::Connection c = QObject::connect(root, "2restartAsked()", link, "1onAsked()", Qt::AutoConnection);
  ihu_log(L"[restart] connect restartAsked: %s", c.d_ptr ? L"ok" : L"FAILED");
  link->startTimer(250, Qt::CoarseTimer);
}
