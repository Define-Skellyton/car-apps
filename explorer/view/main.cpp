/* Explorer.exe - shows qml\main.qml with the head unit's own Qt 5.1.
 *
 * The unit starts this when the app's tile is opened. Dealing with the unit's screen manager is done by
 * SPAppstore's view/shell.cpp, which build.py fetches and compiles in. */
#include "view.h"
#include "explorer.h"
#include "args.h"

void explorer_ready(QQuickView *view);                     /* explorer.cpp: after the QML is loaded */

wchar_t g_base[260];                                       /* the package folder, "\HDD3\Qt\0x000000EB\" */

void operator delete(void *) noexcept {}                 /* nothing here is ever freed */
void operator delete(void *, unsigned int) noexcept {}

static QString qs(const wchar_t *s) { return QString::fromWCharArray((const ushort_t *)s, (int)ihu_wcslen(s)); }

/* Qt's own warnings, QML errors among them, go to the log too */
static void on_qt_message(QtMsgType type, const QMessageLogContext &, const QString &text)
{
  ihu_log(L"[qt %d] %s", (int)type, (const wchar_t *)text.utf16());
}

extern "C" int ihu_main(void)
{
  static prog_args args;
  static wchar_t dir[260], path[320];
  int n = (int)GetModuleFileNameW(0, dir, 260);
  while (n > 0 && dir[n - 1] != L'\\') n--;
  dir[n] = 0;                                              /* "...\app\" */
  int b = n - 1;
  while (b > 0 && dir[b - 1] != L'\\') b--;
  for (int i = 0; i < b; i++) g_base[i] = dir[i];          /* the folder above it */

  wsprintfW(path, L"%sdata", g_base);
  CreateDirectoryW(path, 0);
  wsprintfW(path, L"%sdata\\view.log", g_base);
  DeleteFileW(path);                                       /* the log is of the last start only */
  ihu_log_to_file(path);
  args_get(&args);                                         /* the unit's Qt registers the app by these */
  ihu_log(L"[explorer] starting in %s with %d arguments: %s", dir, args.argc - 1, ihu_cmdline ? ihu_cmdline : L"(none)");

  /* Qt objects live for the whole process: allocated generously, never freed */
  qInstallMessageHandler(on_qt_message);
  new (ihu_alloc(1024)) QGuiApplication(args.argc, args.argv, 0x050100);
  QQuickView *view = new (ihu_alloc(1024)) QQuickView(0);
  view->setResizeMode(QQuickView::SizeRootObjectToView);
  {                                                        /* the whole screen, see-through, as the unit composes apps */
    QSurfaceFormat f = view->window()->requestedFormat();
    f.setSamples(8);
    view->window()->setFormat(f);
    view->window()->resize(768, 1024);
    view->quickWindow()->setColor(QColor(Qt::transparent));
    view->quickWindow()->setClearBeforeRendering(true);
  }

  StoreShell *shell = shell_start(view);
  wsprintfW(path, L"%sqml\\main.qml", dir);
  view->setSource(QUrl::fromLocalFile(qs(path)));
  shell_qml_loaded(shell);
  explorer_ready(view);
  int rc = QGuiApplication::exec();
  ihu_log(L"[explorer] exit %d", rc);
  return rc;
}
