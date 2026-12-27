/* images.cpp - getting at a library to read its table of functions, without running anything in it.
 *
 * Most libraries are files, which are read like any other. Those in the unit's ROM cannot be read as files. For them:
 *   - the copy in this program's own memory, if the program has them loaded anyway;
 *   - a few that apps are known to load in a car (Homebrew, Dwarf Dash) are loaded the normal way;
 *   - any other is mapped "as data", for which Windows CE does not run the library's own start-up code.
 * Memory is read with ReadProcessMemory, which says no where there is nothing, instead of ending the program. */
#include "explorer.h"

enum { MOST = 16 * 1024 * 1024, PAGE = 4096, AS_DATA = 2, SELF = 66 /* GetCurrentProcess() */ };
enum { WITH_PROGRAMS = 2, WITH_LIBRARIES = 8, WITHOUT_HEAPS = 0x40000000 };

struct ProcessEntry { DWORD size, use, id, heap, module, threads, parent; int priority; DWORD flags; wchar_t file[260]; DWORD base, key; };
struct ModuleEntry { DWORD size, id, process, use_all, use; BYTE *base; DWORD length; HANDLE module; wchar_t name[260], path[260]; DWORD flags; };

static HANDLE (*snapshot)(DWORD, DWORD);
static int (*snapshot_end)(HANDLE);
static int (*first_program)(HANDLE, ProcessEntry *), (*next_program)(HANDLE, ProcessEntry *);
static int (*first_library)(HANDLE, ModuleEntry *), (*next_library)(HANDLE, ModuleEntry *);
static int (*read_memory)(HANDLE, const void *, void *, DWORD, DWORD *);
static HANDLE (*load_as)(const wchar_t *, HANDLE, DWORD);

static wchar_t small(wchar_t c) { return c >= L'A' && c <= L'Z' ? (wchar_t)(c + 32) : c; }
static bool same(const wchar_t *a, const wchar_t *b) { while (*a && small(*a) == small(*b)) a++, b++; return !*a && !*b; }
static const wchar_t *file_of(const wchar_t *path) { const wchar_t *f = path; for (; *path; path++) if (*path == L'\\') f = path + 1; return f; }
static DWORD u16(const BYTE *p) { return p[0] | (DWORD)p[1] << 8; }
static DWORD u32(const BYTE *p) { return u16(p) | u16(p + 2) << 16; }

static void *look_up(HANDLE dll, const wchar_t *name)
{
  void *at = dll ? (void *)GetProcAddressW(dll, name) : 0;
  if (!at) ihu_log(L"[images] the unit has no %s", name);
  return at;
}

void images_start()
{
  HANDLE help = LoadLibraryW(L"toolhelp.dll"), core = LoadLibraryW(L"coredll.dll");
  *(void **)&snapshot = look_up(help, L"CreateToolhelp32Snapshot");
  *(void **)&snapshot_end = look_up(help, L"CloseToolhelp32Snapshot");
  *(void **)&first_program = look_up(help, L"Process32First");
  *(void **)&next_program = look_up(help, L"Process32Next");
  *(void **)&first_library = look_up(help, L"Module32First");
  *(void **)&next_library = look_up(help, L"Module32Next");
  *(void **)&read_memory = look_up(core, L"ReadProcessMemory");
  *(void **)&load_as = look_up(core, L"LoadLibraryExW");
}

/* ---- the unit's programs and what they have loaded ---- */

void programs_list(void (*each)(void *, const wchar_t *, const wchar_t *, DWORD), void *with)
{
  static ProcessEntry p;
  static ModuleEntry m;
  if (!snapshot || !snapshot_end || !first_program || !next_program) return;
  HANDLE s = snapshot(WITH_PROGRAMS | WITHOUT_HEAPS, 0);
  if (s == INVALID_HANDLE_VALUE) { ihu_log(L"[images] no list of programs, error %u", GetLastError()); return; }
  memset(&p, 0, sizeof p);
  p.size = sizeof p;
  for (int more = first_program(s, &p); more; more = next_program(s, &p)) {
    each(with, p.file, L"", 0);
    if (!first_library || !next_library) continue;
    HANDLE l = snapshot(WITH_LIBRARIES | WITHOUT_HEAPS, p.id);
    if (l == INVALID_HANDLE_VALUE) continue;
    memset(&m, 0, sizeof m);
    m.size = sizeof m;
    for (int i = first_library(l, &m); i; i = next_library(l, &m)) each(with, p.file, m.name, m.length);
    snapshot_end(l);
  }
  snapshot_end(s);
}

static bool loaded(const wchar_t *name, BYTE **base, DWORD *length)      /* by this program */
{
  static ModuleEntry m;
  bool is = false;
  if (!snapshot || !snapshot_end || !first_library || !next_library) return false;
  HANDLE s = snapshot(WITH_LIBRARIES | WITHOUT_HEAPS, 0 /* this program */);
  if (s == INVALID_HANDLE_VALUE) return false;
  memset(&m, 0, sizeof m);
  m.size = sizeof m;
  for (int more = first_library(s, &m); more && !is; more = next_library(s, &m))
    if (same(m.name, name)) { *base = m.base; *length = m.length; is = true; }
  snapshot_end(s);
  return is;
}

/* ---- where the table is, by the image's header ---- */

struct Header { DWORD size, table, table_size, sections, first_section; };

static bool header(const BYTE *b, DWORD n, Header *h)      /* b: the first bytes of the image */
{
  if (n < 64 || b[0] != 'M' || b[1] != 'Z') return false;
  DWORD pe = u32(b + 60);
  if (pe > n || n - pe < 24 + 104 || u32(b + pe) != 0x4550 || u16(b + pe + 24) != 0x10B) return false;
  h->sections = u16(b + pe + 6);
  h->first_section = pe + 24 + u16(b + pe + 20);
  h->size = u32(b + pe + 24 + 56);
  h->table = u32(b + pe + 24 + 96);
  h->table_size = u32(b + pe + 24 + 100);
  return true;
}

/* ---- as a file ---- */

static bool read_at(HANDLE f, DWORD at, void *to, DWORD n)
{
  DWORD got = 0;
  return SetFilePointer(f, (LONG)at, 0, FILE_BEGIN) == at && ReadFile(f, to, n, &got, 0) && got == n;
}

/* could: the file can be read, whether there is a table in it or not */
static bool from_file(const wchar_t *path, Table *t, name_fn each, void *with, bool *could)
{
  static BYTE top[PAGE];
  Header h;
  DWORD n = 0;
  bool ok = false;
  HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (f == INVALID_HANDLE_VALUE) return false;
  *could = ReadFile(f, top, sizeof top, &n, 0) && n;
  if (*could && header(top, n, &h)) {
    if (!h.table || !h.table_size) ok = true;              /* it offers nothing */
    else if (h.table_size <= MOST) {
      for (DWORD i = 0; i < h.sections && !ok; i++) {
        DWORD s = h.first_section + 40 * i;
        if (s > n || n - s < 40) break;
        DWORD address = u32(top + s + 12), raw = u32(top + s + 16), at = u32(top + s + 20);
        if (h.table < address || h.table - address >= raw) continue;
        DWORD skip = h.table - address, size = h.table_size < raw - skip ? h.table_size : raw - skip;
        BYTE *b = (BYTE *)LocalAlloc(LMEM_FIXED, size);
        ok = b && read_at(f, at + skip, b, size) && exports_read(b, h.table, size, h.table, t, each, with);
        if (b) LocalFree(b);
        break;
      }
    }
  }
  CloseHandle(f);
  return ok;
}

/* ---- in memory ---- */

static DWORD copy_memory(const BYTE *from, BYTE *to, DWORD n)            /* what cannot be read stays 0; how much could */
{
  DWORD all = 0;
  for (DWORD at = 0; at < n; at += PAGE) {
    DWORD got = 0, want = n - at < PAGE ? n - at : PAGE;
    if (read_memory((HANDLE)SELF, from + at, to + at, want, &got) && got == want) all += want;
    else memset(to + at, 0, want);
  }
  return all;
}

static bool from_memory(const BYTE *base, DWORD length, Table *t, name_fn each, void *with)
{
  static BYTE top[PAGE];
  Header h;
  if (!read_memory) return false;
  bool known = copy_memory(base, top, PAGE) && header(top, PAGE, &h);
  if (known && !length) length = h.size;
  if (known && (!h.table || !h.table_size)) return true;
  DWORD from = 0, n = length;
  if (known && h.table < length && h.table_size <= length - h.table) { from = h.table; n = h.table_size; }
  if (!n || n > MOST) return false;
  BYTE *b = (BYTE *)LocalAlloc(LMEM_FIXED, n);
  if (!b) return false;
  DWORD got = copy_memory(base + from, b, n), table = from ? from : got ? exports_find(b, n) : 0;
  bool ok = table && exports_read(b, from, n, table, t, each, with);
  LocalFree(b);
  return ok;
}

/* ---- loading what cannot be read as a file ---- */

/* If the unit does not live through one of these, the app must not try it again at the next start: the name is on the disk
 * while it is tried, and goes on a list if it is still there the next time. */
static void note_path(wchar_t *to, const wchar_t *name) { wsprintfW(to, L"%sdata\\%s", g_base, name); }

static bool tried_in_vain(const wchar_t *name)
{
  static wchar_t path[320], text[64];
  wsprintfW(text, L"trying-%s", name);
  note_path(path, text);
  return ihu_file_exists(path);
}

static bool note_trying(const wchar_t *name, bool now)
{
  static wchar_t path[320], text[64];
  wsprintfW(text, L"trying-%s", name);
  note_path(path, text);
  if (!now) return DeleteFileW(path);
  HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (f == INVALID_HANDLE_VALUE) return false;
  FlushFileBuffers(f);
  CloseHandle(f);
  return true;
}

static bool known_to_load(const wchar_t *name)
{
  static const wchar_t *const names[] = { L"QtVictoriaIF.dll", L"IVIExtension.dll", L"IPILib.dll", L"NStandardLib.dll" };
  for (int i = 0; i < 4; i++) if (same(name, names[i])) return true;
  return false;
}

static bool by_loading(const wchar_t *path, const wchar_t *name, Table *t, name_fn each, void *with)
{
  BYTE *base = 0;
  DWORD length = 0;
  bool ok = false, known = known_to_load(name);
  if (ihu_wcslen(name) > 48 || (!known && !load_as)) return false;
  if (tried_in_vain(name)) { ihu_log(L"[images] %s is left out: the last try did not end", name); return false; }
  if (!note_trying(name, true)) return false;
  HANDLE m = known ? LoadLibraryW(name) : load_as(path, 0, AS_DATA);
  if (m) {
    if (!loaded(name, &base, &length)) { base = (BYTE *)((DWORD)m & ~3u); length = 0; }
    ok = from_memory(base, length, t, each, with);
    if (!known) FreeLibrary(m);                            /* the known ones stay: taking them out again is not known to work */
  } else ihu_log(L"[images] %s cannot be loaded, error %u", name, GetLastError());
  note_trying(name, false);
  return ok;
}

int image_exports(const wchar_t *path, bool in_rom, Table *t, name_fn each, void *with)
{
  const wchar_t *name = file_of(path);
  BYTE *base;
  DWORD length;
  bool could = false;
  t->names = t->functions = t->skipped = 0;
  if (!in_rom && from_file(path, t, each, with, &could)) return FROM_FILE;
  if (could) return FROM_NOTHING;                          /* it is no library, or damaged: nothing to load */
  if (loaded(name, &base, &length) && from_memory(base, length, t, each, with)) return FROM_MEMORY;
  if (t->names) return FROM_NOTHING;
  return by_loading(path, name, t, each, with) ? FROM_MEMORY : FROM_NOTHING;
}
