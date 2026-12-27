/* buttons.cpp - from the car's buttons to the QML.
 *
 * Two ways lead here. Next, previous and play come as ordinary key presses to the window, while the app has the car's
 * sound (sound.cpp). The voice button is read along with (voice.cpp), and so are the messages that tell the unit
 * itself of its buttons (panel.cpp). All end up in the log (log.cpp) and in the
 * properties ev... of main.qml; evCount goes up by one each time and tells the QML to look at the others. */
#include "buttons.h"

class QEvent {
public:
  enum Type { KeyPress = 6, KeyRelease = 7 };
  Type type() const;
};
class QKeyEvent /* : QInputEvent : QEvent */ {
public:
  int key() const;
};
/* QKeyEvent::isAutoRepeat. Its bool comes back in the low byte only, so it is taken as an int and cut */
int is_auto_repeat(const QKeyEvent *) __asm__("?isAutoRepeat@QKeyEvent@@QBA_NXZ");
/* QObject::installEventFilter, which SPAppstore's qt_min.h does not have: "this" is the first argument */
void install_filter(QObject *on, QObject *filter) __asm__("?installEventFilter@QObject@@QAAXPAV1@@Z");

/* ---- an object with four slots, its meta-object written out by hand as in SPAppstore's shell.cpp ---- */

static const struct { QByteArrayData data[6]; char chars[48]; } link_strings = {
  { { -1, 10, 0, 6 * 16 - 0 * 16 + 0 },                    /* 0 "ButtonLink" */
    { -1, 7, 0, 6 * 16 - 1 * 16 + 11 },                    /* 1 "onStart" */
    { -1, 0, 0, 6 * 16 - 2 * 16 + 19 },                    /* 2 "" */
    { -1, 6, 0, 6 * 16 - 3 * 16 + 20 },                    /* 3 "onStop" */
    { -1, 6, 0, 6 * 16 - 4 * 16 + 27 },                    /* 4 "onCopy" */
    { -1, 7, 0, 6 * 16 - 5 * 16 + 34 } },                  /* 5 "onClear" */
  "ButtonLink\0onStart\0\0onStop\0onCopy\0onClear\0"
};
static const unsigned link_data[] = {
  7, 0, 0, 0, 4, 14, 0, 0, 0, 0, 0, 0, 0, 0,               /* revision 7, four methods from 14 on, nothing else */
  1, 0, 34, 2, 0x0a,                                       /* name, argc, parameters, tag, public slot */
  3, 0, 35, 2, 0x0a,
  4, 0, 36, 2, 0x0a,
  5, 0, 37, 2, 0x0a,
  43, 43, 43, 43,                                          /* all return void */
  0
};

static void link_metacall(QObject *o, QMetaObject::Call c, int id, void **);
static QMetaObject link_meta = { { 0 /* QObject's, set at start */, &link_strings, link_data, link_metacall, 0, 0 } };

class ButtonLink : public QObject {
public:
  explicit ButtonLink(QObject *r) : QObject(0), root(r), count(0), sound(-1), voice(-1), panel(-1), lines(0), copies(0), clears(0), down() {}
  const QMetaObject *metaObject() const override { return &link_meta; }
  int qt_metacall(QMetaObject::Call c, int id, void **a) override
  {
    id = QObject::qt_metacall(c, id, a);
    if (id < 0) return id;
    if (c == QMetaObject::InvokeMetaMethod) { if (id < 4) link_metacall(this, c, id, a); id -= 4; }
    return id;
  }

  /* everything sent to the window comes past here first; nothing is held back */
  bool eventFilter(QObject *, QEvent *e) override
  {
    int type = e->type();
    if (type != QEvent::KeyPress && type != QEvent::KeyRelease) return false;
    const QKeyEvent *k = reinterpret_cast<const QKeyEvent *>(e);
    if (is_auto_repeat(k) & 0xFF) return false;                   /* still held: the first press was told */
    if (lines++ < 200) ihu_log(L"[buttons] key %x %s", k->key(), type == QEvent::KeyPress ? L"down" : L"up");
    happened(FROM_KEYS, k->key(), type == QEvent::KeyPress ? PRESSED : RELEASED);
    return false;
  }

  void start()                                             /* first what the log has from before, then the buttons */
  {
    root->setProperty("evOld", QVariant(1));
    log_read(old, this);
    root->setProperty("evOld", QVariant(0));
    startTimer(30, Qt::CoarseTimer);
  }

  void copy()
  {
    root->setProperty("copyState", QVariant(log_copy()));
    root->setProperty("copyCount", QVariant(++copies));
  }

  void clear() { if (log_clear()) root->setProperty("clearCount", QVariant(++clears)); }

protected:
  void timerEvent(QTimerEvent *) override                  /* properties may only be set on this thread */
  {
    int source, code, kind, s = sound_state, v = voice_heard, p = panel_heard;
    if (s != sound) { sound = s; root->setProperty("soundState", QVariant(s)); }
    if (v != voice) { voice = v; root->setProperty("voiceHeard", QVariant(v)); }
    if (p != panel) { panel = p; root->setProperty("panelHeard", QVariant(p)); }
    while (told_next(&source, &code, &kind)) happened(source, code, kind);
  }

private:
  static void old(void *link, const Press *p) { ((ButtonLink *)link)->show(p); }

  void happened(int source, int code, int kind)
  {
    Press p = { source, code, kind, 0, 0 };
    int &was_down = down[source - 1];                      /* the code of the button that is down now, or 0 */
    log_now(&p);
    if (kind != PRESSED && was_down != code) {             /* at times the unit tells only the end of a press */
      p.kind = PRESSED;
      log_add(&p);
      show(&p);
      p.kind = kind;
    }
    was_down = kind == RELEASED ? 0 : code;
    if (kind != RELEASED) log_add(&p);
    show(&p);
  }

  void show(const Press *p)
  {
    root->setProperty("evButton", QVariant(button_of(p->source, p->code)));
    root->setProperty("evSource", QVariant(p->source));
    root->setProperty("evCode", QVariant(p->code));
    root->setProperty("evKind", QVariant(p->kind));
    root->setProperty("evDate", QVariant(p->date));
    root->setProperty("evTime", QVariant(p->time));
    root->setProperty("evCount", QVariant(++count));
  }

  QObject *root;
  int count, sound, voice, panel, lines, copies, clears;
  int down[SOURCES];
};

static void link_metacall(QObject *o, QMetaObject::Call c, int id, void **)
{
  if (c != QMetaObject::InvokeMetaMethod) return;
  if (id == 0 || id == 1) { ihu_log(L"[buttons] tapped: %s", id == 0 ? L"start" : L"stop"); sound_wanted = id == 0; }
  else if (id == 2) static_cast<ButtonLink *>(o)->copy();
  else if (id == 3) static_cast<ButtonLink *>(o)->clear();
}

static void start_thread(DWORD (*work)(void *), const wchar_t *what)
{
  HANDLE t = CreateThread(0, 0, work, 0, 0, 0);
  if (t) CloseHandle(t);
  else ihu_log(L"[buttons] no thread for the %s, error %u", what, GetLastError());
}

void buttons_start(QQuickView *view)
{
  QObject *root = reinterpret_cast<QObject *>(view->rootObject());
  if (!root) return;
  link_meta.d.superdata = qobject_meta_import;
  ButtonLink *link = new (ihu_alloc(sizeof(ButtonLink) + 64)) ButtonLink(root);
  install_filter(view->object(), link);
  bool a = QObject::connect(root, "2startAsked()", link, "1onStart()", Qt::AutoConnection).d_ptr != 0;
  bool b = QObject::connect(root, "2stopAsked()", link, "1onStop()", Qt::AutoConnection).d_ptr != 0;
  bool c = QObject::connect(root, "2copyAsked()", link, "1onCopy()", Qt::AutoConnection).d_ptr != 0;
  bool d = QObject::connect(root, "2clearAsked()", link, "1onClear()", Qt::AutoConnection).d_ptr != 0;
  if (!a || !b || !c || !d) ihu_log(L"[buttons] the QML's signals cannot be connected: %d %d %d %d", a, b, c, d);
  link->start();
  start_thread(sound_thread, L"sound");
  start_thread(voice_thread, L"voice button");
}
