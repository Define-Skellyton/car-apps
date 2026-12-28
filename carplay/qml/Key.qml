// CarPlay Large - the button. From CarPlay Full, and that from Lysview.
import QtQuick 2.0
import "Theme.js" as T

Rectangle {
    id: key
    property string label: ""
    property bool on: true                         // false: another one of its row is chosen
    property int size: 40
    signal tapped()
    radius: 18
    color: press.pressed ? T.primaryDown : on ? T.primary : T.quiet
    Text { anchors.centerIn: parent; text: key.label; color: T.onPrimary; font.pixelSize: key.size }
    MouseArea { id: press; anchors.fill: parent; onClicked: key.tapped() }
}
