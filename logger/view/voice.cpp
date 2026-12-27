/* voice.cpp - the voice button on the steering wheel.
 *
 * The unit offers that button to no app. But each time, its HMI manager calls notifyKeyEvent(key, kind) of the
 * car's own Android Auto program, with a phone or without. Calls between the unit's programs lie in shared memory,
 * and the last one stays there until the next. This only reads along: it writes nothing and takes no call away, so
 * the button does what it always does.
 *
 * Where the calls lie was learnt from Android Auto+ (aaayd); the code is written anew. Every block starts with its size
 * in 4 bytes. Counted from behind that:
 *   UI_FUNCDB_SHAREDINFO_MEMORY    +0x80 how many programs, +0x88 + 128 * i the name of program i
 *   UI_FUNCDB_QUEUE_FUNCTION_ii    +0x10 the function called last, then what it was given, 4 bytes each */
#include "buttons.h"

enum { MAX_PROGRAMS = 40, NOTIFY_KEY = 0x00210002, NOTHING = -1 };

volatile int voice_heard;

/* ---- from the reading thread to the screen's: one writes, one reads ---- */

enum { ROOM = 32 };
static struct { int source, code, kind; } waiting[ROOM];
static volatile unsigned put, taken;

void tell(int source, int code, int kind)
{
  if (put - taken >= ROOM) return;
  waiting[put % ROOM].source = source;
  waiting[put % ROOM].code = code;
  waiting[put % ROOM].kind = kind;
  __asm__ volatile("dmb" ::: "memory");
  put = put + 1;
}

bool told_next(int *source, int *code, int *kind)
{
  if (taken == put) return false;
  __asm__ volatile("dmb" ::: "memory");
  *source = waiting[taken % ROOM].source;
  *code = waiting[taken % ROOM].code;
  *kind = waiting[taken % ROOM].kind;
  taken = taken + 1;
  return true;
}

/* ---- the unit's shared memory ---- */

/* Windows CE can only open a named block by asking to create it. If it was not there, ours goes again at once. */
Block open_block(const wchar_t *name, HANDLE *h)
{
  void *at = 0;
  *h = CreateFileMappingW(INVALID_HANDLE_VALUE, 0, 4 /* as the unit's own */, 0, 0x100, name);
  if (!*h) return 0;
  if (GetLastError() == 183 /* it exists */) at = MapViewOfFile(*h, 4 /* to read */, 0, 0, 0);
  if (!at) { CloseHandle(*h); *h = 0; return 0; }
  return (Block)at + 1;
}

void close_block(Block b, HANDLE h)
{
  UnmapViewOfFile((const void *)(b - 1));
  CloseHandle(h);
}

static int find_program(Block list)                        /* the last of that name: it may have been started again */
{
  static const char wanted[] = "ANDROIDAUTO";
  int many = (int)list[0x80 / 4];
  if (many < 0 || many > MAX_PROGRAMS) many = MAX_PROGRAMS;
  for (int i = many - 1; i >= 0; i--) {
    const volatile wchar_t *name = (const volatile wchar_t *)((const volatile char *)list + 0x88 + 128 * i);
    unsigned k = 0;
    while (k < sizeof wanted && name[k] == (wchar_t)wanted[k]) k++;
    if (k == sizeof wanted) return i;
  }
  return NOTHING;
}

/* ---- reading along ---- */

struct Call { int key, kind; };                            /* kind NOTHING: the last call was about something else */

static Call read_call(Block calls)
{
  Call c = { (int)calls[5], (int)calls[6] };
  if (calls[4] != NOTIFY_KEY || c.kind < PRESSED || c.kind > RELEASED) c.key = c.kind = NOTHING;
  return c;
}

DWORD voice_thread(void *)
{
  Block list = 0, calls = 0;
  HANDLE list_handle = 0, calls_handle = 0;
  int program = NOTHING;
  Call told = { NOTHING, NOTHING }, before = told;
  DWORD looked = 0;
  bool logged = false;
  int lines = 0;

  panel_start();
  for (;; Sleep(2)) {                                      /* the next call can follow within milliseconds */
    panel_poll();
    DWORD now = GetTickCount();
    if (!looked || now - looked > 2000) {                  /* is it there, and still the same program? */
      looked = now | 1;
      if (!list) list = open_block(L"UI_FUNCDB_SHAREDINFO_MEMORY", &list_handle);
      int found = list ? find_program(list) : NOTHING;
      if (calls && found != program) { close_block(calls, calls_handle); calls = 0; voice_heard = 0; }
      if (!calls && found != NOTHING) {
        wchar_t name[48];
        wsprintfW(name, L"UI_FUNCDB_QUEUE_FUNCTION_%02d", found);
        calls = open_block(name, &calls_handle);
        if (calls) {
          program = found;
          told = before = read_call(calls);                /* an old call, from before this app was opened */
          voice_heard = 1;
          ihu_log(L"[voice] reading along with program %d", found);
        }
      }
      if (!calls && !logged) { logged = true; ihu_log(L"[voice] not found yet: %s", !list ? L"no list of programs" : found == NOTHING ? L"Android Auto is not in the list" : L"it has no calls"); }
    }
    if (!calls) continue;

    /* A call is written word by word over the one before it, so it counts once it was read twice the same. */
    Call c = read_call(calls);
    bool twice = c.key == before.key && c.kind == before.kind;
    before = c;
    if (!twice || (c.key == told.key && c.kind == told.kind)) continue;
    told = c;
    if (c.kind == NOTHING) continue;
    if (lines++ < 200) ihu_log(L"[voice] button %d, %s", c.key, c.kind == PRESSED ? L"pressed" : c.kind == HELD ? L"held" : L"let go");
    tell(FROM_VOICE, c.key, c.kind);
  }
  return 0;
}
