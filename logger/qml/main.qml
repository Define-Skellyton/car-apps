// Logger - the whole screen. The unit's Qt is 5.1: use QtQuick 2.0 only.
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

    // ---- set by view/buttons.cpp
    property int soundState: 0                    // 0: off, 1: asking, 2: ours, 3: another source took the sound, 4: failed
    property int voiceHeard: 0                    // 1: presses of the voice button can be read
    property int panelHeard: 0                    // 1: the unit's own messages can be read
    property int evButton: 0                      // what happened last: the button (see names), and its code
    property int evCode: 0
    property int evSource: 0                      // 3: the code is the number of a button in the unit's own messages
    property int evKind: 0                        // 0: pressed, 1: held, 2: let go
    property int evDate: 0                        // 20261227
    property int evTime: 0                        // 235804
    property int evOld: 0                         // 1: from the saved log
    property int evCount: 0                       // goes up when all the others are set
    property int copyState: 0                     // 1: copied, 2: no USB stick, 3: failed
    property int copyCount: 0
    property int clearCount: 0
    signal startAsked()
    signal stopAsked()
    signal copyAsked()
    signal clearAsked()

    property var names: ["Unknown", "Previous", "Play / pause", "Next", "Voice", "Home"]
    property bool on: soundState === 1 || soundState === 2
    property bool logOpen: false
    property string last: ""                      // the big text
    property string lastNote: ""
    property string copyNote: ""
    property int banner: (layoutState === 3 && touchY > safeY && touchY < safeY + safeHeight - 100) ? touchY - safeY : 0

    function nameOf() { return evButton > 0 ? names[evButton] : evSource === 3 ? "Button " + evCode : names[0] + " " + evCode.toString(16) }
    function two(n) { return (n < 10 ? "0" : "") + n }
    function clock(t) { return two(Math.floor(t / 10000)) + ":" + two(Math.floor(t / 100) % 100) + ":" + two(t % 100) }
    function day(d) { return Math.floor(d / 10000) + "-" + two(Math.floor(d / 100) % 100) + "-" + two(d % 100) }

    ListModel { id: log }

    onEvCountChanged: {
        if (evCount === 0) return;
        if (evKind !== 2) {
            log.insert(0, { what: nameOf(), held: evKind === 1, day: day(evDate), at: clock(evTime) });
            if (log.count > 200) log.remove(200);
        }
        if (evOld) return;
        if (evKind !== 2) {
            last = nameOf();
            lastNote = (evKind === 1 ? "held at " : "pressed at ") + clock(evTime);
        }
        if (evButton > 0 && evButton < 5) tiles.itemAt(evButton - 1).happened(evKind);
    }
    onClearCountChanged: if (clearCount > 0) { log.clear(); last = ""; lastNote = "" }
    onCopyCountChanged: if (copyCount > 0) {
        copyNote = ["", "Copied to the USB stick as Logger.csv", "No USB stick found", "The USB stick could not be written"][copyState];
        copyNoteEnd.restart();
    }
    Timer { id: copyNoteEnd; interval: 6000; onTriggered: screen.copyNote = "" }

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

        Item {
            id: free
            y: screen.banner
            width: parent.width; height: parent.height - screen.banner
            property bool tall: height > 600

            // ---- the buttons
            Item {
                anchors.fill: parent
                visible: !screen.logOpen

                Rectangle {                       // the last button
                    id: panel
                    x: 24; y: free.tall ? 24 : 12
                    width: parent.width - 48; height: free.tall ? 300 : 96
                    radius: 14
                    color: "#1b2733"
                    Text {
                        id: big
                        anchors { horizontalCenter: parent.horizontalCenter; verticalCenter: parent.verticalCenter; verticalCenterOffset: free.tall ? -24 : -14 }
                        width: parent.width - 40
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                        text: screen.last !== "" ? screen.last : screen.soundState === 2 || screen.voiceHeard === 1 || screen.panelHeard === 1 ? "Press a button" : "Tap Start"
                        color: screen.last === "" ? "#8fa3b5" : "white"
                        font.pixelSize: free.tall ? 72 : 40
                        font.bold: true
                    }
                    Text {
                        anchors { top: big.bottom; topMargin: free.tall ? 8 : 0; horizontalCenter: parent.horizontalCenter }
                        text: screen.lastNote
                        color: "#b9c7d4"
                        font.pixelSize: free.tall ? 32 : 24
                    }
                }

                Row {
                    id: row
                    x: 24
                    anchors { top: panel.bottom; topMargin: free.tall ? 24 : 12 }
                    spacing: 12
                    Repeater {
                        id: tiles
                        model: ["previous", "play", "next", "voice"]
                        Rectangle {
                            id: tile
                            property int times: 0
                            property bool lit: false
                            property bool down: false
                            property bool ready: index === 3 ? screen.voiceHeard === 1 : screen.soundState === 2
                            function happened(kind) {
                                down = kind !== 2;
                                if (kind === 0) times++;
                                if (down) { lit = true; flash.restart(); }
                                else if (!flash.running) lit = false;
                            }
                            width: (free.width - 48 - 36) / 4; height: free.tall ? 220 : 142
                            radius: 14
                            color: lit ? "#0f8a6d" : "#1b2733"
                            Timer { id: flash; interval: 400; onTriggered: if (!tile.down) tile.lit = false }
                            Image {
                                source: "../" + modelData + ".png"
                                smooth: true
                                width: free.tall ? 84 : 56; height: width
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: free.tall ? 22 : 10
                                opacity: tile.ready || tile.lit ? 1 : 0.35
                            }
                            Text {
                                id: label
                                anchors { horizontalCenter: parent.horizontalCenter; bottom: count.top }
                                text: screen.names[index + 1]
                                color: tile.ready || tile.lit ? "white" : "#8fa3b5"
                                font.pixelSize: 24
                            }
                            Text {
                                id: count
                                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: free.tall ? 14 : 4 }
                                text: tile.times > 0 ? tile.times + "x" : tile.ready ? "ready" : index === 3 ? "not found" : "off"
                                color: "#b9c7d4"
                                font.pixelSize: free.tall ? 24 : 22
                            }
                        }
                    }
                }

                Text {
                    anchors { top: row.bottom; topMargin: 8; bottom: start.top; bottomMargin: 8; horizontalCenter: parent.horizontalCenter }
                    visible: free.tall
                    width: parent.width - 80
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    color: screen.soundState > 2 ? "#ffc46b" : "#b9c7d4"
                    font.pixelSize: 26
                    text: ["Tap Start for previous, play and next. The radio goes quiet until you tap Stop.",
                           "Asking the car...",
                           "Listening. The radio is quiet until you tap Stop.",
                           "Another source took the sound. Tap Start to listen again.",
                           "The car did not give this app its sound. Tap Start to try again."][screen.soundState]
                          + (screen.panelHeard === 1 ? "\nOther buttons show with a number." : "")
                }

                Rectangle {
                    id: start
                    x: 24
                    anchors { bottom: parent.bottom; bottomMargin: free.tall ? 28 : 12 }
                    width: (parent.width - 60) * 0.62; height: free.tall ? 96 : 84
                    radius: 12
                    color: startArea.pressed ? "#0a5f4b" : screen.on ? "#3b4a59" : "#0f8a6d"
                    Text { anchors.centerIn: parent; text: screen.on ? "Stop" : "Start"; color: "white"; font.pixelSize: 36; font.bold: true }
                    MouseArea { id: startArea; anchors.fill: parent; onClicked: if (screen.on) screen.stopAsked(); else screen.startAsked() }
                }
                Rectangle {
                    anchors { left: start.right; leftMargin: 12; right: parent.right; rightMargin: 24; bottom: start.bottom }
                    height: start.height
                    radius: 12
                    color: logArea.pressed ? "#526577" : "#3b4a59"
                    Text { anchors.centerIn: parent; text: "Log"; color: "white"; font.pixelSize: 36; font.bold: true }
                    MouseArea { id: logArea; anchors.fill: parent; onClicked: screen.logOpen = true }
                }
            }

            // ---- the log, newest first
            Item {
                anchors.fill: parent
                visible: screen.logOpen
                onVisibleChanged: clearButton.sure = false

                ListView {
                    id: list
                    anchors { left: parent.left; right: parent.right; top: parent.top; bottom: note.top; leftMargin: 24; rightMargin: 24; topMargin: 12; bottomMargin: 4 }
                    clip: true
                    model: log
                    delegate: Item {
                        width: list.width; height: 60
                        Text { x: 8; anchors.verticalCenter: parent.verticalCenter; text: model.day; color: "#8fa3b5"; font.pixelSize: 26 }
                        Text { x: 172; anchors.verticalCenter: parent.verticalCenter; text: model.at; color: "#b9c7d4"; font.pixelSize: 26 }
                        Text { x: 310; width: parent.width - 400; elide: Text.ElideRight; anchors.verticalCenter: parent.verticalCenter; text: model.what; color: "white"; font.pixelSize: 30 }
                        Text { anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter } text: model.held ? "held" : ""; color: "#ffc46b"; font.pixelSize: 26 }
                        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: "#2a3946" }
                    }
                }
                Text {
                    anchors.centerIn: list
                    visible: log.count === 0
                    text: "No buttons pressed yet"
                    color: "#8fa3b5"
                    font.pixelSize: 32
                }
                Text {
                    id: note
                    anchors { horizontalCenter: parent.horizontalCenter; bottom: bar.top; bottomMargin: 8 }
                    height: 32
                    text: screen.copyNote
                    color: screen.copyState === 1 ? "#7fe0c4" : "#ffc46b"
                    font.pixelSize: 24
                }
                Row {
                    id: bar
                    x: 24
                    anchors { bottom: parent.bottom; bottomMargin: free.tall ? 28 : 12 }
                    spacing: 12
                    Rectangle {
                        width: (free.width - 72) / 3; height: free.tall ? 96 : 84; radius: 12
                        color: backArea.pressed ? "#0a5f4b" : "#0f8a6d"
                        Text { anchors.centerIn: parent; text: "Back"; color: "white"; font.pixelSize: 32; font.bold: true }
                        MouseArea { id: backArea; anchors.fill: parent; onClicked: screen.logOpen = false }
                    }
                    Rectangle {
                        width: (free.width - 72) / 3; height: free.tall ? 96 : 84; radius: 12
                        color: copyArea.pressed ? "#526577" : "#3b4a59"
                        Text { anchors.centerIn: parent; text: "Copy to USB"; color: "white"; font.pixelSize: 32; font.bold: true }
                        MouseArea { id: copyArea; anchors.fill: parent; onClicked: screen.copyAsked() }
                    }
                    Rectangle {
                        id: clearButton
                        property bool sure: false          // the first tap only asks
                        width: (free.width - 72) / 3; height: free.tall ? 96 : 84; radius: 12
                        color: sure ? "#b3402f" : clearArea.pressed ? "#526577" : "#3b4a59"
                        Text { anchors.centerIn: parent; text: clearButton.sure ? "Tap to clear" : "Clear"; color: "white"; font.pixelSize: 32; font.bold: true }
                        Timer { interval: 4000; running: clearButton.sure; onTriggered: clearButton.sure = false }
                        MouseArea {
                            id: clearArea
                            anchors.fill: parent
                            onClicked: { if (clearButton.sure) screen.clearAsked(); clearButton.sure = !clearButton.sure; }
                        }
                    }
                }
            }
        }
    }
}
