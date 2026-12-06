import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One bordered panel of the profile, as keybr's boxes: a centered title, the
// content, and what it shows in small print below the title.
Rectangle {
    id: root
    property string title
    property string description
    // Whether the explanations are shown.
    property bool explain: true
    default property alias content: body.data

    implicitHeight: column.implicitHeight + win.rem * 2
    color: "transparent"
    border.width: 1
    border.color: win.separatorColor

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: win.rem
        spacing: win.rem

        Label {
            text: root.title
            visible: text !== ""
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: win.rem
            color: win.valueColor
            elide: Text.ElideRight
        }
        ColumnLayout {
            id: body
            Layout.fillWidth: true
            spacing: win.rem
        }
        Label {
            text: root.description
            visible: root.explain && root.description !== ""
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            font.pixelSize: win.rem * 0.8
            color: win.nameColor
        }
    }
}
