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
    color: theme.light ? Qt.darker(theme.background, 1.6) : win.mix(theme.background, theme.foreground, 0.25)

    Label {
        anchors.left: parent.left
        anchors.leftMargin: win.rem * 1.4
        anchors.verticalCenter: parent.verticalCenter
        text: root.text
        font.pixelSize: win.rem * 0.9
        color: theme.light ? theme.background : theme.foreground
    }
    Label {
        anchors.right: parent.right
        anchors.rightMargin: win.rem * 1.4
        anchors.verticalCenter: parent.verticalCenter
        text: popup.opened ? "▼" : "▶"
        font.pixelSize: win.rem * 0.6
        color: theme.light ? theme.background : theme.foreground
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: popup.opened ? popup.close() : popup.open()
    }

    Popup {
        id: popup
        y: root.height
        width: Math.max(root.width, list.contentItem.childrenRect.width)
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
                    font.pixelSize: win.rem * 0.9
                    font.bold: modelData.id === root.current
                    color: theme.light ? theme.background : theme.foreground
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
