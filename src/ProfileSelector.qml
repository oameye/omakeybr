import QtQuick
import QtQuick.Controls

// A dark selector as keybr's dropdowns, showing what the statistics cover.
Rectangle {
    id: root
    property string text

    implicitWidth: win.rem * 20
    implicitHeight: win.rem * 2
    color: theme.light ? Qt.darker(theme.background, 1.6) : win.mix(theme.background, theme.foreground, 0.25)

    Label {
        anchors.left: parent.left
        anchors.leftMargin: win.rem * 1.4
        anchors.verticalCenter: parent.verticalCenter
        text: root.text
        font.pixelSize: win.rem * 0.9
        color: theme.light ? theme.background : theme.foreground
    }
    Label {
        anchors.right: parent.right
        anchors.rightMargin: win.rem * 1.4
        anchors.verticalCenter: parent.verticalCenter
        text: "▶"
        font.pixelSize: win.rem * 0.6
        color: theme.light ? theme.background : theme.foreground
    }
}
