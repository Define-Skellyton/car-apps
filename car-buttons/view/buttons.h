/* buttons.h - what the files of the view process share */
#pragma once
#include "view.h"

void buttons_start(QQuickView *view);                /* buttons.cpp: after the QML is loaded */

/* log.cpp: the log of what was pressed, data\buttons.csv. All of it is for the screen's thread only. */
enum { FROM_KEYS = 1, FROM_VOICE = 2 };              /* the two ways a button can reach this app */
enum { OTHER, PREVIOUS, PLAY, NEXT, VOICE };         /* evButton in qml/main.qml */
struct Press { int source, code, kind, date, time; };          /* 20261227, 235804 */
int button_of(int source, int code);
void log_now(Press *p);                              /* puts the car's clock into it */
void log_add(const Press *p);
void log_read(void (*each)(void *, const Press *), void *with);        /* the newest ones, oldest first */
bool log_clear();
enum { COPY_NONE, COPY_DONE, COPY_NO_STICK, COPY_FAILED };     /* copyState in qml/main.qml */
int log_copy();                                      /* to every USB stick plugged in */

/* sound.cpp: next, previous and play come only to the app that has the car's sound */
enum { SOUND_OFF, SOUND_ASKING, SOUND_OURS, SOUND_TAKEN, SOUND_FAILED };       /* soundState in qml/main.qml */
extern volatile int sound_state, sound_wanted;
DWORD sound_thread(void *);

/* voice.cpp: the voice button on the steering wheel */
enum { PRESSED, HELD, RELEASED };                    /* also evKind in qml/main.qml */
extern volatile int voice_heard;                     /* 1: the place where its presses can be read was found */
DWORD voice_thread(void *);
bool voice_next(int *key, int *kind);                /* on the screen's thread: the next thing that happened, if any */
