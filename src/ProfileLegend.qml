import QtQuick
import QtQuick.Controls

// The colors of a chart and what each stands for.
Flow {
    id: root
    // [{ color, text }]
    property var items: []
    spacing: 18

    Repeater {
        model: root.items
        delegate: Row {
            id: entry
            required property var modelData
            spacing: 6
            Rectangle {
                width: 10
                height: 10
                y: 3
                radius: Math.min(2, theme.radius)
                color: entry.modelData.color
            }
            Label {
                text: entry.modelData.text
                font.pixelSize: 12
                color: Qt.alpha(theme.foreground, 0.55)
            }
        }
    }
}
