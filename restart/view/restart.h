/* restart.h - what the files of the view process share */
#pragma once
#include "view.h"

void restart_ready(QQuickView *view);                /* restart.cpp: after the QML is loaded */
