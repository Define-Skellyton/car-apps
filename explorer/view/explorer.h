/* explorer.h - what the files of the view process share */
#pragma once
#include <ihu/ihu.h>

extern wchar_t g_base[260];                                /* main.cpp: the package folder, "\HDD3\Qt\0x000000EB\" */

/* exports.cpp: reading a library's table of functions. Only works on a copy, and trusts nothing that is in it */
typedef void (*name_fn)(void *with, const char *name, unsigned length);
struct Table { DWORD names, functions, skipped; };         /* skipped: names that are not in the piece given */
DWORD exports_find(const BYTE *image, DWORD n);            /* the address in the image where the table is, 0: none */
bool exports_read(const BYTE *piece, DWORD address, DWORD n, DWORD table, Table *t, name_fn each, void *with);

/* images.cpp: getting at a library, on the disk or in memory */
enum { FROM_NOTHING, FROM_FILE, FROM_MEMORY };
void images_start();                                       /* what this program has loaded */
int image_exports(const wchar_t *path, bool in_rom, Table *t, name_fn each, void *with);     /* FROM_..., how it was read */
void programs_list(void (*each)(void *, const wchar_t *program, const wchar_t *library, DWORD size), void *with);

/* explore.cpp: the whole search, on a thread of its own */
enum { TOPICS = 8 };
enum { NOTHING, EXPLORING, DONE, FAILED };                 /* state in qml/main.qml */
enum { NOT_COPIED, COPYING, COPIED, NO_STICK, COPY_FAILED };
extern volatile int state, copy_state, libraries_done, libraries_all, functions_found, topic_found[TOPICS];
void explore_start();
void explore_copy();
void explore_remember();                                   /* the results of an earlier search, if there are any */
