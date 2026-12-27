/* big.cpp - a large picture on the 12.3-inch driver display, in the place of the navigation's map.
 *
 * GraphicsLib.dll of an IHU 3.2 has a "surface 1" of 640 x 480 on that display, with two buffers that every program can
 * reach. The navigation draws its map there. This puts a picture into both, and again whenever the navigation has drawn
 * over it, which may flicker. It leaves the display's registers alone, allocates nothing there and hides nothing.
 * What was in the buffers is put back at the end. If the program is killed, the picture stays until the navigation
 * draws again or the unit restarts.
 *
 * It is seen only while the driver display is set to show the map. It needs no sound, so the radio goes on.
 * That the surface exists, and which part of it the gauges leave free, was learnt from Android Auto+ (aaayd) and
 * SensusCarPlay (klusekP), which take the display over in another way; this code is not theirs. */
#include "dash.h"

enum { W = 640, H = 480, TOP = 34, LINES = 370 };          /* above and below TOP and LINES the display has other things */
enum { GOOD, NO_LIBRARY, NO_FILE, OTHER_SIZE, NOT_WRITABLE, NO_MEMORY };

volatile int big_wanted, big_state, big_error, big_redrawn;

struct Surface { int w, h, zero; unsigned *shown, *back; unsigned more[11]; };
struct Region { void *base, *first; unsigned first_protect, size, state, protect, type; };     /* MEMORY_BASIC_INFORMATION */

static void (*surface_info)(int, unsigned, Surface *);
static void (*surface_show)(unsigned);
static DWORD (*query)(const void *, Region *, DWORD);

static const unsigned *palette;                            /* big.pal: 256 colours, then a byte for each point */
static const unsigned char *points;
static unsigned *saved[2];

static bool writable(const unsigned *p)                    /* all of a buffer is there and may be written */
{
  Region m;
  const unsigned bytes = W * H * 4;
  memset(&m, 0, sizeof m);
  if (!p || ((unsigned)p & 3) || !query(p, &m, sizeof m)) return false;
  if (m.state != 0x1000 || (m.protect & 0x101) || !(m.protect & 0x44)) return false;     /* committed; no guard; read and write */
  unsigned at = (unsigned)p - (unsigned)m.base;
  return at < m.size && bytes <= m.size - at;
}

static int prepare()
{
  static const Function graphics[] = { { &surface_info, L"NGFX_GetSurfaceInfo" }, { &surface_show, L"NGFX_Show" } };
  static const Function core[] = { { &query, L"VirtualQuery" } };
  if (palette) return GOOD;
  if (!load(L"GraphicsLib.dll", graphics, 2) || !load(L"coredll.dll", core, 1)) return NO_LIBRARY;
  static wchar_t path[300];
  DWORD n = 0;
  wsprintfW(path, L"%sapp\\big.pal", g_base);
  void *file = ihu_read_file(path, &n);
  if (!file || n != 1024 + W * LINES) { ihu_log(L"[big] big.pal cannot be read, %u bytes", n); if (file) ihu_free(file); return NO_FILE; }
  for (int i = 0; i < 2; i++) if (!saved[i]) saved[i] = (unsigned *)ihu_alloc(W * LINES * 4);
  if (!saved[0] || !saved[1]) { ihu_free(file); return NO_MEMORY; }
  points = (const unsigned char *)file + 1024;
  palette = (const unsigned *)file;
  return GOOD;
}

static int find(unsigned *at[2])                           /* the two buffers, lower one first: which is shown changes */
{
  Surface s;
  memset(&s, 0, sizeof s);
  surface_info(0, 1, &s);
  if (s.w != W || s.h != H || s.shown == s.back) { ihu_log(L"[big] the surface is %d x %d", s.w, s.h); return OTHER_SIZE; }
  if (!writable(s.shown) || !writable(s.back)) { ihu_log(L"[big] the buffers %x and %x cannot be written", (unsigned)s.shown, (unsigned)s.back); return NOT_WRITABLE; }
  bool swap = s.shown > s.back;
  at[0] = swap ? s.back : s.shown;
  at[1] = swap ? s.shown : s.back;
  return GOOD;
}

static void paint(unsigned *to)
{
  static unsigned line[W];                                 /* the display's memory is slow to write in small pieces */
  for (int y = 0; y < LINES; y++) {
    for (int x = 0; x < W; x++) line[x] = palette[points[y * W + x]];
    memcpy(to + (TOP + y) * W, line, sizeof line);
  }
}

static bool painted_over(const unsigned *at)               /* a look at 176 points spread over it */
{
  for (int y = 11; y < LINES; y += 34)
    for (int x = 19; x < W; x += 40)
      if (at[(TOP + y) * W + x] != palette[points[y * W + x]]) return true;
  return false;
}

static int run()
{
  unsigned *at[2];
  int e = prepare();
  if (!e) e = find(at);
  if (e) return e;
  for (int i = 0; i < 2; i++) { memcpy(saved[i], at[i] + TOP * W, W * LINES * 4); paint(at[i]); }
  surface_show(1);                                         /* the navigation hides the surface when it has no map */
  ihu_log(L"[big] painted into %x and %x", (unsigned)at[0], (unsigned)at[1]);
  big_redrawn = 0;
  big_state = 1;
  DWORD shown_at = GetTickCount(), told_at = shown_at;
  while (big_wanted) {
    Sleep(15);
    for (int i = 0; i < 2; i++) if (painted_over(at[i])) { paint(at[i]); big_redrawn = big_redrawn + 1; }
    DWORD now = GetTickCount();
    if (now - shown_at > 1000) { shown_at = now; surface_show(1); }
    if (now - told_at > 30000) { told_at = now; ihu_log(L"[big] the navigation has drawn over it %d times", big_redrawn); }
  }
  for (int i = 0; i < 2; i++) if (!painted_over(at[i])) memcpy(at[i] + TOP * W, saved[i], W * LINES * 4);
  ihu_log(L"[big] ended, drawn over %d times", big_redrawn);
  return GOOD;
}

DWORD big_thread(void *)
{
  for (;; Sleep(50)) {
    if (!big_wanted) { if (big_state == 1) big_state = 0; continue; }
    int e = run();
    big_error = e;
    if (e) { ihu_log(L"[big] failed: %d", e); big_wanted = 0; big_state = 2; }
  }
  return 0;
}
