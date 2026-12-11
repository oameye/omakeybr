import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Omakeybr

// keybr's layouts page (page-layouts): for a language, each of its keyboard
// layouts with how well the language's letters fall on it. The circles are
// relative key frequencies and the arcs relative key pair frequencies. Above
// them sits the custom layout designer's toggle (CustomLayoutDesignerToggler.tsx).
ArticlePage {
    id: root

    property string languageId: "en"
    readonly property var languageList: layoutsModel.languages()
    readonly property color accentL1: Qt.lighter(theme.accent, 1.12)
    readonly property color accentL2: Qt.lighter(theme.accent, 1.25)
    readonly property color accentD1: Qt.darker(theme.accent, 1.2)

    LayoutsModel { id: layoutsModel }

    function percent(fraction) { return qsTr("%1%").arg(Math.round(fraction * 100).toLocaleString(Qt.locale(), 'f', 0)) }

    // keybr's OptionList: an accent box that opens a list of 2rem rows.
    component Picker: Item {
        id: picker
        property var entries: []
        property string current
        signal picked(string id)
        readonly property int currentIndex: entries.findIndex(e => e.id === current)
        implicitWidth: 20 * root.u
        implicitHeight: 2 * root.u
        activeFocusOnTab: true
        Rectangle {
            anchors.fill: parent
            color: picker.activeFocus || drop.opened ? root.accentL2 : theme.accent
        }
        Label {
            anchors.left: parent.left
            anchors.right: arrow.left
            anchors.leftMargin: 1.5 * root.u
            anchors.verticalCenter: parent.verticalCenter
            text: picker.currentIndex >= 0 ? picker.entries[picker.currentIndex].name : ""
            elide: Text.ElideRight
            color: theme.accentForeground
            font.pixelSize: Math.round(root.u)
        }
        Label {
            id: arrow
            anchors.right: parent.right
            anchors.rightMargin: 1.5 * root.u
            anchors.verticalCenter: parent.verticalCenter
            text: "\u25B6"
            color: theme.accentForeground
            font.pixelSize: Math.round(root.u)
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: { picker.forceActiveFocus(Qt.MouseFocusReason); drop.opened ? drop.close() : drop.open() }
        }
        Keys.onPressed: event => {
            if ([Qt.Key_Space, Qt.Key_Return, Qt.Key_Enter, Qt.Key_Down].indexOf(event.key) >= 0) {
                drop.open()
                event.accepted = true
            }
        }
        Popup {
            id: drop
            y: picker.height
            width: picker.width
            height: Math.min(20 * root.u, list.contentHeight)
            padding: 0
            margins: 0
            onOpened: { list.currentIndex = Math.max(0, picker.currentIndex); list.positionViewAtIndex(list.currentIndex, ListView.Contain); list.forceActiveFocus() }
            onClosed: picker.forceActiveFocus()
            background: Rectangle { color: root.accentL1 }
            contentItem: ListView {
                id: list
                clip: true
                model: picker.entries
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { }
                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                        picker.picked(picker.entries[list.currentIndex].id)
                        drop.close()
                        event.accepted = true
                    }
                }
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    height: 2 * root.u
                    color: index === picker.currentIndex ? root.accentD1 : (ListView.isCurrentItem || rowHover.hovered) ? root.accentL2 : root.accentL1
                    Label {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.leftMargin: 1.5 * root.u
                        anchors.rightMargin: 1.5 * root.u
                        anchors.verticalCenter: parent.verticalCenter
                        text: parent.modelData.name
                        elide: Text.ElideRight
                        color: theme.accentForeground
                        font.pixelSize: Math.round(root.u)
                    }
                    HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: { picker.picked(parent.modelData.id); drop.close() }
                    }
                }
            }
        }
    }

    // One statistic as a bullet of keybr's `ul`: its name, then the value in
    // the value font, with the explanation as a tooltip.
    component Stat: ArticleItem {
        id: stat
        property string name
        property real fraction
        property string description
        lineHeightRem: 1.6
        // The monospace value already gives the line its full height.
        Layout.bottomMargin: 0
        text: qsTr("%1 <span style=\"font-family: '%2'\">%3</span>").arg(name).arg(win.monoFamily).arg(root.percent(fraction))
        HoverHandler { id: statHover }
        ToolTip.visible: statHover.hovered
        ToolTip.delay: 400
        ToolTip.text: description
    }

    // keybr unmounts the designer with the page, so leaving it closes the designer.
    StackLayout.onIsCurrentItemChanged: if (!StackLayout.isCurrentItem) layoutDesigner.close()

    RowLayout {
        Layout.fillWidth: true
        visible: !layoutDesigner.open
        Item { Layout.fillWidth: true }
        KeybrButton {
            objectName: "layouts.design"
            text: qsTr("Design a custom layout")
            onClicked: layoutDesigner.show()
        }
        Item { Layout.fillWidth: true }
    }
    CustomLayoutDesigner {
        objectName: "layouts.designer"
        Layout.fillWidth: true
        visible: layoutDesigner.open
    }
    // Spacer size 3.
    Item { Layout.preferredHeight: 3 * root.u }

    ArticleText { kind: "h1"; text: qsTr("Keyboard Layouts") }
    ArticleText { text: qsTr("These charts visualize the efficiency of different keyboard layouts. An efficiency is a measure of how easy it is to type on a keyboard.") }
    ArticleText { text: qsTr("The circles show relative key frequencies, and the arcs show relative key pair frequencies.") }
    ArticleText { text: qsTr("It is easier to type when the most frequent keys are on the home row, and when the most frequent key pairs are typed with different fingers and hands. Therefore an efficient layout has the largest circles on the home row. It also has arcs that are evenly distributed across the keyboard, long and horizontal, rather than short and diagonal, because it indicates the frequent switching of fingers and hands.") }

    Repeater {
        model: [
            { name: qsTr("Keys on the home row:"), text: qsTr("The percentage of keys typed without leaving the Caps Lock row, the more the better.") },
            { name: qsTr("Keys on the top row:"), text: qsTr("The percentage of keys typed on the Tab row, the less the better.") },
            { name: qsTr("Keys on the bottom row:"), text: qsTr("The percentage of keys typed on the Shift row, the less the better.") },
            { name: qsTr("Keys typed by the same hand:"), text: qsTr("The percentage of keys typed by the same hand, the less the better.") },
            { name: qsTr("Keys typed by the same finger:"), text: qsTr("The percentage of keys typed by the same finger, the less the better.") }
        ]
        delegate: ColumnLayout {
            required property var modelData
            required property int index
            Layout.fillWidth: true
            Layout.bottomMargin: index === 4 ? root.u : 0
            spacing: 0
            Label {
                Layout.fillWidth: true
                text: parent.modelData.name
                font.bold: true
                color: win.valueColor
                lineHeightMode: Text.FixedHeight
                lineHeight: Math.round(1.5 * root.u)
                font.pixelSize: Math.round(root.u)
            }
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 2 * root.u
                text: parent.modelData.text
                wrapMode: Text.WordWrap
                color: win.valueColor
                lineHeightMode: Text.FixedHeight
                lineHeight: Math.round(1.5 * root.u)
                font.pixelSize: Math.round(root.u)
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: root.u
        spacing: root.u
        Label {
            text: qsTr("Language:")
            color: win.valueColor
            font.pixelSize: Math.round(root.u)
        }
        Picker {
            objectName: "layouts.language"
            entries: root.languageList
            current: root.languageId
            onPicked: id => root.languageId = id
        }
    }
    RowLayout {
        Layout.fillWidth: true
        // keybr's Language field is 2rem tall, the picker inside it less, and
        // its Para after: 0.3rem more above and 0.2rem more below.
        Layout.topMargin: Math.round(0.3 * root.u)
        Layout.bottomMargin: root.u + Math.round(0.2 * root.u)
        spacing: root.u
        Label {
            text: qsTr("Alphabet:")
            color: win.valueColor
            font.pixelSize: Math.round(root.u)
        }
        Label {
            Layout.fillWidth: true
            objectName: "layouts.alphabet"
            text: layoutsModel.alphabet(root.languageId)
            wrapMode: Text.WordWrap
            font.bold: true
            color: win.valueColor
            font.pixelSize: Math.round(root.u)
            horizontalAlignment: layoutsModel.rightToLeft(root.languageId) ? Text.AlignRight : Text.AlignLeft
        }
    }

    Repeater {
        model: layoutsModel.layouts(root.languageId)
        delegate: ColumnLayout {
            id: entry
            required property var modelData
            readonly property var stats: layoutsModel.stats(modelData.id, root.languageId)
            Layout.fillWidth: true
            Layout.bottomMargin: root.u
            spacing: 0

            ArticleText { kind: "h2"; text: entry.modelData.name }
            Stat {
                name: qsTr("Keys on the home row:")
                fraction: entry.stats.homeRow
                description: qsTr("The percentage of keys typed without leaving the Caps Lock row, the more the better.")
            }
            Stat {
                name: qsTr("Keys on the top row:")
                fraction: entry.stats.topRow
                description: qsTr("The percentage of keys typed on the Tab row, the less the better.")
            }
            Stat {
                name: qsTr("Keys on the bottom row:")
                fraction: entry.stats.bottomRow
                description: qsTr("The percentage of keys typed on the Shift row, the less the better.")
            }
            Stat {
                name: qsTr("Keys typed by the same hand:")
                fraction: entry.stats.sameHand
                description: qsTr("The percentage of keys typed by the same hand, the less the better.")
            }
            Stat {
                name: qsTr("Keys typed by the same finger:")
                fraction: entry.stats.sameFinger
                description: qsTr("The percentage of keys typed by the same finger, the less the better.")
                Layout.bottomMargin: root.u
            }

            ThemedKeyboard {
                id: keyboard
                objectName: "layouts.keyboard"
                Layout.fillWidth: true
                Layout.preferredHeight: implicitHeight
                layoutId: entry.modelData.id
                heatmap: entry.stats.heatmap
                normalizeHeatmap: true
                heatmapColor: Qt.alpha(theme.colors.magenta, 0.7)

                // TransitionsLayer: a curved arrow per frequent key pair.
                Canvas {
                    anchors.fill: parent
                    readonly property color ink: theme.foreground
                    onInkChanged: requestPaint()
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()
                    onPaint: {
                        const g = getContext("2d")
                        g.reset()
                        const scale = width / entry.stats.frameWidth
                        g.scale(scale, scale)
                        g.strokeStyle = ink
                        g.fillStyle = ink
                        g.lineWidth = 1
                        for (const a of entry.stats.arcs) {
                            const dx = a.x1 - a.x0, dy = a.y1 - a.y0
                            const l = Math.hypot(dx, dy)
                            const theta = Math.atan2(dy, dx)
                            const mx = a.x0 + dx / 2 + dy / 4
                            const my = a.y0 + dy / 2 - dx / 4
                            const ex = a.x1 - Math.cos(theta) * 3, ey = a.y1 - Math.sin(theta) * 3
                            g.globalAlpha = a.f * 0.9 + 0.1
                            g.beginPath()
                            g.moveTo(a.x0 + Math.cos(theta) * 3, a.y0 + Math.sin(theta) * 3)
                            g.quadraticCurveTo(mx, my, ex, ey)
                            g.stroke()
                            // The marker: 5 long and 6 wide along the end tangent.
                            const phi = Math.atan2(ey - my, ex - mx)
                            const c = Math.cos(phi), s = Math.sin(phi)
                            g.beginPath()
                            g.moveTo(ex, ey)
                            g.lineTo(ex - 5 * c - 3 * s, ey - 5 * s + 3 * c)
                            g.lineTo(ex - 5 * c + 3 * s, ey - 5 * s - 3 * c)
                            g.closePath()
                            g.fill()
                        }
                    }
                }
            }
        }
    }
}
