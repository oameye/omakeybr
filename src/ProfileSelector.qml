import QtQuick
import QtQuick.Controls

// A dark selector as keybr's dropdowns: it shows the chosen option of
// `options`, a list of {id, name}, and opens a list of them to choose from.
Rectangle {
    id: root
    property var options: []
    property string current
    signal selected(string id)
    readonly property string text: {
        for (const o of options)
            if (o.id === current)
                return o.name
        return current
    }

    implicitWidth: win.rem * 20
    implicitHeight: win.rem * 2
    color: theme.accent

    Label {
        anchors.left: parent.left
        anchors.leftMargin: win.rem * 1.4
        anchors.verticalCenter: parent.verticalCenter
        text: root.text
        font.pixelSize: win.rem
        color: theme.accentForeground
    }
    Label {
        anchors.right: parent.right
        anchors.rightMargin: win.rem * 1.4
        anchors.verticalCenter: parent.verticalCenter
        text: popup.opened ? "\u25BC" : "\u25B6"
        font.pixelSize: win.rem
        color: theme.accentForeground
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: popup.opened ? popup.close() : popup.open()
    }

    Popup {
        id: popup
        y: root.height
        // As wide as the widest option, measured from the names rather than
        // from the delegates, whose width follows the popup's.
        width: Math.max(root.width, root.options.reduce((w, o) => Math.max(w, optionMetrics.advanceWidth(o.name)), 0) + win.rem * 2.8)
        FontMetrics {
            id: optionMetrics
            font.pixelSize: win.rem
            font.bold: true
        }
        height: Math.min(list.contentHeight, win.rem * 20) + topPadding + bottomPadding
        padding: 0
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle {
            color: root.color
            border.color: win.mix(theme.background, theme.foreground, 0.4)
        }
        ListView {
            id: list
            anchors.fill: parent
            clip: true
            model: root.options
            currentIndex: root.options.findIndex(o => o.id === root.current)
            delegate: Rectangle {
                required property var modelData
                required property int index
                width: list.width
                height: win.rem * 2
                color: hover.hovered ? win.mix(root.color, theme.foreground, 0.15) : "transparent"
                Label {
                    anchors.left: parent.left
                    anchors.leftMargin: win.rem * 1.4
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.name
                    font.pixelSize: win.rem
                    font.bold: modelData.id === root.current
                    color: theme.accentForeground
                }
                HoverHandler { id: hover }
                TapHandler {
                    onTapped: {
                        popup.close()
                        root.selected(modelData.id)
                    }
                }
            }
        }
    }
}
