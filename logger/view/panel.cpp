/* panel.cpp - every button that the unit itself is told about, home among them.
 *
 * The unit's programs send each other messages. Each program has a ring in shared memory, NMSG_MEM_<ITS NAME>, that
 * others write to and it reads from. A press of a button arrives there as an event of type 0x20 with the button's
 * number, the end of the press as the same event with 0. That and the form of the ring were learnt from sls13n's
 * ce-touch-console, which presses the home button that way (19); the code is written anew.
 *
 * This only reads along. What was written stays in the ring until it comes round again, so it can be read without
 * taking part: no locks, no waiting, no writing, and nobody loses a message.
 *
 * The ring, counted in 4 bytes: 0 and 2 sizes, 1 always 1, 3 how many bytes go round, 4 the last byte that was read,
 * 5 the last one written, from 6 on the bytes. A message has its length in 4 bytes before it. The message, counted
 * the same: 0 the function (0: an event), 2 who sent it, 5 the event's type, 7 when, 8 the button, 9 a value.
 *
 * Which number is which button is not known but for home, and whether each button comes this way at all is not known
 * either. So all other messages are noted in data\signals.csv, a few of each kind per second and only the first
 * numbers in them. Pressing a button and looking there shows how it comes. */
#include "buttons.h"

enum { RINGS = 48, AROUND = 0x5021, BUTTON_EVENT = 0x20, WORDS = 12 };
struct Ring { const volatile DWORD *at; DWORD seen; char name[32]; };
static Ring rings[RINGS];
static int many;
volatile int panel_heard;

/* ---- finding the rings ---- */

struct ProcessEntry { DWORD size, use, id, heap, module, threads, parent; int priority; DWORD flags; wchar_t file[260]; DWORD base, key; };

static void open_ring(const wchar_t *file)                 /* "HMIManager.exe" */
{
  wchar_t name[64];
  Ring *r = &rings[many];
  int from = 0, n = 0;
  if (many == RINGS) return;
  for (int i = 0; file[i]; i++) if (file[i] == L'\\') from = i + 1;
  for (; n < 31 && file[from + n] && file[from + n] != L'.'; n++) {
    wchar_t c = file[from + n];
    r->name[n] = (char)(c >= L'a' && c <= L'z' ? c - 32 : c > 32 && c < 127 && c != L',' ? c : L'?');
  }
  r->name[n] = 0;
  if (!n) return;
  for (int i = 0; i < many; i++) if (!memcmp(rings[i].name, r->name, n + 1)) return;
  wsprintfW(name, L"NMSG_MEM_");
  for (int i = 0; i <= n; i++) name[9 + i] = (wchar_t)r->name[i];
  HANDLE h;
  const volatile DWORD *at = open_block(name, &h);
  if (!at) return;
  at--;                                                    /* open_block goes past the size */
  if (at[0] != 0x503C || at[1] != 1 || at[2] != 0x5034 || at[3] != AROUND || at[5] >= AROUND) {
    ihu_log(L"[panel] %s has another form: %x %x %x %x", name, at[0], at[1], at[2], at[3]);
    close_block(at + 1, h);
    return;
  }
  r->at = at;
  r->seen = at[5];
  many++;
  ihu_log(L"[panel] reading along with %s", name + 9);
}

void panel_start()
{
  static ProcessEntry e;
  HANDLE dll = LoadLibraryW(L"toolhelp.dll");
  HANDLE (*snapshot)(DWORD, DWORD) = dll ? (HANDLE (*)(DWORD, DWORD))GetProcAddressW(dll, L"CreateToolhelp32Snapshot") : 0;
  int (*done)(HANDLE) = dll ? (int (*)(HANDLE))GetProcAddressW(dll, L"CloseToolhelp32Snapshot") : 0;
  int (*first)(HANDLE, ProcessEntry *) = dll ? (int (*)(HANDLE, ProcessEntry *))GetProcAddressW(dll, L"Process32First") : 0;
  int (*next)(HANDLE, ProcessEntry *) = dll ? (int (*)(HANDLE, ProcessEntry *))GetProcAddressW(dll, L"Process32Next") : 0;
  HANDLE s = snapshot && done && first && next ? snapshot(0x40000002 /* programs, without their memory */, 0) : INVALID_HANDLE_VALUE;
  if (s != INVALID_HANDLE_VALUE) {
    memset(&e, 0, sizeof e);
    e.size = sizeof e;
    for (int more = first(s, &e); more; more = next(s, &e)) open_ring(e.file);
    done(s);
  } else {                                                 /* no list: the two that buttons go to */
    ihu_log(L"[panel] no list of programs, error %u", GetLastError());
    open_ring(L"HMIManager.exe");
    open_ring(L"QtArbiter.exe");
  }
  panel_heard = many > 0;
  ihu_log(L"[panel] %d rings", many);
}

/* ---- noting the other messages ---- */

enum { KINDS = 256, PER_SECOND = 4, OF_EACH = 400, MOST = 256 * 1024 };
static struct Kind { int ring; DWORD function, type, second; int now, all; } kinds[KINDS];
static int kinds_n;
static char lines[16384];
static DWORD lines_n, written_at;
volatile int signals_flush;

static bool worth_noting(int ring, DWORD function, DWORD type, DWORD now)
{
  int i = 0;
  while (i < kinds_n && (kinds[i].ring != ring || kinds[i].function != function || kinds[i].type != type)) i++;
  if (i == KINDS) return false;
  Kind *k = &kinds[i];
  if (i == kinds_n) { kinds_n++; k->ring = ring; k->function = function; k->type = type; }
  if (k->second != now / 1000) { k->second = now / 1000; k->now = 0; }
  if (k->now >= PER_SECOND || k->all >= OF_EACH) return false;
  k->now++;
  k->all++;
  return true;
}

static void note(int ring, const DWORD *m, DWORD length)
{
  wchar_t wide[160], who[32];
  Press p;
  if (lines_n + 160 > sizeof lines || !worth_noting(ring, m[0], m[5], GetTickCount())) return;
  log_now(&p);
  int i = 0;
  do who[i] = (wchar_t)rings[ring].name[i]; while (rings[ring].name[i++]);
  int n = wsprintfW(wide, L"%06d,%s,%x,%x,%d,%x,%x,%x,%x,%x\r\n", p.time, who, m[0], m[5], length, m[6], m[7], m[8], m[9], m[10]);
  for (i = 0; i < n; i++) lines[lines_n++] = (char)wide[i];
}

static void write_notes()                                  /* every two seconds, to be easy on the unit's memory */
{
  static const char title[] = "Time,To,Function,Type,Length,W6,W7,W8,W9,W10\r\n";
  wchar_t path[320];
  DWORD put, now = GetTickCount();
  if (!signals_flush && now - written_at < 2000) return;
  written_at = now;
  if (lines_n) {
    wsprintfW(path, L"%sdata\\signals.csv", g_base);
    bool is_new = !ihu_file_exists(path);
    HANDLE f = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, 0, is_new ? CREATE_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (f != INVALID_HANDLE_VALUE) {
      if (is_new) WriteFile(f, title, sizeof title - 1, &put, 0);
      if (SetFilePointer(f, 0, 0, 2 /* from the end */) < MOST) WriteFile(f, lines, lines_n, &put, 0);
      CloseHandle(f);
    }
    lines_n = 0;
  }
  signals_flush = 0;
}

/* ---- reading along ---- */

static BYTE byte_at(const Ring *r, DWORD i) { return ((const volatile BYTE *)(r->at + 6))[i]; }

static void button(const DWORD *m)
{
  static struct { DWORD time, code; } known[8];
  static DWORD down, lines_told;
  static unsigned oldest;
  DWORD code = m[8];
  for (unsigned i = 0; i < 8; i++) if (known[i].time == m[7] && known[i].code == code) return;      /* the same, told to another program */
  known[oldest].time = m[7];
  known[oldest].code = code;
  oldest = (oldest + 1) % 8;
  if (lines_told++ < 300) ihu_log(L"[panel] button %u, value %d", code, (int)m[9]);
  if (code && code == down && !m[9]) return;               /* still held */
  if (down && code != down) tell(FROM_PANEL, (int)down, RELEASED);
  if (code) tell(FROM_PANEL, (int)code, PRESSED);
  down = code;
}

void panel_poll()
{
  for (int i = 0; i < many; i++) {
    Ring *r = &rings[i];
    DWORD to = r->at[5];
    if (to >= AROUND) continue;
    __asm__ volatile("dmb" ::: "memory");
    for (int messages = 0; r->seen != to && messages < 500; messages++) {
      DWORD m[WORDS] = { 0 }, length = 0, start = r->seen + 5;
      for (int k = 0; k < 4; k++) length |= (DWORD)byte_at(r, r->seen + 1 + k) << (8 * k);      /* these 4 never go round */
      DWORD left = to > r->seen ? to - r->seen : AROUND - r->seen + to;
      if (!length || length > left) { r->seen = to; break; }           /* lost the thread: on from the newest */
      if (start >= AROUND) start = 0;
      for (DWORD k = 0; k < length && k < sizeof m; k++) ((BYTE *)m)[k] = byte_at(r, (start + k) % AROUND);
      r->seen = (start + length - 1) % AROUND;
      if (length >= 36 && m[0] == 0 && m[5] == BUTTON_EVENT) button(m);
      note(i, m, length);
    }
  }
  write_notes();
}
