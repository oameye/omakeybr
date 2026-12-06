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
    // keybr: 1rem padding, a 1rem name and a 2rem value, all at line height 1.5.
    // Plus the 1px border on either side, outside the padding.
    implicitHeight: win.rem * (1.5 + root.valueSize * 1.5 + 2) + 2
    color: "transparent"
    border.width: 1
    border.color: (theme.light ? win.darken(theme.background, 0.05) : win.lighten(theme.background, 0.05))

    Column {
        id: column
        anchors.centerIn: parent
        width: parent.width - win.rem * 2
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            height: win.rem * 1.5
            verticalAlignment: Text.AlignVCenter
            text: root.title === "" ? "" : qsTr("%1:").arg(root.title)
            elide: Text.ElideRight
            font.pixelSize: win.rem
            color: win.lighten(theme.foreground, 0.2)
        }
        Label {
            width: parent.width
            height: win.rem * root.valueSize * 1.5
            verticalAlignment: Text.AlignVCenter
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
