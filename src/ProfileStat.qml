import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One bordered figure of the summary rows: a small name over a large value.
Rectangle {
    id: root
    property string title
    property string value
    property real valueSize: 2

    Layout.fillWidth: true
    Layout.preferredWidth: 1
    implicitHeight: column.implicitHeight + win.rem * 2
    color: "transparent"
    border.width: 1
    border.color: win.separatorColor

    Column {
        id: column
        anchors.centerIn: parent
        width: parent.width - win.rem * 2
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: root.title
            elide: Text.ElideRight
            font.pixelSize: win.rem * (root.valueSize < 2 ? 0.8 : 1)
            color: win.nameColor
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: root.value
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: win.rem
            font.family: win.monoFamily
            font.pixelSize: win.rem * root.valueSize
            color: win.valueColor
        }
    }
}
