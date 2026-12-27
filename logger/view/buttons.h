/* buttons.h - what the files of the view process share */
#pragma once
#include "view.h"

void buttons_start(QQuickView *view);                /* buttons.cpp: after the QML is loaded */

/* log.cpp: the log of what was pressed, data\buttons.csv. All of it is for the screen's thread only. */
enum { FROM_KEYS = 1, FROM_VOICE, FROM_PANEL, SOURCES = 3 };       /* the ways a button can reach this app */
enum { OTHER, PREVIOUS, PLAY, NEXT, VOICE, HOME };         /* evButton in qml/main.qml */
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
DWORD voice_thread(void *);                          /* it also calls panel_start and panel_poll */
void tell(int source, int code, int kind);           /* on that thread: something happened */
bool told_next(int *source, int *code, int *kind);   /* on the screen's thread: the next thing that happened, if any */
typedef const volatile DWORD *Block;
Block open_block(const wchar_t *name, HANDLE *h);    /* the unit's shared memory, to read: what is behind its size; or 0 */
void close_block(Block b, HANDLE h);

/* panel.cpp: the buttons that the unit's own programs are told about */
extern volatile int panel_heard;                     /* 1: there is something to read along with */
extern volatile int signals_flush;                   /* set it to have data\signals.csv written; it goes back to 0 then */
void panel_start();
void panel_poll();
