// Dwarf Dash - the screen in the middle of the car. The unit's Qt is 5.1: use QtQuick 2.0 only.
// The pictures on the driver display are the work of view/dash.cpp and view/big.cpp; this only asks for them and tells how it went.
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

    property int dashState: 0                     // 0: hidden, 1: starting, 2: shown, 3: another source took the sound, 4: failed
    property int stepUnit: -1                     // how each step went; -1: not tried
    property int stepSound: -1
    property int stepSpeaker: -1                  // 0 is good here, else the unit's error number
    property int stepPicture: -1
    signal showAsked()
    signal hideAsked()

    property int bigState: 0                      // 0: hidden, 1: shown, 2: failed
    property int bigError: 0
    property int bigRedrawn: 0                    // how often the navigation had drawn over it
    signal bigShowAsked()
    signal bigHideAsked()

    function told(v, good) { return v === -1 ? "-" : v === good ? "OK" : "NO (" + v + ")"; }
    property bool on: dashState === 1 || dashState === 2
    property int banner: (layoutState === 3 && touchY > safeY && touchY < safeY + safeHeight - 100) ? touchY - safeY : 0

    // Full screen by itself, a second after the app is opened. Once only: asked for again, it could not be made small.
    Timer {
        interval: 1000
        running: screen.layoutState === 3 && !screen.opened
        onTriggered: { screen.opened = true; screen.fullScreenAsked(); }
    }
    onLayoutStateChanged: if (layoutState === 4) opened = true

    Rectangle {
        x: screen.safeX; y: screen.safeY
        width: screen.safeWidth > 0 ? screen.safeWidth : screen.width
        height: screen.safeHeight > 0 ? screen.safeHeight : screen.height
        color: "#16202b"

        MouseArea {                               // made small, a tap beside the button makes it full screen again
            anchors.fill: parent
            enabled: screen.layoutState === 3
            onClicked: screen.fullScreenAsked()
        }

        Item {
            id: free
            y: screen.banner
            width: parent.width; height: parent.height - screen.banner
            property bool tall: height > 600

            Image {
                id: dwarf
                source: "../dwarf_big.png"
                smooth: true
                width: free.tall ? 450 : 120; height: width
                anchors.horizontalCenter: parent.horizontalCenter
                y: free.tall ? 20 : 6
            }
            Text {
                id: message
                anchors { top: dwarf.bottom; topMargin: free.tall ? 14 : 4; horizontalCenter: parent.horizontalCenter }
                width: parent.width - 40
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                color: "white"
                font.pixelSize: free.tall ? 26 : 22
                text: screen.bigState === 1 ? "The big dwarf is in the map's place. Set the driver display to show the map."
                    : screen.bigState === 2 ? "The big dwarf did not work. The line below says why."
                    : ["For use while parked. Big takes the map's place. Small takes the album cover's, and the radio goes quiet.",
                       "Asking the car...",
                       "The small dwarf was sent to the driver display.",
                       "Another source is playing, so the small dwarf has left.",
                       "The car did not allow it. The line below says why."][screen.dashState]
            }
            Text {                                // to be read out, or photographed, when it does not work
                anchors { top: message.bottom; topMargin: 4; horizontalCenter: parent.horizontalCenter }
                visible: screen.stepUnit !== -1 || screen.bigState !== 0
                color: "#9fb0c0"
                font.pixelSize: 18
                text: "0.4.0   big " + ["off", "OK, redrawn " + screen.bigRedrawn, "NO (" + screen.bigError + ")"][screen.bigState]
                      + "   small: car " + screen.told(screen.stepUnit, 1) + ", sound " + screen.told(screen.stepSound, 1)
                      + ", speaker " + screen.told(screen.stepSpeaker, 0) + ", picture " + screen.told(screen.stepPicture, 1)
            }
            Row {
                anchors { bottom: parent.bottom; bottomMargin: free.tall ? 30 : 14; horizontalCenter: parent.horizontalCenter }
                spacing: 20
                Repeater {
                    model: 2                      // 0: big, 1: small
                    Rectangle {
                        property bool active: index === 0 ? screen.bigState === 1 : screen.on
                        width: 340; height: free.tall ? 100 : 80; radius: 12
                        color: button.pressed ? "#a8480f" : active ? "#3b4a59" : "#d9651e"
                        Text {
                            anchors.centerIn: parent
                            text: (parent.active ? "Hide " : "Show ") + (index === 0 ? "big dwarf" : "small dwarf")
                            color: "white"
                            font.pixelSize: 32
                            font.bold: true
                        }
                        MouseArea {
                            id: button
                            anchors.fill: parent
                            onClicked: {
                                if (index === 0) { if (parent.active) screen.bigHideAsked(); else screen.bigShowAsked(); }
                                else { if (parent.active) screen.hideAsked(); else screen.showAsked(); }
                            }
                        }
                    }
                }
            }
        }
    }
}
