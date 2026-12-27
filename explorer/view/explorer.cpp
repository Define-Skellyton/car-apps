/* explorer.cpp - between the search (explore.cpp) and the screen (qml/main.qml). */
#include "view.h"
#include "explorer.h"

/* ---- an object with two slots, its meta-object written out by hand as in SPAppstore's shell.cpp ---- */

static const struct { QByteArrayData data[4]; char chars[32]; } link_strings = {
  { { -1, 12, 0, 4 * 16 - 0 * 16 + 0 },                    /* 0 "ExplorerLink" */
    { -1, 7, 0, 4 * 16 - 1 * 16 + 13 },                    /* 1 "onStart" */
    { -1, 0, 0, 4 * 16 - 2 * 16 + 21 },                    /* 2 "" */
    { -1, 6, 0, 4 * 16 - 3 * 16 + 22 } },                  /* 3 "onCopy" */
  "ExplorerLink\0onStart\0\0onCopy\0"
};
static const unsigned link_data[] = {
  7, 0, 0, 0, 2, 14, 0, 0, 0, 0, 0, 0, 0, 0,               /* revision 7, two methods from 14 on, nothing else */
  1, 0, 24, 2, 0x0a,                                       /* name, argc, parameters, tag, public slot */
  3, 0, 25, 2, 0x0a,
  43, 43,                                                  /* return void */
  0
};

static void link_metacall(QObject *o, QMetaObject::Call c, int id, void **);
static QMetaObject link_meta = { { 0 /* QObject's, set at start */, &link_strings, link_data, link_metacall, 0, 0 } };

enum { VALUES = 5 + TOPICS };

class ExplorerLink : public QObject {
public:
  explicit ExplorerLink(QObject *r) : QObject(0), root(r) { for (int i = 0; i < VALUES; i++) shown[i] = 0; }
  const QMetaObject *metaObject() const override { return &link_meta; }
  int qt_metacall(QMetaObject::Call c, int id, void **a) override
  {
    id = QObject::qt_metacall(c, id, a);
    if (id < 0) return id;
    if (c == QMetaObject::InvokeMetaMethod) { if (id < 2) link_metacall(this, c, id, a); id -= 2; }
    return id;
  }

  void show()                                              /* properties may only be set on this thread */
  {
    static const char *const names[VALUES] = { "found0", "found1", "found2", "found3", "found4", "found5", "found6", "found7",
                                               "done", "all", "functions", "copyState", "progress" };
    int now[VALUES];
    now[TOPICS + 4] = state;                               /* read first, set last */
    now[TOPICS + 3] = copy_state;
    for (int i = 0; i < TOPICS; i++) now[i] = topic_found[i];
    now[TOPICS] = libraries_done;
    now[TOPICS + 1] = libraries_all;
    now[TOPICS + 2] = functions_found;
    for (int i = 0; i < VALUES; i++) {
      if (now[i] == shown[i]) continue;
      shown[i] = now[i];
      root->setProperty(names[i], QVariant(now[i]));
    }
  }

protected:
  void timerEvent(QTimerEvent *) override { show(); }

private:
  QObject *root;
  int shown[VALUES];
};

static void link_metacall(QObject *o, QMetaObject::Call c, int id, void **)
{
  if (c != QMetaObject::InvokeMetaMethod) return;
  if (id == 0) explore_start();
  if (id == 1) explore_copy();
  static_cast<ExplorerLink *>(o)->show();
}

void explorer_ready(QQuickView *view)
{
  QObject *root = reinterpret_cast<QObject *>(view->rootObject());
  if (!root) return;
  link_meta.d.superdata = qobject_meta_import;
  ExplorerLink *link = new (ihu_alloc(sizeof(ExplorerLink) + 64)) ExplorerLink(root);
  QMetaObject::Connection a = QObject::connect(root, "2startAsked()", link, "1onStart()", Qt::AutoConnection);
  QMetaObject::Connection b = QObject::connect(root, "2copyAsked()", link, "1onCopy()", Qt::AutoConnection);
  ihu_log(L"[explorer] connect: %s", a.d_ptr && b.d_ptr ? L"ok" : L"FAILED");
  explore_remember();
  link->startTimer(250, Qt::CoarseTimer);
}
