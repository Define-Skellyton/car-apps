/* dash.h - the two pictures on the driver display */
#pragma once
#include "view.h"

/* After the QML is loaded. Its root has the signals showAsked(), hideAsked(), bigShowAsked() and bigHideAsked(), and
 * gets the properties dashState, step..., bigState, bigError and bigRedrawn. */
void dash_start(QQuickView *view);

struct Function { void *slot; const wchar_t *name; };
bool load(const wchar_t *dll, const Function *f, int count);       /* false: something is missing, and the log says what */

/* big.cpp: the picture in the map's place */
extern volatile int big_wanted;
extern volatile int big_state;                             /* 0 hidden, 1 shown, 2 failed */
extern volatile int big_error;                             /* why it failed: see big.cpp */
extern volatile int big_redrawn;                           /* how often the navigation had drawn over it */
DWORD big_thread(void *);
