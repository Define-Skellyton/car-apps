/* exports.cpp - the table of functions that a Windows library offers to others, read from a copy of the library.
 *
 * The table: 12 the library's name, 20 how many functions, 24 how many names, 28, 32 and 36 the addresses of three
 * lists: functions, names, and which name belongs to which function. All addresses count from the start of the image. */
#include "explorer.h"

enum { MOST_NAMES = 65536, LONGEST = 2000 };

static DWORD u32(const BYTE *p) { return p[0] | (DWORD)p[1] << 8 | (DWORD)p[2] << 16 | (DWORD)p[3] << 24; }

/* ".dll" and the like at the end of a short plain text: how a table is told from other numbers */
static bool library_name(const BYTE *image, DWORD n, DWORD at)
{
  DWORD i = 0;
  if (at >= n) return false;
  for (; i < 64 && at + i < n && image[at + i]; i++) if (image[at + i] <= 32 || image[at + i] > 126) return false;
  return i > 4 && i < 64 && at + i < n && image[at + i - 4] == '.';
}

/* A library in the unit's ROM has no header in memory that says where its table is. So it is looked for */
DWORD exports_find(const BYTE *image, DWORD n)
{
  for (DWORD at = 0; n >= 40 && at <= n - 40; at += 4) {
    const BYTE *t = image + at;
    DWORD functions = u32(t + 20), names = u32(t + 24), f = u32(t + 28), a = u32(t + 32), o = u32(t + 36);
    if (u32(t) || !names || names > functions || functions > MOST_NAMES) continue;
    if (f >= n || a >= n || o >= n || functions * 4 > n - f || names * 4 > n - a || names * 2 > n - o) continue;
    if ((f & 3) || (a & 3) || (o & 1) || u32(image + a) >= n) continue;
    if (library_name(image, n, u32(t + 12))) return at;
  }
  return 0;
}

/* piece: n bytes of the image from address on, with the table in them */
bool exports_read(const BYTE *piece, DWORD address, DWORD n, DWORD table, Table *t, name_fn each, void *with)
{
  t->names = t->functions = t->skipped = 0;
  if (table < address || n < 40 || table - address > n - 40) return false;
  const BYTE *d = piece + (table - address);
  DWORD functions = u32(d + 20), names = u32(d + 24), list = u32(d + 32) - address;
  if (functions > MOST_NAMES || names > MOST_NAMES) return false;
  t->functions = functions;
  if (!names) return true;
  if (list >= n || names * 4 > n - list) return false;
  for (DWORD i = 0; i < names; i++) {
    DWORD at = u32(piece + list + 4 * i) - address, k = 0;
    if (at < n) while (k < LONGEST && k < n - at && piece[at + k] > 32 && piece[at + k] < 127) k++;
    if (!k || k == LONGEST || k == n - at || piece[at + k]) { t->skipped++; continue; }
    each(with, (const char *)piece + at, k);
    t->names++;
  }
  return true;
}
