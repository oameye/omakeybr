import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One figure of the last lesson: its name, value, and change.
ColumnLayout {
    id: root
    property string title
    property string value
    property string detail
    // 1 better than before, -1 worse, 0 neither.
    property int trend: 0
    spacing: 2

    Label {
        text: root.title
        color: Qt.alpha(theme.foreground, 0.55)
        font.pixelSize: 12
    }
    Label {
        text: root.value
        font.pixelSize: 20
    }
    Label {
        text: root.detail
        visible: root.detail !== ""
        font.pixelSize: 12
        color: root.trend > 0 ? theme.colors.green : root.trend < 0 ? theme.colors.red : Qt.alpha(theme.foreground, 0.55)
    }
}
