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
    // keybr's KeySelector sets its keys 1 px apart and centered.
    spacing: compact ? 1 : 4
    layoutDirection: Qt.LeftToRight
    // The width of all keys on one line, for a layout to give the row, as
    // keybr's is; a Flow's own implicit width is no guide.
    readonly property real lineWidth: keys.length > 0 ? keys.length * ((compact ? win.rem * 1.5 : 56) + spacing) - spacing : 0

    Repeater {
        model: root.keys
        delegate: Rectangle {
            id: box
            required property var modelData
            readonly property bool current: modelData.codePoint === root.selectedKey
            readonly property real confidence: Math.max(0, Math.min(1, modelData.bestConfidence))
            readonly property string speed: modelData.measured ? modelData.bestSpeed.toLocaleString(Qt.locale(), 'f', root.decimals) : "—"

            width: root.compact ? win.rem * 1.5 : 56
            height: root.compact ? win.rem * 1.5 : 62
            radius: root.compact ? 0 : Math.min(4, theme.radius)
            z: current ? 1 : 0
            // Compact keys are keybr's Key: a confidence color from slow to fast,
            // the uncalibrated ones on the dimmer background, the current one outlined.
            color: root.compact ? (modelData.confidence >= 0 ? win.mix(Qt.color("#cc0000"), Qt.color("#60d788"), Math.min(1, modelData.confidence)) : (theme.light ? win.darken(theme.background, 0.05) : win.lighten(theme.background, 0.05)))
                                : current ? theme.accent : modelData.measured ? theme.colors.selection : "transparent"
            border.width: root.compact ? (current ? 3 : 1) : (modelData.measured ? 0 : 1)
            border.color: root.compact ? (current ? win.lighten(theme.foreground, 0.2) : (theme.light ? win.darken(theme.background, 0.05) : win.lighten(theme.background, 0.05))) : theme.colors.selection

            Rectangle {
                visible: !root.compact && box.modelData.measured && !box.current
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
                    font.family: root.compact ? win.monoFamily : "monospace"
                    font.pixelSize: root.compact ? win.rem : 16
                    font.bold: !root.compact && box.current
                    color: root.compact ? win.darken(theme.foreground, 0.1)
                                        : box.current ? theme.accentForeground : box.modelData.measured ? theme.foreground : Qt.alpha(theme.foreground, 0.3)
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
