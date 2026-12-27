// Explorer - the whole screen. The unit's Qt is 5.1: use QtQuick 2.0 only.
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

    // ---- set by view/explorer.cpp
    property int progress: 0                      // 0: nothing yet, 1: exploring, 2: done, 3: failed ("state" is QML's own)
    property int copyState: 0                     // 0: not copied, 1: copying, 2: copied, 3: no USB stick, 4: failed
    property int done: 0                          // libraries looked into, of all
    property int all: 0
    property int functions: 0
    property int found0: 0                        // names of functions that mention a topic
    property int found1: 0
    property int found2: 0
    property int found3: 0
    property int found4: 0
    property int found5: 0
    property int found6: 0
    property int found7: 0
    signal startAsked()
    signal copyAsked()

    property bool counted: functions > 0          // the counts are of this start; after a new start only the files are left
    property var topics: ["Speed", "Gear, parking", "Fuel, range", "Doors, locks", "Location", "Climate", "Microphone", "Camera"]
    property var found: [found0, found1, found2, found3, found4, found5, found6, found7]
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
        color: "#101820"

        MouseArea {                               // made small, a tap on the free part makes it full screen again
            anchors.fill: parent
            enabled: screen.layoutState === 3
            onClicked: screen.fullScreenAsked()
        }

        Item {
            id: free
            y: screen.banner
            width: parent.width; height: parent.height - screen.banner
            property bool tall: height > 600

            Text {
                id: title
                x: 32; y: free.tall ? 32 : 16
                text: ["Explorer", "Exploring...", "Done", "It did not work"][screen.progress]
                color: screen.progress === 3 ? "#ffc46b" : "white"
                font.pixelSize: free.tall ? 60 : 42
                font.bold: true
            }
            Text {
                id: note
                anchors { left: title.left; top: title.bottom; topMargin: 8 }
                width: parent.width - 64
                wrapMode: Text.WordWrap
                color: "#b9c7d4"
                font.pixelSize: free.tall ? 30 : 24
                text: screen.progress === 1 ? (screen.all > 0 ? "Library " + screen.done + " of " + screen.all + ", " + screen.functions + " functions" : "Looking for the car's libraries")
                    : screen.progress === 2 ? (screen.counted ? screen.functions + " functions in " + screen.all + " libraries" : "The lists of last time are still here")
                    : screen.progress === 3 ? "Explorer.log on the USB stick says why."
                    : "Lists the functions in the car's own software. It only reads. Use it while parked."
            }
            Rectangle {
                id: bar
                x: 32; width: parent.width - 64; height: 12
                anchors { top: note.bottom; topMargin: free.tall ? 20 : 10 }
                radius: 6
                color: "#1b2733"
                visible: screen.progress === 1
                Rectangle {
                    width: screen.all > 0 ? parent.width * screen.done / screen.all : 0; height: parent.height
                    radius: 6
                    color: "#2f9be0"
                }
            }

            Grid {                                // hints: how many names mention a topic
                x: 32
                anchors { top: bar.bottom; topMargin: 20 }
                visible: free.tall && screen.counted
                columns: 2; spacing: 12
                Repeater {
                    model: 8
                    Rectangle {
                        width: (free.width - 64 - 12) / 2; height: 84
                        radius: 12
                        color: "#1b2733"
                        Text {
                            anchors { left: parent.left; leftMargin: 20; verticalCenter: parent.verticalCenter }
                            text: screen.topics[index]
                            color: "#b9c7d4"
                            font.pixelSize: 30
                        }
                        Text {
                            anchors { right: parent.right; rightMargin: 20; verticalCenter: parent.verticalCenter }
                            text: screen.found[index]
                            color: screen.found[index] > 0 ? "#6fd39b" : "#5d7183"
                            font.pixelSize: 36
                            font.bold: true
                        }
                    }
                }
            }

            Text {
                anchors { left: title.left; bottom: buttons.top; bottomMargin: free.tall ? 20 : 8 }
                width: parent.width - 64
                wrapMode: Text.WordWrap
                visible: screen.progress > 1
                color: screen.copyState === 2 ? "#6fd39b" : "#ffc46b"
                font.pixelSize: free.tall ? 30 : 24
                text: ["", "Copying to the USB stick...", "Copied to the USB stick. You can take it out.", "Plug in a USB stick, then tap Copy to USB.",
                       "The USB stick could not be written."][screen.copyState]
            }
            Row {
                id: buttons
                x: 32; spacing: 16
                anchors { bottom: parent.bottom; bottomMargin: free.tall ? 40 : 16 }
                Repeater {
                    model: 2                      // 0: start, 1: copy
                    Rectangle {
                        property bool ready: index === 0 ? screen.progress !== 1 && screen.copyState !== 1 : screen.progress > 1 && screen.copyState !== 1
                        width: screen.progress < 2 ? (index === 0 ? free.width - 64 : 0) : (free.width - 64 - 16) / 2
                        height: free.tall ? 130 : 90
                        visible: width > 0
                        radius: 14
                        opacity: ready ? 1 : 0.4
                        color: area.pressed ? "#4fb2ef" : (index === 0) === (screen.progress < 2) ? "#1f7fbd" : "#2a3a49"
                        Text {
                            anchors.centerIn: parent
                            text: index === 1 ? "Copy to USB" : screen.progress === 0 ? "Start" : screen.progress === 1 ? "Exploring..." : "Start again"
                            color: "white"
                            font.pixelSize: free.tall ? 40 : 34
                            font.bold: true
                        }
                        MouseArea {
                            id: area
                            anchors.fill: parent
                            enabled: parent.ready
                            onClicked: if (index === 0) screen.startAsked(); else screen.copyAsked()
                        }
                    }
                }
            }
        }
    }
}
