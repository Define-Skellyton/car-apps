/* explore.cpp - the search: every library on the unit, and the names of the functions in it.
 *
 * Results, in data\ and then on the USB stick as Explorer-<name>.csv:
 *   functions.csv   Library,Function,Topic     one line for each function. The names tell what a function is given, too
 *   libraries.csv   Path,Size,Read,Functions,Unnamed     every library found, also those that could not be read
 *   programs.csv    Program,Library,Size       what runs, and what each program has loaded
 * Nothing on the unit is changed but this app's own folder. Of other files not even the names are kept. */
#include "explorer.h"

enum { FILES = 6000, NAMES = 512 * 1024, LOOKED_AT = 60000, DEPTH = 8, MOST_WRITTEN = 32 * 1024 * 1024 };
enum { ATTRIBUTE_ROM_MODULE = 0x2000, ATTRIBUTE_LINK = 0x400 };

volatile int state, copy_state, libraries_done, libraries_all, functions_found, topic_found[TOPICS];
static volatile LONG copying;
static const wchar_t *const results[] = { L"functions", L"libraries", L"programs" };

/* ---- a file that is written in large pieces ---- */

struct Out { HANDLE f; DWORD n, all; bool bad; char b[16384]; };
static Out functions, libraries, programs;

static void flush(Out *o)
{
  DWORD put = 0;
  if (o->n && (!WriteFile(o->f, o->b, o->n, &put, 0) || put != o->n)) o->bad = true;
  o->n = 0;
}

static void put(Out *o, const char *s, DWORD n)
{
  while (n && !o->bad && o->all < MOST_WRITTEN) {
    DWORD k = sizeof o->b - o->n < n ? sizeof o->b - o->n : n;
    memcpy(o->b + o->n, s, k);
    o->n += k; o->all += k; s += k; n -= k;
    if (o->n == sizeof o->b) flush(o);
  }
}

static void put(Out *o, const char *s) { put(o, s, strlen(s)); }

static void put(Out *o, const wchar_t *s)                  /* a comma would begin a new column */
{
  for (; *s; s++) { char c = *s < 32 || *s > 126 || *s == L',' || *s == L'"' ? '?' : (char)*s; put(o, &c, 1); }
}

static void put(Out *o, DWORD v)
{
  wchar_t t[16];
  wsprintfW(t, L"%u", v);
  put(o, t);
}

static void part_path(wchar_t *path, int i, bool part) { wsprintfW(path, L"%sdata\\%s%s", g_base, results[i], part ? L".part" : L".csv"); }

static bool open_out(Out *o, int i, const char *title)
{
  wchar_t path[320];
  part_path(path, i, true);
  o->n = o->all = 0;
  o->bad = false;
  o->f = CreateFileW(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (o->f == INVALID_HANDLE_VALUE) { ihu_log(L"[explore] %s cannot be written, error %u", path, GetLastError()); return false; }
  put(o, title);
  return true;
}

static bool close_out(Out *o)
{
  if (o->f == INVALID_HANDLE_VALUE) return false;
  flush(o);
  bool ok = FlushFileBuffers(o->f) && !o->bad;
  CloseHandle(o->f);
  o->f = INVALID_HANDLE_VALUE;
  if (o->all >= MOST_WRITTEN) ihu_log(L"[explore] a list became too long and was cut off");
  return ok;
}

/* ---- the libraries on the unit ---- */

struct Found { DWORD path, size; bool rom, offered; };     /* path: where it begins in names */
static Found *files;
static wchar_t *names, here[300];
static DWORD many, names_n, looked_at;

static wchar_t small(wchar_t c) { return c >= L'A' && c <= L'Z' ? (wchar_t)(c + 32) : c; }

static bool begins(const wchar_t *s, const wchar_t *with) { while (*with && small(*s) == *with) s++, with++; return !*with; }

static bool is_library(const wchar_t *s, DWORD n) { return n > 4 && begins(s + n - 4, L".dll"); }

static void keep(const wchar_t *folder, const WIN32_FIND_DATAW *d)
{
  DWORD a = ihu_wcslen(folder), b = ihu_wcslen(d->cFileName);
  if (many == FILES || names_n + a + b + 2 > NAMES) return;
  Found *f = &files[many++];
  f->path = names_n;
  f->size = d->nFileSizeLow;
  f->rom = (d->dwFileAttributes & ATTRIBUTE_ROM_MODULE) != 0;
  f->offered = false;
  memcpy(names + names_n, folder, 2 * a);
  names[names_n + a] = L'\\';
  memcpy(names + names_n + a + 1, d->cFileName, 2 * b + 2);
  names_n += a + b + 2;
}

/* here: the folder, without a \ at its end. It is put back as it was */
static void walk(int depth)
{
  WIN32_FIND_DATAW *d = (WIN32_FIND_DATAW *)ihu_alloc(sizeof(WIN32_FIND_DATAW));
  DWORD n = ihu_wcslen(here);
  if (!d) return;
  here[n] = L'\\'; here[n + 1] = L'*'; here[n + 2] = 0;
  HANDLE h = FindFirstFileW(here, d);
  here[n] = 0;
  if (h != INVALID_HANDLE_VALUE) {
    do {
      DWORD k = ihu_wcslen(d->cFileName);
      if (++looked_at % 200 == 0) Sleep(1);
      if (d->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        if (d->cFileName[0] == L'.' || depth == DEPTH || n + k > 200 || (d->dwFileAttributes & ATTRIBUTE_LINK)) continue;
        if (!n && (begins(d->cFileName, L"uh") || begins(d->cFileName, L"network"))) continue;       /* USB sticks */
        here[n] = L'\\';
        memcpy(here + n + 1, d->cFileName, 2 * k + 2);
        if (!begins(here, L"\\hdd3\\qt\\0x000000eb")) walk(depth + 1);
        here[n] = 0;
      } else if (is_library(d->cFileName, k)) keep(here, d);
    } while (looked_at < LOOKED_AT && FindNextFileW(h, d));
    FindClose(h);
  }
  ihu_free(d);
}

static const wchar_t *path_of(const Found *f) { return names + f->path; }
static const wchar_t *name_of(const Found *f) { const wchar_t *p = path_of(f), *s = p; for (; *p; p++) if (*p == L'\\') s = p + 1; return s; }

/* ---- the functions in one ---- */

/* What is worth finding first. A name with one of these words in it is a hint, not more */
static const struct { const char *title; const char *words[5]; } topics[TOPICS] = {
  { "Speed", { "speed", "velocity" } },
  { "Gear and parking", { "gear", "parking", "parkbrake", "handbrake" } },
  { "Fuel and range", { "fuel", "odometer", "mileage", "tripmeter", "distancetoempty" } },
  { "Doors and locks", { "door", "tailgate", "sunroof", "carlock", "seatbelt" } },
  { "Location", { "gps", "latitude", "geolocation", "currentposition", "carposition" } },
  { "Climate", { "temperature", "climate", "hvac", "defrost" } },
  { "Microphone", { "microphone", "audioin", "voicerec", "micin", "wavein" } },
  { "Camera", { "camera", "rearview" } }
};

static bool has(const char *s, unsigned n, const char *word)
{
  unsigned k = strlen(word);
  for (unsigned i = 0; i + k <= n; i++) {
    unsigned j = 0;
    while (j < k && (s[i + j] >= 'A' && s[i + j] <= 'Z' ? s[i + j] + 32 : s[i + j]) == word[j]) j++;
    if (j == k) return true;
  }
  return false;
}

/* Qt and Windows itself are described elsewhere. Qt's names, tens of thousands, are left out, and neither counts for the topics */
static bool is_qt(const wchar_t *name) { return begins(name, L"qt5") || begins(name, L"icu"); }
static bool is_public(const wchar_t *name) { return is_qt(name) || begins(name, L"coredll") || begins(name, L"mfc") || begins(name, L"msvc"); }

static void on_name(void *with, const char *name, unsigned n)
{
  const wchar_t *library = name_of((const Found *)with);
  functions_found = functions_found + 1;
  if (is_qt(library)) return;
  put(&functions, library);
  put(&functions, ",\"", 2);                               /* the names have commas in them only by accident, but no quotes */
  for (unsigned i = 0; i < n; i++) put(&functions, name[i] == '"' ? "'" : name + i, 1);
  put(&functions, "\",", 2);
  for (int t = 0; t < TOPICS && !is_public(library); t++) {
    bool about = false;
    for (int w = 0; w < 5 && topics[t].words[w] && !about; w++) about = has(name, n, topics[t].words[w]);
    if (about) { topic_found[t] = topic_found[t] + 1; put(&functions, topics[t].title); break; }
  }
  put(&functions, "\r\n", 2);
}

static void look_into(Found *f)
{
  static const char *const ways[] = { "no", "file", "memory" };
  Table t;
  f->offered = true;
  int way = image_exports(path_of(f), f->rom, &t, on_name, f);
  put(&libraries, path_of(f));
  put(&libraries, ",");
  put(&libraries, f->size);
  put(&libraries, ",");
  put(&libraries, ways[way]);
  put(&libraries, ",");
  put(&libraries, t.names);
  put(&libraries, ",");
  put(&libraries, t.functions > t.names ? t.functions - t.names : 0);
  put(&libraries, "\r\n");
  libraries_done = libraries_done + 1;
  Sleep(2);                                                /* the unit has other things to do */
}

static void on_program(void *, const wchar_t *program, const wchar_t *library, DWORD size)
{
  put(&programs, program);
  put(&programs, ",");
  put(&programs, library);
  put(&programs, ",");
  if (*library) put(&programs, size);
  put(&programs, "\r\n");
}

/* ---- to a USB stick, which the unit shows as a folder \UH<number> ---- */

static bool copy_file(const wchar_t *from, const wchar_t *to)
{
  static BYTE piece[32768];
  DWORD n = 0, put = 0;
  HANDLE a = CreateFileW(from, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (a == INVALID_HANDLE_VALUE) return false;
  HANDLE b = CreateFileW(to, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  bool ok = b != INVALID_HANDLE_VALUE;
  while (ok) {
    ok = ReadFile(a, piece, sizeof piece, &n, 0);
    if (!ok || !n) break;
    ok = WriteFile(b, piece, n, &put, 0) && put == n;
  }
  if (b != INVALID_HANDLE_VALUE) { ok = FlushFileBuffers(b) && ok; CloseHandle(b); }
  CloseHandle(a);
  return ok;
}

static void copy_all()                                     /* the log goes too, if the search failed it is all there is */
{
  static WIN32_FIND_DATAW d;
  static wchar_t from[320], to[320];
  int result = NO_STICK;
  copy_state = COPYING;
  HANDLE h = FindFirstFileW(L"\\UH*", &d);
  if (h != INVALID_HANDLE_VALUE) {
    do {
      if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
      bool ok = true;
      for (int i = 0; i < 3 && state == DONE; i++) {
        part_path(from, i, false);
        wsprintfW(to, L"\\%s\\Explorer-%s.csv", d.cFileName, results[i]);
        ok = copy_file(from, to) && ok;
      }
      ihu_log(L"[explore] copied to %s: %d", d.cFileName, ok);
      wsprintfW(from, L"%sdata\\view.log", g_base);
      wsprintfW(to, L"\\%s\\Explorer.log", d.cFileName);
      ok = copy_file(from, to) && ok;
      if (ok) result = COPIED;
      else if (result != COPIED) result = COPY_FAILED;
    } while (FindNextFileW(h, &d));
    FindClose(h);
  }
  copy_state = result;
}

/* ---- the search ---- */

static bool explore()
{
  static const wchar_t *const first[] = { L"qtvictoriaif.dll", L"iviextension.dll", L"ipilib.dll", L"graphicslib.dll", L"nstandardlib.dll" };
  if (!files) files = (Found *)ihu_alloc(FILES * sizeof(Found));
  if (!names) names = (wchar_t *)ihu_alloc(NAMES * 2);
  if (!files || !names) { ihu_log(L"[explore] too little memory"); return false; }
  many = names_n = looked_at = 0;
  functions.f = libraries.f = programs.f = INVALID_HANDLE_VALUE;
  bool ok = open_out(&functions, 0, "Library,Function,Topic\r\n") && open_out(&libraries, 1, "Path,Size,Read,Functions,Unnamed\r\n") &&
            open_out(&programs, 2, "Program,Library,Size\r\n");
  if (ok) {
    images_start();
    programs_list(on_program, 0);
    here[0] = 0;
    walk(0);
    ihu_log(L"[explore] %u libraries among %u files and folders", many, looked_at);
    libraries_all = (int)many;
    for (int k = 0; k < 5; k++)                            /* the ones that matter most */
      for (DWORD i = 0; i < many; i++)
        if (!files[i].offered && begins(name_of(&files[i]), first[k])) look_into(&files[i]);
    for (int rom = 0; rom < 2; rom++)                      /* files first, as reading them is the safest */
      for (DWORD i = 0; i < many; i++)
        if (!files[i].offered && files[i].rom == (rom == 1)) look_into(&files[i]);
    ihu_log(L"[explore] %u functions", (DWORD)functions_found);
  }
  Out *outs[] = { &functions, &libraries, &programs };
  for (int i = 0; i < 3; i++) ok = close_out(outs[i]) && ok;
  for (int i = 0; i < 3 && ok; i++) {
    static wchar_t from[320], to[320];
    part_path(from, i, true);
    part_path(to, i, false);
    DeleteFileW(to);
    ok = MoveFileW(from, to);
  }
  return ok && many;
}

static DWORD explore_thread(void *)
{
  bool ok = explore();
  state = ok ? DONE : FAILED;
  copy_all();
  copying = 0;
  return 0;
}

static DWORD copy_thread(void *) { copy_all(); copying = 0; return 0; }

static bool run(DWORD (*thread)(void *))
{
  HANDLE t = CreateThread(0, 0, thread, 0, 0, 0);
  if (!t) { ihu_log(L"[explore] no thread, error %u", GetLastError()); return false; }
  CloseHandle(t);
  return true;
}

void explore_start()                                       /* both are only called on the screen's thread */
{
  if (copying) return;
  copying = 1;
  libraries_done = libraries_all = functions_found = 0;
  for (int i = 0; i < TOPICS; i++) topic_found[i] = 0;
  copy_state = NOT_COPIED;
  state = EXPLORING;
  if (!run(explore_thread)) { state = FAILED; copying = 0; }
}

void explore_copy()
{
  if (copying) return;
  copying = 1;
  copy_state = COPYING;
  if (!run(copy_thread)) { copy_state = COPY_FAILED; copying = 0; }
}

void explore_remember()
{
  wchar_t path[320];
  bool all = true;
  for (int i = 0; i < 3; i++) { part_path(path, i, false); all = all && ihu_file_exists(path); }
  if (all) state = DONE;
}
