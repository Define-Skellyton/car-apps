/* dash.h - the picture on the driver display */
#pragma once
#include "view.h"

/* After the QML is loaded. Its root has the signals showAsked() and hideAsked(), and gets the property dashState. */
void dash_start(QQuickView *view);
