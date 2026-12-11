import QtQuick
import QtQuick.Controls

// keybr's Button (keybr-widget Button.module.less): an accent box at least
// 10rem wide and 2rem tall with a small uppercase label.
Item {
    id: button

    property string text
    readonly property real u: win.rem
    readonly property color accentLight: Qt.lighter(theme.accent, 1.25)
    signal clicked

    implicitWidth: Math.max(10 * u, label.implicitWidth + 3 * u)
    implicitHeight: 2 * u
    activeFocusOnTab: true
    opacity: enabled ? 1 : 0.7

    Rectangle {
        anchors.fill: parent
        radius: 0.25 * button.u
        color: (button.activeFocus && !hover.hovered) || (hover.hovered && button.enabled) ? button.accentLight : theme.accent
    }
    Label {
        id: label
        anchors.centerIn: parent
        width: Math.min(implicitWidth, parent.width - button.u)
        elide: Text.ElideRight
        text: button.text.toUpperCase()
        color: theme.accentForeground
        font.pixelSize: Math.round(0.85 * button.u)
    }
    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    MouseArea {
        anchors.fill: parent
        onClicked: { button.forceActiveFocus(Qt.MouseFocusReason); button.clicked() }
    }
    Keys.onPressed: event => {
        if (button.enabled && (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter)) {
            button.clicked()
            event.accepted = true
        }
    }
}
