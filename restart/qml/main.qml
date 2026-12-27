// Restart - the whole screen. The unit's Qt is 5.1: use QtQuick 2.0 only.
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
    signal fullScreenAsked()                      // emit it, and the view process asks the unit for full screen
    property bool opened: false                   // full screen was asked for, or given, since the app started

    // ---- view/restart.cpp
    signal restartAsked()                         // only ever emitted when the button was held to the end
    property int result: 0                        // 0: nothing asked, 1: asked, 2: refused, 3: agreed, but nothing came
    property int answer1: 0                       // what the unit answered to the two requests
    property int answer2: 0
    property int saved: 0                         // 1: the log is on a USB stick

    property int holdTime: 2000
    property int banner: (layoutState === 3 && touchY > safeY && touchY < safeY + safeHeight - 100) ? touchY - safeY : 0

    // Full screen by itself, a second after the app is opened. Once only: asked for again, it could not be made small.
    Timer {
        interval: 1000
        running: screen.layoutState === 3 && !screen.opened
        onTriggered: { screen.opened = true; screen.fullScreenAsked(); }
    }
    onLayoutStateChanged: { button.letGo(); if (layoutState === 4) opened = true }

    Rectangle {
        x: screen.safeX; y: screen.safeY
        width: screen.safeWidth > 0 ? screen.safeWidth : screen.width
        height: screen.safeHeight > 0 ? screen.safeHeight : screen.height
        color: "#101820"

        Item {
            id: free
            y: screen.banner
            width: parent.width; height: parent.height - screen.banner
            property bool tall: height > 600

            Text {
                id: title
                anchors { top: parent.top; topMargin: free.tall ? 64 : 20; horizontalCenter: parent.horizontalCenter }
                text: ["Restart the head unit", "Restarting...", "The unit refused", "Nothing happened"][screen.result]
                color: screen.result > 1 ? "#ffc46b" : "white"
                font.pixelSize: free.tall ? 60 : 44
                font.bold: true
            }
            Text {
                id: note
                anchors { top: title.bottom; topMargin: free.tall ? 24 : 8; horizontalCenter: parent.horizontalCenter }
                width: parent.width - 80
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                color: "#b9c7d4"
                font.pixelSize: free.tall ? 32 : 26
                text: screen.result === 0 ? "Only while parked. The screen, sound and camera are off until it is back."
                    : screen.result === 1 ? "The screen goes black, then the unit starts again."
                    : (free.tall ? "To restart it by hand, hold the home button below the screen until the Volvo logo shows.\n\n"
                                 : "Hold the home button until the Volvo logo shows.\n")
                      + "Answers: " + screen.answer1 + ", " + screen.answer2
                      + (screen.saved === 1 ? ". Restart.log is on the USB stick." : "")
            }

            Rectangle {
                id: button
                property real held: 0             // 0 to 1
                function letGo() { filling.stop(); held = 0 }
                visible: screen.result !== 1
                x: 40; width: parent.width - 80
                height: free.tall ? 200 : 120
                anchors { bottom: parent.bottom; bottomMargin: free.tall ? 100 : 20 }
                radius: 16
                color: "#7a2a22"
                clip: true
                Rectangle {                       // fills up while the button is held
                    width: parent.width * button.held; height: parent.height
                    radius: 16
                    color: "#d9412e"
                }
                Text {
                    anchors.centerIn: parent
                    text: area.pressed ? "Keep holding" : screen.result > 1 ? "Hold to try again" : "Hold to restart"
                    color: "white"
                    font.pixelSize: free.tall ? 52 : 42
                    font.bold: true
                }
                NumberAnimation { id: filling; target: button; property: "held"; from: 0; to: 1; duration: screen.holdTime }
                onHeldChanged: if (held === 1 && area.pressed) { letGo(); screen.restartAsked() }
                MouseArea {
                    id: area
                    anchors.fill: parent
                    onPressed: filling.start()
                    onReleased: button.letGo()
                    onCanceled: button.letGo()
                    onExited: button.letGo()
                }
            }
        }
        MouseArea {                               // made small, a tap on the free part makes it full screen again
            anchors.fill: parent
            z: -1
            enabled: screen.layoutState === 3
            onClicked: screen.fullScreenAsked()
        }
    }
}
