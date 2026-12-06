import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One section of the profile: a title, what it shows, and its content.
ColumnLayout {
    id: root
    property string title
    property string description
    default property alias content: body.data
    spacing: 8

    Label {
        text: root.title
        font.pixelSize: 18
        font.bold: true
        Layout.fillWidth: true
        elide: Text.ElideRight
    }
    Label {
        text: root.description
        visible: root.description !== ""
        color: Qt.alpha(theme.foreground, 0.55)
        font.pixelSize: 12
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
    }
    ColumnLayout {
        id: body
        Layout.fillWidth: true
        Layout.topMargin: 6
        spacing: 10
    }
}
