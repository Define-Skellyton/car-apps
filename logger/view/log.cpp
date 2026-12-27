/* log.cpp - the log of the buttons pressed: data\buttons.csv, one line for each,
 *   2026-12-27 23:58:04,Next,pressed,K1000083
 * The last word is how the button reached the app: K and the code of Qt's key, or V and the number that the unit has
 * for it, or P and the number of the button in the unit's messages (panel.cpp). All in hexadecimal. The screen shows the newest lines, the file holds up to 128 kB of them. */
#include "buttons.h"

enum { MOST = 128 * 1024, KEEP = 64 * 1024, SHOWN = 200, LINE = 80 };
static const char title[] = "Time,Button,Action,Code\r\n";
static char text[MOST + LINE];

struct SystemTime { WORD year, month, weekday, day, hour, minute, second, ms; };

int button_of(int source, int code)
{
  if (source == FROM_VOICE) return code == 3 ? VOICE : OTHER;
  if (source == FROM_PANEL) return code == 19 ? HOME : OTHER;
  switch (code) {                                          /* Qt::Key_Media... */
  case 0x01000082: return PREVIOUS;
  case 0x01000083: return NEXT;
  case 0x01000080: case 0x01000085: case 0x01000086: return PLAY;        /* play, pause, and the one for both */
  }
  return OTHER;
}

static void path_of(wchar_t *path) { wsprintfW(path, L"%sdata\\buttons.csv", g_base); }

void log_now(Press *p)
{
  SystemTime t;
  GetLocalTime(&t);
  p->date = t.year * 10000 + t.month * 100 + t.day;
  p->time = t.hour * 10000 + t.minute * 100 + t.second;
}

/* ---- the file ---- */

static DWORD read_all()                                    /* into text; how many bytes */
{
  wchar_t path[320];
  DWORD n = 0;
  path_of(path);
  HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (f == INVALID_HANDLE_VALUE) return 0;
  if (!ReadFile(f, text, sizeof text, &n, 0)) n = 0;
  CloseHandle(f);
  return n;
}

static bool write_new(const wchar_t *path, const char *more, DWORD n)          /* the title, then the lines given */
{
  DWORD put = 0, put_more = 0;
  HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (f == INVALID_HANDLE_VALUE) { ihu_log(L"[log] %s cannot be written, error %u", path, GetLastError()); return false; }
  bool ok = WriteFile(f, title, sizeof title - 1, &put, 0) && put == sizeof title - 1;
  if (ok && n) ok = WriteFile(f, more, n, &put_more, 0) && put_more == n;
  ok = FlushFileBuffers(f) && ok;
  CloseHandle(f);
  return ok;
}

static DWORD start_of_line(DWORD at, DWORD n) { while (at < n && text[at - 1] != '\n') at++; return at; }

void log_add(const Press *p)
{
  static const wchar_t *const names[] = { L"Unknown", L"Previous", L"Play/pause", L"Next", L"Voice", L"Home" };
  wchar_t path[320], wide[LINE];
  char line[LINE];
  DWORD put = 0;
  int n = wsprintfW(wide, L"%04d-%02d-%02d %02d:%02d:%02d,%s,%s,%s%x\r\n", p->date / 10000, p->date / 100 % 100, p->date % 100,
                    p->time / 10000, p->time / 100 % 100, p->time % 100, names[button_of(p->source, p->code)],
                    p->kind == HELD ? L"held" : L"pressed", p->source == FROM_VOICE ? L"V" : p->source == FROM_PANEL ? L"P" : L"K", p->code);
  for (int i = 0; i < n; i++) line[i] = (char)wide[i];
  path_of(path);
  if (!ihu_file_exists(path) && !write_new(path, 0, 0)) return;
  HANDLE f = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (f == INVALID_HANDLE_VALUE) { ihu_log(L"[log] cannot be opened, error %u", GetLastError()); return; }
  DWORD size = SetFilePointer(f, 0, 0, 2 /* from the end */);
  if (!WriteFile(f, line, (DWORD)n, &put, 0) || put != (DWORD)n) ihu_log(L"[log] a line was not written, error %u", GetLastError());
  CloseHandle(f);
  if (size + n > MOST) {                                   /* the older half goes */
    DWORD all = read_all(), from = all > KEEP ? start_of_line(all - KEEP, all) : 0;
    if (from) write_new(path, text + from, all - from);
  }
}

static int number(const char *s, int digits) { int v = 0; while (digits--) v = v * 10 + (*s++ - '0'); return v; }

static bool understand(const char *s, DWORD n, Press *p)   /* one line, without its end */
{
  static const char form[] = "0000-00-00 00:00:00,";
  if (n < sizeof form + 6) return false;
  for (unsigned i = 0; i < sizeof form - 1; i++)
    if (form[i] == '0' ? s[i] < '0' || s[i] > '9' : s[i] != form[i]) return false;
  p->date = number(s, 4) * 10000 + number(s + 5, 2) * 100 + number(s + 8, 2);
  p->time = number(s + 11, 2) * 10000 + number(s + 14, 2) * 100 + number(s + 17, 2);
  DWORD at = n;
  while (at && s[at - 1] != ',') at--;
  if (at < 5 || at >= n || (s[at] != 'K' && s[at] != 'V' && s[at] != 'P')) return false;
  p->source = s[at] == 'V' ? FROM_VOICE : s[at] == 'P' ? FROM_PANEL : FROM_KEYS;
  p->kind = memcmp(s + at - 5, "held,", 5) ? PRESSED : HELD;
  unsigned code = 0;
  for (DWORD i = at + 1; i < n; i++) {
    char c = s[i];
    if (c >= '0' && c <= '9') code = code * 16 + (c - '0');
    else if (c >= 'a' && c <= 'f') code = code * 16 + (c - 'a' + 10);
    else return false;
  }
  p->code = (int)code;
  return true;
}

void log_read(void (*each)(void *, const Press *), void *with)
{
  DWORD n = read_all(), from = n;
  for (int lines = 0; from; from--)                        /* back to where the newest lines begin */
    if (from < n && text[from - 1] == '\n' && ++lines == SHOWN) break;
  while (from < n) {
    DWORD end = from;
    Press p;
    while (end < n && text[end] != '\r' && text[end] != '\n') end++;
    if (understand(text + from, end - from, &p)) each(with, &p);
    while (end < n && (text[end] == '\r' || text[end] == '\n')) end++;
    from = end;
  }
}

bool log_clear()
{
  wchar_t path[320];
  path_of(path);
  bool ok = !ihu_file_exists(path) || DeleteFileW(path);
  wsprintfW(path, L"%sdata\\signals.csv", g_base);
  DeleteFileW(path);
  ihu_log(L"[log] cleared: %d", ok);
  return ok;
}

/* ---- to a USB stick, which the unit shows as a folder \UH<number> ---- */

static bool copy_signals(const wchar_t *to)                /* what panel.cpp noted; none is no fault */
{
  static BYTE piece[4096];
  wchar_t path[320];
  DWORD n = 0, put = 0;
  wsprintfW(path, L"%sdata\\signals.csv", g_base);
  HANDLE a = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (a == INVALID_HANDLE_VALUE) return true;
  HANDLE b = CreateFileW(to, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  bool ok = b != INVALID_HANDLE_VALUE;
  while (ok && ReadFile(a, piece, sizeof piece, &n, 0) && n) ok = WriteFile(b, piece, n, &put, 0) && put == n;
  if (b != INVALID_HANDLE_VALUE) { ok = FlushFileBuffers(b) && ok; CloseHandle(b); }
  CloseHandle(a);
  return ok;
}

int log_copy()
{
  WIN32_FIND_DATAW found;
  wchar_t to[320];
  int result = COPY_NO_STICK;
  HANDLE h = FindFirstFileW(L"\\UH*", &found);
  if (h == INVALID_HANDLE_VALUE) return result;
  signals_flush = 1;
  for (int i = 0; i < 25 && signals_flush; i++) Sleep(20);
  DWORD n = read_all(), from = n ? start_of_line(1, n) : 0;                    /* behind the title */
  do {
    if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
    wsprintfW(to, L"\\%s\\Logger.csv", found.cFileName);
    bool ok = write_new(to, text + from, n - from);
    wsprintfW(to, L"\\%s\\Logger-signals.csv", found.cFileName);
    ok = copy_signals(to) && ok;
    ihu_log(L"[log] copied to %s: %d", to, ok);
    if (ok) result = COPY_DONE;
    else if (result != COPY_DONE) result = COPY_FAILED;
  } while (FindNextFileW(h, &found));
  FindClose(h);
  return result;
}
