// Hello World - the whole app. The unit's Qt is 5.1: use QtQuick 2.0 only.
//
// The window always covers the full 768 x 1024 screen and is see-through. The unit says which part of
// it the app may draw in, and the view process sets that in the properties below.
import QtQuick 2.0

Item {
    id: screen
    width: 768; height: 1024

    property int safeX: 0
    property int safeY: 0
    property int safeWidth: 0
    property int safeHeight: 0
    property int touchY: 0                        // where the part begins that the unit's own banner leaves free
    property int layoutState: 0                   // 3: on the home screen, 4: full screen, 0: not told
    signal fullScreenAsked()                      // the view process expects it; nothing here asks for it

    property int banner: (layoutState === 3 && touchY > safeY && touchY < safeY + safeHeight - 100) ? touchY - safeY : 0

    Rectangle {
        x: screen.safeX; y: screen.safeY
        width: screen.safeWidth > 0 ? screen.safeWidth : screen.width
        height: screen.safeHeight > 0 ? screen.safeHeight : screen.height
        color: "#101820"

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            y: screen.banner + (parent.height - screen.banner - height) / 2
            text: "Hello World"
            color: "white"
            font.pixelSize: 96
            font.bold: true
        }
    }
}
