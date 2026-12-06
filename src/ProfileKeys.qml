import QtQuick
import QtQuick.Controls

// The letters of the lesson with how fast each is typed and how close that
// is to the target, as practice's key strip but with the numbers. A letter
// can be clicked to select it.
Flow {
    id: root
    // ProfileModel.keys.
    property var keys: []
    property int selectedKey: 0
    property bool compact: false
    // Decimals of a speed, and its unit.
    property int decimals: 1
    property string speedUnit
    signal selected(int codePoint)
    spacing: 4

    Repeater {
        model: root.keys
        delegate: Rectangle {
            id: box
            required property var modelData
            readonly property bool current: modelData.codePoint === root.selectedKey
            readonly property real confidence: Math.max(0, Math.min(1, modelData.bestConfidence))
            readonly property string speed: modelData.measured ? modelData.bestSpeed.toLocaleString(Qt.locale(), 'f', root.decimals) : "—"

            width: root.compact ? 30 : 56
            height: root.compact ? 34 : 62
            radius: Math.min(4, theme.radius)
            color: current ? theme.accent : modelData.measured ? theme.colors.selection : "transparent"
            border.width: modelData.measured ? 0 : 1
            border.color: theme.colors.selection

            Rectangle {
                visible: box.modelData.measured && !box.current
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                height: 3
                width: parent.width * box.confidence
                color: theme.accent
            }

            Column {
                anchors.centerIn: parent
                spacing: 1
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: box.modelData.label
                    font.family: "monospace"
                    font.pixelSize: 16
                    font.bold: box.current
                    color: box.current ? theme.accentForeground : box.modelData.measured ? theme.foreground : Qt.alpha(theme.foreground, 0.3)
                }
                Label {
                    visible: !root.compact
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: box.speed
                    font.pixelSize: 11
                    color: box.current ? theme.accentForeground : Qt.alpha(theme.foreground, 0.7)
                }
                Label {
                    visible: !root.compact
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: box.modelData.measured ? qsTr("%1%").arg(Math.round(box.modelData.bestConfidence * 100).toLocaleString(Qt.locale(), 'f', 0)) : ""
                    font.pixelSize: 10
                    color: box.current ? theme.accentForeground : Qt.alpha(theme.foreground, 0.45)
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: root.selected(box.modelData.codePoint)
            }
            ToolTip.visible: hover.hovered
            ToolTip.delay: 400
            ToolTip.text: modelData.measured
                ? qsTr("%1: best %2, now %3").arg(modelData.label)
                    .arg(qsTr("%1 %2").arg(modelData.bestSpeed.toLocaleString(Qt.locale(), 'f', root.decimals)).arg(root.speedUnit))
                    .arg(qsTr("%1 %2").arg(modelData.speed.toLocaleString(Qt.locale(), 'f', root.decimals)).arg(root.speedUnit))
                : qsTr("%1: not yet measured").arg(modelData.label)
            HoverHandler { id: hover }
        }
    }
}
