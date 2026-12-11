import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// keybr's custom layout designer (keybr-keyboard-ui/lib/custom): a preview
// of the layout on the virtual keyboard, its keys as a table and as JSON, the
// selected key's characters, live import by typing, and layout files.
ColumnLayout {
    id: root

    readonly property real u: win.rem
    // keybr's text-color-f2, the faint text of what is not chosen or not set.
    readonly property color faintColor: win.specialColor
    readonly property color boxColor: win.darken(theme.background, 0.05)
    readonly property color boxBorder: win.darken(theme.background, 0.1)
    property int tabIndex: 0

    spacing: 0

    // CharacterInfo.tsx: a code point in a box with its number after it.
    component CharacterInfo: Row {
        id: info
        property var cell: ({ kind: "none", text: "", code: "" })
        property bool mono: false
        spacing: 0.4 * root.u
        readonly property bool boxed: cell.kind === "char" || cell.kind === "dead" || cell.kind === "ligature"
        readonly property string label: cell.kind === "space" ? qsTr("SPACE") : cell.kind === "nbsp" ? qsTr("NBSP") : ""
        readonly property font valueFont: info.mono ? Qt.font({ family: win.monoFamily, pixelSize: Math.round(root.u) }) : Qt.font({ pixelSize: Math.round(root.u) })

        Rectangle {
            visible: info.boxed
            width: Math.max(2 * root.u, glyph.implicitWidth + 0.5 * root.u)
            height: glyph.implicitHeight + 2
            radius: 0.5 * root.u
            color: root.boxColor
            border.color: root.boxBorder
            Label {
                id: glyph
                anchors.centerIn: parent
                text: info.cell.text
                font.bold: true
                font.pixelSize: Math.round(root.u)
                color: info.cell.kind === "dead" ? (theme.colors.red || "#cc0000")
                     : info.cell.kind === "ligature" ? (theme.colors.blue || "#6666ff") : win.valueColor
            }
        }
        Label {
            visible: info.label !== ""
            text: info.label
            font: info.valueFont
            color: win.valueColor
        }
        Label {
            visible: info.cell.code !== ""
            text: info.cell.code
            font: info.valueFont
            color: win.valueColor
        }
        Label {
            visible: info.cell.kind === "none"
            text: qsTr("Unassigned")
            font: info.valueFont
            color: root.faintColor
        }
    }

    // ModifierInfo.tsx.
    function modifierName(index) {
        return [qsTr("Default"), qsTr("Shift"), qsTr("AltGr"), qsTr("Shift AltGr")][index]
    }

    // One FieldList of keybr: items 2rem tall and 1rem apart. The lists
    // are 1rem apart, which the columns and margins around them give.
    component FieldList: RowLayout {
        Layout.fillWidth: true
        Layout.minimumHeight: 2 * root.u
        spacing: root.u
    }

    // Field.tsx's `size`: a fixed width of 6 or 10 rem.
    component Name: Label {
        property real rems: 6
        Layout.preferredWidth: rems * root.u
        color: win.nameColor
        font.pixelSize: Math.round(root.u)
    }

    // Tab and TabList of keybr-widget: tabs 3rem tall with separator lines, the
    // chosen one open at the bottom.
    component TabStrip: Item {
        id: strip
        property var labels: []
        property int current: 0
        signal picked(int index)
        Layout.fillWidth: true
        Layout.bottomMargin: root.u
        implicitHeight: 3 * root.u
        activeFocusOnTab: true
        Keys.onPressed: event => {
            const back = event.key === Qt.Key_Left || event.key === Qt.Key_Up
            const forward = event.key === Qt.Key_Right || event.key === Qt.Key_Down
            if (back || forward) {
                const n = labels.length
                strip.picked((current + (forward ? 1 : n - 1)) % n)
                event.accepted = true
            }
        }
        // The line under the spacers and the inactive tabs.
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: win.separatorColor }
        Row {
            Item { width: 3 * root.u; height: 3 * root.u }
            Repeater {
                model: strip.labels
                delegate: Row {
                    id: tab
                    required property string modelData
                    required property int index
                    readonly property bool active: index === strip.current
                    Item { visible: tab.index > 0; width: root.u; height: 3 * root.u }
                    Item {
                        width: Math.max(10 * root.u, label.implicitWidth + 2 * root.u)
                        height: 3 * root.u
                        Rectangle {
                            anchors.fill: parent
                            color: "transparent"
                            border.color: win.separatorColor
                            border.width: 1
                        }
                        // The chosen tab has no line at its foot.
                        Rectangle {
                            visible: tab.active
                            anchors.bottom: parent.bottom
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: parent.width - 2
                            height: 2
                            color: theme.background
                        }
                        Label {
                            id: label
                            anchors.centerIn: parent
                            text: tab.modelData
                            color: tab.active ? win.valueColor : root.faintColor
                            font.pixelSize: Math.round(root.u)
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: { strip.forceActiveFocus(Qt.MouseFocusReason); strip.picked(tab.index) }
                        }
                    }
                }
            }
        }
        Rectangle {
            visible: strip.activeFocus
            anchors.fill: parent
            color: "transparent"
            border.color: theme.accent
            border.width: 1
        }
    }

    component Notice: Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: win.errorColor
        font.pixelSize: Math.round(root.u)
    }

    ArticleText {
        text: qsTr("This is a preview of the feature that is still a work in progress.")
        horizontalAlignment: Text.AlignHCenter
    }

    TabStrip {
        labels: [qsTr("Keyboard"), qsTr("Table"), qsTr("JSON")]
        current: root.tabIndex
        onPicked: index => root.tabIndex = index
    }

    // The keyboard tab.
    ColumnLayout {
        Layout.fillWidth: true
        visible: root.tabIndex === 0
        spacing: 0

        ThemedKeyboard {
            objectName: "designer.keyboard"
            Layout.fillWidth: true
            Layout.preferredHeight: implicitHeight
            designer: layoutDesigner
            interactive: true
            depressedKeys: [layoutDesigner.selectedKey]
            onKeyClicked: id => layoutDesigner.selectKey(id)
        }

        // KeyDetails.tsx, for the selected key.
        readonly property var details: layoutDesigner.keyDetails(layoutDesigner.selectedKey)
        // The details change with the layout as well as with the key.
        Connections {
            target: layoutDesigner
            function onLayoutChanged() { detailsBox.refresh() }
            function onSelectedKeyChanged() { detailsBox.refresh() }
        }
        ColumnLayout {
            id: detailsBox
            Layout.fillWidth: true
            Layout.topMargin: root.u
            spacing: root.u
            property var details: layoutDesigner.keyDetails(layoutDesigner.selectedKey)
            function refresh() { details = layoutDesigner.keyDetails(layoutDesigner.selectedKey) }

            FieldList {
                Name { text: qsTr("Id") }
                Label {
                    objectName: "designer.keyId"
                    text: detailsBox.details.id
                    color: win.valueColor
                    font.family: win.monoFamily
                    font.pixelSize: Math.round(root.u)
                }
            }
            Repeater {
                model: [0, 2]
                delegate: FieldList {
                    id: pair
                    required property int modelData
                    Name { text: root.modifierName(pair.modelData) }
                    CharacterInfo {
                        objectName: "designer.cell" + pair.modelData
                        Layout.preferredWidth: 10 * root.u
                        mono: true
                        cell: detailsBox.details.cells[pair.modelData]
                    }
                    Name { text: root.modifierName(pair.modelData + 1) }
                    CharacterInfo {
                        objectName: "designer.cell" + (pair.modelData + 1)
                        Layout.preferredWidth: 10 * root.u
                        mono: true
                        cell: detailsBox.details.cells[pair.modelData + 1]
                    }
                    Item { Layout.fillWidth: true }
                }
            }
        }
    }

    // The table tab: LayoutTable.tsx with a header that stays.
    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(30 * root.u, tableView.contentHeight)
        visible: root.tabIndex === 1
        readonly property real keyColumn: width * 0.2
        ListView {
            id: tableView
            objectName: "designer.table"
            anchors.fill: parent
            anchors.rightMargin: root.u
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: root.tabIndex === 1 ? layoutDesigner.table() : []
            headerPositioning: ListView.OverlayHeader
            // The overlay header sits on the first rows until the list is placed.
            Component.onCompleted: positionViewAtBeginning()
            onModelChanged: positionViewAtBeginning()
            ScrollBar.vertical: ScrollBar { }
            header: Rectangle {
                z: 2
                width: tableView.width
                height: 1.5 * root.u + 1
                color: win.surfaceColor
                Row {
                    anchors.fill: parent
                    Label {
                        width: tableView.width * 0.2
                        height: parent.height
                        leftPadding: root.u
                        verticalAlignment: Text.AlignVCenter
                        text: qsTr("Key")
                        color: win.valueColor
                        font.bold: true
                        font.pixelSize: Math.round(root.u)
                    }
                    Repeater {
                        model: 4
                        Label {
                            required property int index
                            width: tableView.width * 0.2
                            height: parent.height
                            leftPadding: root.u
                            verticalAlignment: Text.AlignVCenter
                            text: root.modifierName(index)
                            color: win.valueColor
                            font.bold: true
                            font.pixelSize: Math.round(root.u)
                        }
                    }
                }
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: win.separatorColor }
            }
            delegate: Item {
                required property var modelData
                width: tableView.width
                height: 1.5 * root.u + 1
                Row {
                    anchors.fill: parent
                    Label {
                        width: tableView.width * 0.2
                        height: parent.height
                        leftPadding: root.u
                        verticalAlignment: Text.AlignVCenter
                        text: modelData.id
                        elide: Text.ElideRight
                        color: win.valueColor
                        font.pixelSize: Math.round(root.u)
                    }
                    Repeater {
                        model: 4
                        Item {
                            required property int index
                            width: tableView.width * 0.2
                            height: parent.height
                            CharacterInfo {
                                x: root.u
                                anchors.verticalCenter: parent.verticalCenter
                                cell: modelData.cells[index]
                            }
                        }
                    }
                }
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: win.separatorColor }
            }
        }
    }

    // The JSON tab: a read-only text area of 20 rows.
    ScrollView {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.round(20 * 1.5 * 0.85 * root.u + root.u)
        visible: root.tabIndex === 2
        contentWidth: availableWidth
        TextArea {
            objectName: "designer.json"
            readOnly: true
            selectByMouse: true
            wrapMode: TextEdit.Wrap
            text: layoutDesigner.json()
            color: win.valueColor
            font.pixelSize: Math.round(0.85 * root.u)
            leftPadding: root.u
            rightPadding: root.u
            topPadding: Math.round(0.5 * root.u)
            bottomPadding: Math.round(0.5 * root.u)
            background: Rectangle {
                color: theme.light ? win.lighten(theme.background, 0.03) : win.darken(theme.background, 0.02)
                border.color: theme.light ? win.darken(theme.background, 0.05) : win.lighten(theme.background, 0.05)
            }
            Connections {
                target: layoutDesigner
                function onLayoutChanged() { parent.text = layoutDesigner.json() }
            }
        }
    }

    // LiveImport.tsx: the last key typed in the box sets that key at the
    // Shift and AltGr level held.
    FieldList {
        Layout.topMargin: root.u
        Label {
            text: qsTr("Live import:")
            color: win.valueColor
            font.pixelSize: Math.round(root.u)
        }
        Rectangle {
            id: liveBox
            objectName: "designer.live"
            Layout.preferredWidth: 6 * root.u
            Layout.preferredHeight: 2 * root.u
            activeFocusOnTab: true
            color: theme.light ? win.lighten(theme.background, 0.03) : win.darken(theme.background, 0.02)
            border.color: activeFocus ? theme.accent : (theme.light ? win.darken(theme.background, 0.05) : win.lighten(theme.background, 0.05))
            Label {
                anchors.fill: parent
                anchors.leftMargin: root.u
                verticalAlignment: Text.AlignVCenter
                text: layoutDesigner.liveText
                color: win.valueColor
                font.pixelSize: Math.round(0.85 * root.u)
            }
            MouseArea { anchors.fill: parent; cursorShape: Qt.IBeamCursor; onClicked: liveBox.forceActiveFocus(Qt.MouseFocusReason) }
            Keys.onPressed: event => {
                // Tab is a key of the layout, so it must not move the focus.
                if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
                    event.accepted = true
                    return
                }
                if (event.modifiers & (Qt.ControlModifier | Qt.MetaModifier))
                    return
                const shift = (event.modifiers & Qt.ShiftModifier) !== 0
                const alt = (event.modifiers & (Qt.AltModifier | Qt.GroupSwitchModifier)) !== 0
                if (layoutDesigner.liveKey(event.nativeScanCode, event.text, shift, alt))
                    event.accepted = true
            }
        }
        // LiveInputInfo.tsx.
        Row {
            visible: layoutDesigner.liveInput.key !== undefined
            spacing: 0.4 * root.u
            Label { text: qsTr("Id"); color: win.nameColor; font.pixelSize: Math.round(root.u) }
            Label { text: layoutDesigner.liveInput.key || ""; color: win.valueColor; font.family: win.monoFamily; font.pixelSize: Math.round(root.u) }
            Item { width: 0.6 * root.u; height: 1 }
            Label { text: qsTr("Character"); color: win.nameColor; font.pixelSize: Math.round(root.u) }
            CharacterInfo { cell: layoutDesigner.liveInput.cell || ({ kind: "none", text: "", code: "" }); mono: true; anchors.verticalCenter: parent.verticalCenter }
            Item { width: 0.6 * root.u; height: 1 }
            Label { text: qsTr("Modifier"); color: win.nameColor; font.pixelSize: Math.round(root.u) }
            Label {
                text: layoutDesigner.liveInput.modifier === undefined ? "" : root.modifierName(layoutDesigner.liveInput.modifier)
                color: win.valueColor
                font.family: win.monoFamily
                font.pixelSize: Math.round(root.u)
            }
        }
        Item { Layout.fillWidth: true }
    }

    FieldList {
        Layout.topMargin: root.u
        KeybrButton { objectName: "designer.export"; text: qsTr("Export"); enabled: !layoutDesigner.busy; onClicked: layoutDesigner.exportLayout() }
        KeybrButton { objectName: "designer.import"; text: qsTr("Import"); enabled: !layoutDesigner.busy; onClicked: layoutDesigner.importLayout() }
        Item { Layout.fillWidth: true }
        KeybrButton { objectName: "designer.reset"; text: qsTr("Reset"); onClicked: layoutDesigner.clearLayout() }
    }

    // keybr reports these in a toast.
    Notice {
        objectName: "designer.notice"
        visible: layoutDesigner.notice.kind !== undefined
        text: layoutDesigner.notice.kind === "invalid" ? qsTr("Invalid layout file")
            : layoutDesigner.notice.kind === "warnings" ? (layoutDesigner.notice.warnings || []).join("\n")
            : layoutDesigner.notice.kind === "failure" ? (layoutDesigner.notice.error || "") : ""
    }
}
