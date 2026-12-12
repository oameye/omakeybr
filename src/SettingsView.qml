import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Omakeybr

// keybr's settings screen as one scrollable page: lessons, typing, keyboard,
// sounds and the data the app keeps. A change applies at once, as in the
// rest of the app, so there is nothing to confirm except what cannot be undone.
FocusScope {
    id: root

    // Characters per minute to the chosen unit, and the unit's name.
    property real speedFactor: 0.2
    property string speedUnit: "wpm"

    readonly property var v: settings.values
    readonly property string lessonType: v["lesson.type"]
    readonly property bool soundsOn: v["textInput.playSounds"] !== "none"
    readonly property color secondary: Qt.alpha(theme.foreground, 0.55)

    function speedText(cpm) {
        const x = cpm * speedFactor
        return qsTr("%1%2").arg(x.toLocaleString(Qt.locale(), 'f', 1)).arg(speedUnit)
    }

    function outcomeText(o) {
        if (o.kind === "failure")
            return o.error
        if (o.kind === "import") {
            if (o.error)
                return qsTr("Import failed: %1").arg(o.error)
            if (o.added === 0 && o.skipped === 0)
                return qsTr("The file holds no results.")
            if (o.added === 0)
                return qsTr("Nothing new: %Ln results were already stored.", "", o.skipped)
            const added = qsTr("%Ln results added.", "", o.added)
            return o.skipped > 0 ? added + " " + qsTr("%Ln results were already stored.", "", o.skipped) : added
        }
        if (o.kind === "export")
            return o.error ? qsTr("Export failed: %1").arg(o.error) : qsTr("%Ln results exported to %1.", "", o.count).arg(o.path)
        return ""
    }

    // Lets the offscreen harness and the tests look further down the page.
    function scrollTo(y) { page.contentY = Math.max(0, Math.min(y, page.contentHeight - page.height)) }

    // Building blocks. They read the settings themselves, because an inline
    // component does not see the ids of the file around it.
    // keybr's type scale and color roles from Main.qml, under short names
    // the inline components below can reach through root.
    readonly property real rem: win.rem
    function mix(a, b, t) { return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1) }
    readonly property color fg: theme.foreground
    readonly property color faint: mix(theme.foreground, theme.background, 0.2)
    readonly property color dim: mix(theme.foreground, theme.background, 0.4)
    readonly property color line: win.separatorColor
    readonly property color surface: win.surfaceColor
    readonly property color accentL1: Qt.lighter(theme.accent, 1.12)
    readonly property color accentL2: Qt.lighter(theme.accent, 1.25)
    readonly property color accentD1: Qt.darker(theme.accent, 1.2)
    // Book titles go into rich text beside bold markup, so they are escaped.
    function escapeHtml(text) {
        return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }
    readonly property int labelSize: Math.round(rem)
    readonly property int smallSize: Math.round(rem)
    readonly property string monoFamily: win.monoFamily

    component Txt: Label {
        color: root.fg
        font.pixelSize: root.labelSize
    }

    // keybr's Header level 1.
    // keybr's Header: a 2rem h1 in a 3rem line, after a 5rem Spacer that
    // collapses with the fieldset's 1rem margin.
    component Heading: Item {
        property alias text: headingText.text
        Layout.fillWidth: true
        Layout.topMargin: 4 * root.rem
        implicitHeight: 3 * root.rem
        Label {
            id: headingText
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            color: root.fg
            font.pixelSize: Math.round(2 * root.rem)
            elide: Text.ElideRight
        }
    }

    // keybr's NameValue: a muted name beside its value.
    // keybr's NameValue: --Name-color, then the value 0.2rem after it.
    component Stat: Row {
        property string name
        property string value
        spacing: 0.2 * root.rem
        Txt { id: statName; text: parent.name; color: win.nameColor }
        // keybr's Value is in the monospace font.
        Txt { anchors.baseline: statName.baseline; text: parent.value; font.family: root.monoFamily; color: win.valueColor }
    }

    // keybr's lesson Key: a square per letter, crossed out while locked.
    component PreviewKey: Rectangle {
        id: box
        property var key
        property bool current: false
        readonly property bool calibrated: key.included && key.confidence !== undefined && key.confidence >= 0
        readonly property real outline: current ? 3 : key.included && key.focused && !key.forced ? 1 : 0
        // keybr's lesson Key (keybr-lesson-ui styles.module.less), as on the
        // practice page: tinted by confidence once measured, otherwise the
        // background darkened by 5%, a hairline cross while locked, and an
        // outline outside the square for the focused key.
        width: Math.round(1.5 * root.rem)
        height: width
        color: calibrated ? win.mix(theme.colors.red || "#cc0000", theme.colors.green || "#60d788", Math.max(0, Math.min(1, key.confidence)))
             : win.darken(theme.background, 0.05)
        z: current ? 1 : 0
        Rectangle {
            visible: box.outline > 0
            anchors.fill: parent
            anchors.margins: -box.outline
            color: "transparent"
            border.width: box.outline
            border.color: win.nameColor
        }
        Canvas {
            visible: !box.key.included
            anchors.fill: parent
            property color stroke: win.valueColor
            onStrokeChanged: requestPaint()
            onPaint: {
                const c = getContext("2d")
                c.reset()
                c.strokeStyle = stroke
                // A 2px stroke in the cross's 100-unit viewBox.
                c.lineWidth = Math.max(0.5, width / 50)
                c.beginPath()
                c.moveTo(0, height)
                c.lineTo(width, 0)
                c.stroke()
            }
        }
        Label {
            anchors.centerIn: parent
            text: box.key.label
            font.family: root.monoFamily
            font.pixelSize: Math.round(root.rem)
            font.underline: box.key.forced && box.key.included
            color: win.valueColor
        }
    }

    // keybr's FieldSet: a hairline box with its legend set into the top edge.
    component FieldSet: Item {
        id: fieldSet
        property string legend
        default property alias content: body.data
        // A fieldset without a legend, as keybr's daily goal, starts at its border.
        readonly property real legendHeight: legend !== "" ? legendText.implicitHeight : 0
        Layout.fillWidth: true
        implicitHeight: legendHeight + body.implicitHeight + 2.3 * root.rem
        Rectangle {
            y: fieldSet.legendHeight / 2
            width: parent.width
            height: parent.height - y
            color: "transparent"
            border.color: root.line
        }
        Rectangle {
            visible: fieldSet.legend !== ""
            x: root.rem - 0.4 * root.rem
            width: legendText.implicitWidth + 0.8 * root.rem
            height: fieldSet.legendHeight
            color: theme.background
        }
        Txt {
            id: legendText
            x: root.rem
            text: fieldSet.legend
            color: root.faint
        }
        ColumnLayout {
            id: body
            x: root.rem
            y: fieldSet.legendHeight + 1.1 * root.rem
            width: parent.width - 2 * root.rem
            spacing: 2 * root.rem
        }
    }

    // keybr's Explainer and Description: smaller, muted, hidden by "Explain settings".
    component Help: Label {
        Layout.fillWidth: true
        visible: root.v["prefs.settings.explain"]
        wrapMode: Text.WordWrap
        // typography.less justifies every paragraph.
        horizontalAlignment: Text.AlignJustify
        font.pixelSize: root.smallSize
        lineHeightMode: Text.FixedHeight
        lineHeight: 1.5 * root.rem
        color: root.faint
        linkColor: theme.accent
        onLinkActivated: link => Qt.openUrlExternally(link)
    }

    // keybr's FieldList: one row, 1rem apart.
    component FieldRow: RowLayout {
        id: fieldRow
        property string label
        // keybr sizes the label of aligned rows in rem (its Field size).
        property real labelWidth: 0
        default property alias content: slot.data
        Layout.fillWidth: true
        Layout.minimumHeight: 2 * root.rem
        spacing: root.rem
        Txt {
            text: fieldRow.label
            visible: fieldRow.label !== ""
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: fieldRow.labelWidth > 0 ? fieldRow.labelWidth : implicitWidth
        }
        RowLayout {
            id: slot
            Layout.fillWidth: true
            spacing: root.rem
        }
    }

    // The dotted ring keybr draws around a focused control.
    component FocusRing: Rectangle {
        property Item target
        anchors.fill: parent
        anchors.margins: -2
        color: "transparent"
        border.color: root.fg
        border.width: 1
        visible: target && target.visualFocus
        opacity: 0.7
    }

    // keybr's CheckBox: a square that fills with the accent.
    component KCheck: Item {
        id: check
        property bool checked
        property string text
        property bool visualFocus: activeFocus && focusReason !== Qt.MouseFocusReason
        property int focusReason: Qt.OtherFocusReason
        signal toggled(bool on)
        implicitWidth: 2 * root.rem + (text !== "" ? 0.5 * root.rem + label.implicitWidth : 0)
        implicitHeight: 2 * root.rem
        activeFocusOnTab: true
        opacity: enabled ? 1 : 0.7
        // keybr's checkbox icon: a 1.5rem rounded outline in a 2rem box,
        // with a thin check inside when it is on.
        Rectangle {
            id: box
            width: 1.5 * root.rem
            height: width
            x: 0.2 * root.rem
            y: (parent.height - height) / 2
            radius: 0.2 * root.rem
            color: "transparent"
            border.color: theme.accent
            border.width: Math.max(1, Math.round(0.17 * root.rem))
            Canvas {
                id: tick
                anchors.fill: parent
                visible: check.checked
                property color tint: theme.accent
                onTintChanged: requestPaint()
                onWidthChanged: requestPaint()
                onPaint: {
                    const c = getContext("2d"), w = width
                    c.reset()
                    c.strokeStyle = tint
                    c.lineWidth = box.border.width
                    c.beginPath()
                    c.moveTo(w * 0.22, w * 0.5)
                    c.lineTo(w * 0.42, w * 0.7)
                    c.lineTo(w * 0.8, w * 0.3)
                    c.stroke()
                }
            }
            FocusRing { target: check }
        }
        Txt {
            id: label
            x: 2.5 * root.rem
            anchors.verticalCenter: parent.verticalCenter
            text: check.text
        }
        MouseArea {
            anchors.fill: parent
            onPressed: { check.focusReason = Qt.MouseFocusReason; check.forceActiveFocus(Qt.MouseFocusReason) }
            onClicked: check.toggled(!check.checked)
        }
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                check.toggled(!check.checked)
                event.accepted = true
            }
        }
        onActiveFocusChanged: if (activeFocus && focusReason === Qt.MouseFocusReason) focusReason = Qt.OtherFocusReason
    }

    component Check: KCheck {
        property string key
        objectName: key
        checked: !!root.v[key]
        onToggled: on => settings.set(key, on)
    }

    // keybr's RadioBox: a ring that holds a dot of the accent.
    component KRadio: Item {
        id: radio
        property bool checked
        property string text
        property bool visualFocus: activeFocus
        signal clicked
        implicitWidth: ring.width + 0.5 * root.rem + label.implicitWidth
        implicitHeight: 2 * root.rem
        activeFocusOnTab: true
        Rectangle {
            id: ring
            width: 1.4 * root.rem
            height: width
            y: (parent.height - height) / 2
            radius: width / 2
            color: "transparent"
            border.color: theme.accent
            border.width: Math.max(1, Math.round(0.15 * root.rem))
            Rectangle {
                anchors.centerIn: parent
                width: 0.7 * root.rem
                height: width
                radius: width / 2
                color: theme.accent
                visible: radio.checked
            }
            FocusRing { target: radio; radius: width / 2 }
        }
        Txt {
            id: label
            x: ring.width + 0.5 * root.rem
            anchors.verticalCenter: parent.verticalCenter
            text: radio.text
        }
        MouseArea {
            anchors.fill: parent
            onClicked: { radio.forceActiveFocus(Qt.MouseFocusReason); radio.clicked() }
        }
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                radio.clicked()
                event.accepted = true
            }
        }
    }

    // One radio box per entry of a {id, name} list, for the setting `key`.
    component Radios: Flow {
        id: radios
        property string key
        property var entries: []
        Layout.fillWidth: true
        spacing: root.rem
        Repeater {
            model: radios.entries
            delegate: KRadio {
                required property var modelData
                objectName: radios.key + ":" + modelData.id
                text: modelData.name
                checked: root.v[radios.key] === modelData.id
                onClicked: settings.set(radios.key, modelData.id)
            }
        }
    }

    // keybr's IconButton with a play or stop circle, drawn rather than
    // copied: a ring with a triangle, or with a square while playing.
    component PlayButton: Item {
        id: pb
        property bool playing: false
        signal clicked()
        implicitWidth: 2 * root.rem
        implicitHeight: 2 * root.rem
        Canvas {
            id: pbCanvas
            anchors.centerIn: parent
            width: Math.round(1.6 * root.rem)
            height: width
            property color color: pbArea.containsMouse ? root.accentL2 : theme.accent
            property bool playing: pb.playing
            onColorChanged: requestPaint()
            onPlayingChanged: requestPaint()
            onWidthChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d")
                const w = width, c = w / 2
                ctx.reset()
                ctx.strokeStyle = color
                ctx.fillStyle = color
                ctx.lineWidth = w / 12
                ctx.beginPath()
                ctx.arc(c, c, c - ctx.lineWidth / 2 - w / 24, 0, 2 * Math.PI)
                ctx.stroke()
                ctx.beginPath()
                if (playing) {
                    ctx.rect(c - w * 0.15, c - w * 0.15, w * 0.3, w * 0.3)
                } else {
                    ctx.moveTo(c - w * 0.1, c - w * 0.2)
                    ctx.lineTo(c + w * 0.2, c)
                    ctx.lineTo(c - w * 0.1, c + w * 0.2)
                    ctx.closePath()
                }
                ctx.fill()
            }
        }
        MouseArea {
            id: pbArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: pb.clicked()
        }
    }

    // keybr's Button: an accent box with small capitals.
    component KButton: Item {
        id: button
        property string text
        property bool compact: false
        // No box, only the glyph in the accent, as keybr's step buttons.
        property bool plain: false
        // A simple glyph before the text, as keybr's footer buttons have an icon.
        property string glyph
        // A drawn icon in place of the text, for a plain button.
        property string icon
        property bool visualFocus: activeFocus && !hover.hovered
        signal clicked
        implicitWidth: icon !== "" ? 2 * root.rem : plain ? label.implicitWidth + 0.5 * root.rem : Math.max(compact ? 2 * root.rem : 10 * root.rem, label.implicitWidth + 3 * root.rem)
        implicitHeight: 2 * root.rem
        activeFocusOnTab: true
        opacity: enabled ? 1 : 0.7
        Rectangle {
            anchors.fill: parent
            radius: 0.25 * root.rem
            visible: !button.plain
            color: button.visualFocus || (hover.hovered && button.enabled) ? root.accentL2 : theme.accent
        }
        ControlIcon {
            anchors.centerIn: parent
            visible: button.icon !== ""
            kind: button.icon
            size: 1.8 * root.rem
            color: hover.hovered && button.enabled ? root.accentL2 : theme.accent
        }
        Label {
            id: label
            visible: button.icon === ""
            anchors.centerIn: parent
            width: button.plain ? implicitWidth : Math.min(implicitWidth, parent.width - root.rem)
            elide: Text.ElideRight
            text: (button.glyph !== "" ? button.glyph + "  " : "") + (button.compact ? button.text : button.text.toUpperCase())
            color: button.plain ? theme.accent : theme.accentForeground
            font.pixelSize: Math.round(1.0 * root.rem)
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

    // keybr's OptionList: an accent box that opens a list of 2rem rows. `picked`
    // says what the user chose; what shows follows `current`, so a refused
    // choice shows as it was.
    component Combo: Item {
        id: combo
        property var entries: []
        property string current
        readonly property int currentIndex: indexOfCurrent()
        readonly property string currentText: currentIndex >= 0 ? entries[currentIndex].name : ""
        property bool visualFocus: activeFocus && !popup.opened
        signal picked(string id)
        signal activated(int index)
        function indexOfCurrent() {
            for (let i = 0; i < entries.length; ++i)
                if (entries[i].id === current)
                    return i
            return -1
        }
        implicitWidth: 20 * root.rem
        implicitHeight: 2 * root.rem
        activeFocusOnTab: true
        onActivated: index => picked(entries[index].id)
        Rectangle {
            anchors.fill: parent
            color: combo.visualFocus || popup.opened ? root.accentL2 : theme.accent
        }
        Label {
            anchors.left: parent.left
            anchors.right: arrow.left
            anchors.leftMargin: 1.5 * root.rem
            anchors.verticalCenter: parent.verticalCenter
            text: combo.currentText
            elide: Text.ElideRight
            color: theme.accentForeground
            font.pixelSize: Math.round(root.rem)
            // An entry that carries a font shows its name in it, as keybr's font list does.
            font.family: combo.currentIndex >= 0 && combo.entries[combo.currentIndex].family ? combo.entries[combo.currentIndex].family : win.font.family
            font.weight: combo.currentIndex >= 0 && combo.entries[combo.currentIndex].family ? combo.entries[combo.currentIndex].weight : win.font.weight
            font.italic: combo.currentIndex >= 0 && combo.entries[combo.currentIndex].family ? combo.entries[combo.currentIndex].italic : win.font.italic
        }
        Label {
            id: arrow
            anchors.right: parent.right
            anchors.rightMargin: 1.5 * root.rem
            anchors.verticalCenter: parent.verticalCenter
            // keybr's OptionListButton points right while closed.
            text: "\u25B6"
            color: theme.accentForeground
            font.pixelSize: Math.round(root.rem)
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: { combo.forceActiveFocus(Qt.MouseFocusReason); popup.opened ? popup.close() : popup.open() }
        }
        Keys.onPressed: event => {
            if ([Qt.Key_Space, Qt.Key_Return, Qt.Key_Enter, Qt.Key_Down].indexOf(event.key) >= 0) {
                popup.open()
                event.accepted = true
            }
        }
        Popup {
            id: popup
            y: combo.height
            width: combo.width
            height: Math.min(20 * root.rem, list.contentHeight)
            padding: 0
            margins: 0
            onOpened: { list.currentIndex = Math.max(0, combo.currentIndex); list.positionViewAtIndex(list.currentIndex, ListView.Contain); list.forceActiveFocus() }
            onClosed: combo.forceActiveFocus()
            background: Rectangle { color: root.accentL1 }
            contentItem: ListView {
                id: list
                clip: true
                model: combo.entries
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { }
                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                        combo.activated(list.currentIndex)
                        popup.close()
                        event.accepted = true
                    }
                }
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    height: 2 * root.rem
                    color: index === combo.currentIndex ? root.accentD1 : (ListView.isCurrentItem || rowHover.hovered) ? root.accentL2 : root.accentL1
                    Label {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.leftMargin: 1.5 * root.rem
                        anchors.rightMargin: 1.5 * root.rem
                        anchors.verticalCenter: parent.verticalCenter
                        text: parent.modelData.name
                        elide: Text.ElideRight
                        color: theme.accentForeground
                        font.pixelSize: Math.round(root.rem)
                        font.family: parent.modelData.family ? parent.modelData.family : win.font.family
                        font.weight: parent.modelData.family ? parent.modelData.weight : win.font.weight
                        font.italic: parent.modelData.family ? parent.modelData.italic : win.font.italic
                    }
                    HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: { combo.activated(parent.index); popup.close() }
                    }
                }
            }
        }
    }

    // keybr's Range: a hairline track with a round accent thumb. `factor` turns
    // the stored value into the slider's (0.01 stored is 1 shown, with a factor
    // of 100).
    component SliderField: RowLayout {
        id: field
        property string key
        property real factor: 1
        property real from: 0
        property real to: 100
        property real step: 1
        property string valueText
        property real sliderWidth: 16 * root.rem
        spacing: root.rem
        Slider {
            id: slider
            objectName: field.key
            Layout.preferredWidth: field.sliderWidth
            // The range input's own 2px margin on each side.
            Layout.leftMargin: 0.2 * root.rem
            Layout.rightMargin: 0.2 * root.rem
            // keybr's Range row is 2.4rem tall, more than a checkbox row.
            Layout.preferredHeight: 2.4 * root.rem
            padding: 0
            from: field.from
            to: field.to
            stepSize: field.step
            value: Math.round(root.v[field.key] * field.factor)
            onMoved: settings.set(field.key, value / field.factor)
            opacity: enabled ? 1 : 0.7
            background: Item {
                Rectangle {
                    y: (parent.height - height) / 2
                    width: parent.width
                    height: 1
                    color: theme.accent
                }
            }
            handle: Rectangle {
                x: slider.visualPosition * (slider.availableWidth - width)
                y: (slider.height - height) / 2
                width: 1.8 * root.rem
                height: width
                radius: width / 2
                color: slider.visualFocus || slider.pressed ? root.accentL2 : theme.accent
                border.color: root.fg
                border.width: slider.visualFocus ? 1 : 0
            }
        }
        Txt {
            text: field.valueText
            visible: field.valueText !== ""
            // NameValue's value: 1rem, in the value color.
            color: win.valueColor
            font.family: root.monoFamily
        }
    }

    // keybr's Tab and TabList: boxes with hairline edges, the active one open below.
    component KTab: Item {
        id: tab
        property string text
        property bool active
        property bool visualFocus: activeFocus
        signal clicked
        signal step(int by)
        implicitWidth: Math.max(10 * root.rem, label.implicitWidth + 2 * root.rem)
        implicitHeight: 3 * root.rem
        activeFocusOnTab: true
        Rectangle { width: 1; height: parent.height; color: root.line }
        Rectangle { x: parent.width - 1; width: 1; height: parent.height; color: root.line }
        Rectangle { width: parent.width; height: 1; color: root.line }
        Rectangle { y: parent.height - 1; width: parent.width; height: 1; color: root.line; visible: !tab.active }
        Txt {
            id: label
            anchors.centerIn: parent
            text: tab.text
            color: tab.active ? root.fg : root.dim
        }
        FocusRing { target: tab; anchors.margins: 2 }
        MouseArea {
            anchors.fill: parent
            onClicked: { tab.forceActiveFocus(Qt.MouseFocusReason); tab.clicked() }
        }
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                tab.clicked()
                event.accepted = true
            } else if (event.key === Qt.Key_Left || event.key === Qt.Key_Right) {
                tab.step((event.key === Qt.Key_Right) !== root.mirrored ? 1 : -1)
                event.accepted = true
            }
        }
    }
    readonly property bool mirrored: Qt.application.layoutDirection === Qt.RightToLeft

    // The lesson types as tabs, for the setting `key`.
    component TabList: Item {
        id: tabs
        property string key
        property var entries: []
        Layout.fillWidth: true
        implicitHeight: 3 * root.rem
        Row {
            id: tabRow
            Rectangle { width: 3 * root.rem; height: 3 * root.rem; color: "transparent"; Rectangle { y: parent.height - 1; width: parent.width; height: 1; color: root.line } }
            Repeater {
                model: tabs.entries
                delegate: Row {
                    id: slot
                    required property var modelData
                    required property int index
                    Rectangle { visible: slot.index > 0; width: root.rem; height: 3 * root.rem; color: "transparent"; Rectangle { y: parent.height - 1; width: parent.width; height: 1; color: root.line } }
                    KTab {
                        objectName: tabs.key + ":" + slot.modelData.id
                        text: slot.modelData.name
                        active: root.v[tabs.key] === slot.modelData.id
                        onClicked: settings.set(tabs.key, slot.modelData.id)
                        onStep: by => {
                            const e = tabs.entries[(slot.index + by + tabs.entries.length) % tabs.entries.length]
                            settings.set(tabs.key, e.id)
                        }
                    }
                }
            }
        }
        Rectangle { x: tabRow.width; y: parent.height - 1; width: Math.max(0, parent.width - tabRow.width); height: 1; color: root.line }
    }

    component Confirm: Dialog {
        id: confirm
        property string message
        property string acceptText
        signal confirmed
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 2 * root.rem
        // Dismissing the question, with Escape or a click outside, answers no.
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle {
            color: theme.background
            border.color: root.line
        }
        header: Txt {
            text: confirm.title
            font.pixelSize: Math.round(1.6 * root.rem)
            leftPadding: 2 * root.rem
            rightPadding: 2 * root.rem
            topPadding: 2 * root.rem
        }
        contentItem: Txt {
            text: confirm.message
            wrapMode: Text.WordWrap
            width: 40 * root.rem
        }
        footer: Item {
            implicitHeight: 4 * root.rem
            Row {
                anchors.right: parent.right
                anchors.rightMargin: 2 * root.rem
                anchors.verticalCenter: parent.verticalCenter
                spacing: root.rem
                KButton {
                    text: qsTr("Cancel")
                    onClicked: confirm.reject()
                }
                KButton {
                    objectName: "confirmAccept"
                    text: confirm.acceptText
                    onClicked: confirm.accept()
                }
            }
        }
        onAccepted: confirmed()
    }

    // Shared lesson options, each with its explanation.
    component TargetSpeed: ColumnLayout {
        Layout.fillWidth: true
        spacing: root.rem
        FieldRow {
            label: qsTr("Target typing speed:")
            SliderField {
                key: "lesson.targetSpeed"
                from: 75
                to: 750
            }
            // Steps to the next multiple of five characters per minute, as keybr's buttons do.
            // keybr's two icon buttons share one field, side by side.
            Row {
                KButton {
                    objectName: "targetSpeedDown"
                    icon: "skipPrevious"
                    compact: true
                    plain: true
                    enabled: root.v["lesson.targetSpeed"] > 75
                    onClicked: settings.set("lesson.targetSpeed", Math.ceil(root.v["lesson.targetSpeed"] / 5) * 5 - 5)
                }
                KButton {
                    objectName: "targetSpeedUp"
                    icon: "skipNext"
                    compact: true
                    plain: true
                    enabled: root.v["lesson.targetSpeed"] < 750
                    onClicked: settings.set("lesson.targetSpeed", Math.floor(root.v["lesson.targetSpeed"] / 5) * 5 + 5)
                }
            }
            Txt {
                text: root.speedText(root.v["lesson.targetSpeed"])
                color: win.valueColor
                font.family: root.monoFamily
            }
        }
        Help { text: qsTr("The target speed is used to measure the confidence level and the color of a letter. The closer to the target speed, the greener. In the guided mode a letter is only unlocked when you pass a target speed threshold. When you unlock all letters, you can increase the target speed to go back to the learning mode and unlock the letters again, this time with a higher speed threshold. We recommend to increase the target speed in modest steps only when you have all letters above the target speed.") }
    }

    component RepeatWords: ColumnLayout {
        Layout.fillWidth: true
        spacing: root.rem
        FieldRow {
            label: qsTr("Repeat each word:")
            SliderField {
                key: "lesson.repeatWords"
                from: 1
                to: 10
                sliderWidth: 12 * root.rem // keybr's Range without a size.
                valueText: Math.round(root.v["lesson.repeatWords"]).toLocaleString(Qt.locale(), 'f', 0)
            }
        }
        Help { text: qsTr("Repeat each word a number of times. Type a word for the first time to develop your muscle memory. Typing the same word consecutively should be easier.") }
    }

    component Mangling: ColumnLayout {
        Layout.fillWidth: true
        spacing: root.rem
        FieldRow {
            label: qsTr("Add capital letters:")
            SliderField {
                key: "lesson.capitals"
                factor: 100
                valueText: qsTr("%1%").arg(Math.round(root.v["lesson.capitals"] * 100).toLocaleString(Qt.locale(), 'f', 0))
            }
        }
        Help { text: qsTr("Adjust the amount of capital letters added to the lesson text. Use this option to practice typing the capital letters. We recommend to increase this value only if you have all letters above the target speed.") }
        FieldRow {
            Layout.topMargin: root.rem // keybr's 2rem between a description and the next field.
            label: qsTr("Add punctuation characters:")
            SliderField {
                key: "lesson.punctuators"
                factor: 100
                valueText: qsTr("%1%").arg(Math.round(root.v["lesson.punctuators"] * 100).toLocaleString(Qt.locale(), 'f', 0))
            }
        }
        Help { text: qsTr("Adjust the amount of basic punctuation characters added to the lesson text. Use this option to practice typing the punctuation characters. We recommend to increase this value only if you have all letters above the target speed.") }
    }

    component LessonLength: ColumnLayout {
        Layout.fillWidth: true
        spacing: root.rem
        FieldRow {
            label: qsTr("Add words to lessons:")
            SliderField {
                key: "lesson.length"
                factor: 100
                from: 1
            }
        }
        Help { text: qsTr("Adjust the number of words in the lesson text. Making lessons longer can improve your learning.") }
    }

    component TextProcessing: ColumnLayout {
        id: processing
        property string prefix
        // The custom text's third box, in the same row as keybr has it.
        property bool shuffle: false
        Layout.fillWidth: true
        spacing: root.rem
        RowLayout {
            spacing: root.rem
            Check {
                key: processing.prefix + ".lettersOnly"
                text: qsTr("Remove punctuation characters")
            }
            Check {
                key: processing.prefix + ".lowercase"
                text: qsTr("Transform to lowercase")
            }
            Check {
                visible: processing.shuffle
                key: processing.shuffle ? processing.prefix + ".randomize" : ""
                text: qsTr("Shuffle words")
            }
        }
    }

    Flickable {
        id: page
        objectName: "settingsPage"
        anchors.fill: parent
        contentWidth: width
        contentHeight: column.implicitHeight + 8 * root.rem
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {
            contentItem: Rectangle {
                implicitWidth: 0.6 * root.rem
                radius: width / 2
                color: root.dim
                opacity: parent.active ? 0.8 : 0.3
            }
        }

        ColumnLayout {
            id: column
            x: Math.max(root.rem, (page.width - width) / 2)
            y: 2 * root.rem
            width: Math.min(page.width - 2 * root.rem, 70 * root.rem)
            spacing: root.rem

            // keybr's ExplainSettings: a button at the right edge.
            RowLayout {
                Layout.fillWidth: true
                // keybr sets the heading closer to this button than the column's gap.
                Layout.bottomMargin: -2 * root.rem
                Item { Layout.fillWidth: true }
                KButton {
                    objectName: "explain"
                    text: (root.v["prefs.settings.explain"] ? "\u25BC " : "\u25BA ")
                          + (root.v["prefs.settings.explain"] ? qsTr("Hide explanations") : qsTr("Explain settings"))
                    onClicked: settings.set("prefs.settings.explain", !root.v["prefs.settings.explain"])
                }
            }

            Heading { Layout.topMargin: 2 * root.rem; text: qsTr("Lessons") }

            TabList {
                key: "lesson.type"
                entries: catalog.lessonTypes
            }
            Help {
                text: ({
                    "guided": qsTr("Generate typing lessons with random words using the phonetic rules of your language. The key set is expanded dynamically based on your performance. This mode is for the beginners."),
                    "wordlist": qsTr("Generate typing lessons from the list of the most common words of your language. All keys are included by default. This mode is for the pros."),
                    "books": qsTr("Generate typing lessons from the text of a book. All keys are included by default. This mode is for the pros."),
                    "custom": qsTr("Generate typing lessons from the words of your own custom text. All keys are included by default. This mode is for the pros."),
                    "code": qsTr("Practice punctuation characters that are specific to a programming language syntax."),
                    "numbers": qsTr("Practice numbers only.")
                })[root.lessonType]
            }

            FieldSet {
                legend: qsTr("Lesson options")
                Layout.topMargin: root.rem

            // Common words.
            ColumnLayout {
                Layout.fillWidth: true
                // A row of values ends it, which keybr follows by a field
                // list's margin rather than an explanation's.
                Layout.bottomMargin: -0.6 * root.rem
                visible: root.lessonType === "wordlist"
                spacing: root.rem
                FieldRow {
                    label: qsTr("Word list size:")
                    SliderField {
                        key: "lesson.wordList.wordListSize"
                        from: 10
                        to: 1000
                    }
                    Check {
                        key: "lesson.wordList.longWordsOnly"
                        text: qsTr("Long words only")
                    }
                }
                // keybr's read-only TextField textarea: 0.85rem text in
                // 1.5 lines, 10em tall, 1rem and 0.5rem of padding, on
                // --primary-l1 with a --primary-d1 border.
                ScrollView {
                    id: wordListView
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.round(10 * 0.85 * root.rem)
                    // The textarea's scrollbar takes its width from the text,
                    // as a browser's classic one does.
                    contentWidth: availableWidth
                    ScrollBar.vertical: ScrollBar {
                        id: wordListBar
                        parent: wordListView
                        x: wordListView.width - width - 1
                        y: 1
                        height: wordListView.height - 2
                        width: Math.round(1.6 * root.rem)
                        policy: ScrollBar.AlwaysOn
                        padding: Math.round(0.4 * root.rem)
                        contentItem: Rectangle {
                            implicitWidth: Math.round(0.8 * root.rem)
                            radius: width / 2
                            color: root.fg
                        }
                        background: Item {}
                    }
                    TextArea {
                        objectName: "wordListText"
                        readOnly: true
                        topInset: 0
                        bottomInset: 0
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                        color: root.fg
                        font.pixelSize: Math.round(0.85 * root.rem)
                        leftPadding: root.rem
                        rightPadding: root.rem + wordListBar.width
                        topPadding: Math.round(0.5 * root.rem)
                        bottomPadding: Math.round(0.5 * root.rem)
                        background: Rectangle {
                            color: theme.light ? win.lighten(theme.background, 0.03) : win.darken(theme.background, 0.02)
                            border.color: theme.light ? win.darken(theme.background, 0.05) : win.lighten(theme.background, 0.05)
                        }
                        // Rich text only for the line height, which a
                        // TextEdit has no property for: 1.5 times keybr's
                        // 0.85rem, in pixels.
                        textFormat: TextEdit.RichText
                        text: "<p style=\"line-height:" + Math.round(1.275 * root.rem) + "px\">" + root.escapeHtml(catalog.wordListText) + "</p>"
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    Layout.topMargin: Math.round(0.2 * root.rem)
                    spacing: root.rem
                    Stat { name: qsTr("Unique words:"); value: catalog.wordListStats.count.toLocaleString(Qt.locale(), 'f', 0) }
                    Stat { name: qsTr("Average word length:"); value: catalog.wordListStats.average.toLocaleString(Qt.locale(), 'f', 2) }
                }
            }

            // Books.
            ColumnLayout {
                Layout.fillWidth: true
                // It ends in a row of fields, followed by 1rem as in keybr.
                Layout.bottomMargin: -root.rem
                visible: root.lessonType === "books"
                spacing: root.rem
                FieldRow {
                    label: qsTr("Book:")
                    Combo {
                        objectName: "lesson.books.book"
                        implicitWidth: 24 * root.rem // keybr's OptionList size={24}.
                        entries: catalog.books
                        current: root.v["lesson.books.book"]
                        onPicked: id => catalog.setBook(id)
                    }
                }
                // keybr's BookPreview: a cover, then the title and author and
                // the book's counts, in a bordered box. keybr's cover images
                // are its own, so the cover is a plain block with the title.
                Rectangle {
                    objectName: "bookPreview"
                    Layout.fillWidth: true
                    Layout.bottomMargin: Math.round(0.2 * root.rem)
                    visible: catalog.bookInfo.title !== undefined
                    // As tall as keybr's 8rem cover image would make it.
                    implicitHeight: Math.max(bookDetails.implicitHeight, 8 * root.rem) + 2 * root.rem
                    color: "transparent"
                    border.color: root.line
                    Rectangle {
                        id: bookCover
                        x: root.rem
                        y: root.rem
                        width: Math.round(5.8 * root.rem)
                        height: 8 * root.rem
                        color: theme.accent
                        Label {
                            anchors.fill: parent
                            anchors.margins: 0.5 * root.rem
                            text: catalog.bookInfo.title || ""
                            wrapMode: Text.WordWrap
                            elide: Text.ElideRight
                            horizontalAlignment: Text.AlignHCenter
                            color: theme.accentForeground
                            font.pixelSize: Math.round(0.8 * root.rem)
                            font.bold: true
                        }
                    }
                    ColumnLayout {
                        id: bookDetails
                        x: bookCover.x + bookCover.width + root.rem
                        y: root.rem
                        width: parent.width - x - root.rem
                        spacing: root.rem
                        Txt {
                            Layout.fillWidth: true
                            textFormat: Text.StyledText
                            wrapMode: Text.WordWrap
                            text: qsTr("%1 by %2").arg("<b>" + root.escapeHtml(catalog.bookInfo.title || "") + "</b>")
                                                   .arg("<b>" + root.escapeHtml(catalog.bookInfo.author || "") + "</b>")
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 0.4 * root.rem
                            Stat { name: qsTr("Chapters:"); value: (catalog.bookInfo.chapters || 0).toLocaleString(Qt.locale(), 'f', 0) }
                            Stat { name: qsTr("Paragraphs:"); value: (catalog.bookInfo.paragraphs || 0).toLocaleString(Qt.locale(), 'f', 0) }
                            Stat { name: qsTr("All words:"); value: (catalog.bookInfo.words || 0).toLocaleString(Qt.locale(), 'f', 0) }
                            Stat { name: qsTr("Unique words:"); value: (catalog.bookInfo.unique || 0).toLocaleString(Qt.locale(), 'f', 0) }
                            Stat { name: qsTr("Characters:"); value: (catalog.bookInfo.characters || 0).toLocaleString(Qt.locale(), 'f', 0) }
                        }
                        Stat { name: qsTr("Average word length:"); value: (catalog.bookInfo.average || 0).toLocaleString(Qt.locale(), 'f', 2) }
                    }
                }
                // keybr's ParagraphSelector: the paragraph's number, a range
                // and previous and next buttons.
                FieldRow {
                    label: qsTr("Paragraph:")
                    visible: catalog.paragraphCount > 1
                    Txt {
                        Layout.preferredWidth: 3 * root.rem
                        horizontalAlignment: Text.AlignRight
                        text: "#" + (Math.round(root.v["lesson.books.paragraphIndex"]) + 1).toLocaleString(Qt.locale(), 'f', 0)
                    }
                    SliderField {
                        key: "lesson.books.paragraphIndex"
                        from: 0
                        to: Math.max(1, catalog.paragraphCount - 1)
                        sliderWidth: 32 * root.rem // keybr's Range size={32}.
                    }
                    // keybr's two icon buttons share one field, side by side.
                    Row {
                        KButton {
                            objectName: "paragraphPrevious"
                            icon: "skipPrevious"
                            compact: true
                            plain: true
                            enabled: root.v["lesson.books.paragraphIndex"] > 0
                            onClicked: settings.set("lesson.books.paragraphIndex", Math.round(root.v["lesson.books.paragraphIndex"]) - 1)
                        }
                        KButton {
                            objectName: "paragraphNext"
                            icon: "skipNext"
                            compact: true
                            plain: true
                            enabled: root.v["lesson.books.paragraphIndex"] < catalog.paragraphCount - 1
                            onClicked: settings.set("lesson.books.paragraphIndex", Math.round(root.v["lesson.books.paragraphIndex"]) + 1)
                        }
                    }
                }
                // keybr's ParagraphPreview: one elided italic line per
                // paragraph, the chosen one marked and underlined.
                ColumnLayout {
                    objectName: "paragraphPreview"
                    Layout.fillWidth: true
                    spacing: 0
                    Repeater {
                        model: catalog.paragraphItems
                        delegate: Item {
                            id: paragraphItem
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: Math.round(1.5 * root.labelSize)
                            RowLayout {
                                id: paragraphLine
                                width: parent.width
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 0
                                Txt {
                                    Layout.preferredWidth: 3 * root.rem
                                    horizontalAlignment: Text.AlignRight
                                    text: "#" + Number(paragraphItem.modelData.index + 1).toLocaleString(Qt.locale(), 'f', 0)
                                    color: paragraphItem.modelData.current ? root.fg : root.dim
                                }
                                Txt {
                                    Layout.preferredWidth: 2 * root.rem
                                    horizontalAlignment: Text.AlignHCenter
                                    text: paragraphItem.modelData.current ? "\u27A4" : ""
                                    color: root.fg
                                }
                                Txt {
                                    Layout.fillWidth: true
                                    text: paragraphItem.modelData.text
                                    textFormat: Text.PlainText
                                    font.italic: true
                                    elide: Text.ElideRight
                                    maximumLineCount: 1
                                    color: paragraphItem.modelData.current ? root.fg : root.dim
                                }
                            }
                            Rectangle {
                                visible: paragraphItem.modelData.current
                                anchors.bottom: parent.bottom
                                width: parent.width
                                height: 1
                                color: root.line
                            }
                        }
                    }
                }
                // keybr's Spacer size={3}, after the list's own 1rem margin.
                TextProcessing { Layout.topMargin: 2 * root.rem; prefix: "lesson.books" }
            }

            // Custom text.
            ColumnLayout {
                Layout.fillWidth: true
                // It ends in a row of fields, which keybr follows by 1rem,
                // not the 2rem after an explanation.
                Layout.bottomMargin: -root.rem
                visible: root.lessonType === "custom"
                spacing: root.rem
                // keybr's Para: "Examples:" and the titles as link buttons,
                // underlined in the text color and parted by commas.
                Label {
                    objectName: "customExamples"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    textFormat: Text.StyledText
                    color: root.fg
                    linkColor: root.fg
                    font.pixelSize: root.labelSize
                    text: qsTr("Examples:") + " " + catalog.customExamples.map((e, i) => "<a href=\"" + i + "\">" + root.escapeHtml(e.title) + "</a>").join(", ")
                    onLinkActivated: link => settings.set("lesson.customText.content", catalog.customExamples[Number(link)].content)
                    HoverHandler { cursorShape: parent.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
                }
                // The same textarea as the word list's, editable.
                ScrollView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.round(10 * 0.85 * root.rem)
                    TextArea {
                        id: customText
                        objectName: "lesson.customText.content"
                        // A plain placeholder: Material's floats up as a label.
                        Label {
                            x: customText.leftPadding
                            y: customText.topPadding
                            visible: customText.length === 0 && !customText.preeditText
                            text: qsTr("Custom text")
                            color: root.faint
                            font: customText.font
                        }
                        topInset: 0
                        bottomInset: 0
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                        color: root.fg
                        font.pixelSize: Math.round(0.85 * root.rem)
                        leftPadding: root.rem
                        rightPadding: root.rem
                        topPadding: Math.round(0.5 * root.rem)
                        bottomPadding: Math.round(0.5 * root.rem)
                        background: Rectangle {
                            color: theme.light ? win.lighten(theme.background, 0.03) : win.darken(theme.background, 0.02)
                            border.color: theme.light ? win.darken(theme.background, 0.05) : win.lighten(theme.background, 0.05)
                        }
                        text: root.v["lesson.customText.content"]
                        // A lesson is made from every committed text, so wait for a pause in typing.
                        onTextChanged: {
                            if (length > 10000)
                                remove(10000, length)
                            commit.restart()
                        }
                        onActiveFocusChanged: if (!activeFocus) commit.triggered()
                        Timer {
                            id: commit
                            interval: 400
                            onTriggered: settings.set("lesson.customText.content", customText.text)
                        }
                        Connections {
                            target: settings
                            function onChanged(key) {
                                // An example or a reset replaces what the editor holds.
                                if (key === "lesson.customText.content" && customText.text !== settings.get(key))
                                    customText.text = settings.get(key)
                            }
                        }
                    }
                }
                // keybr's FieldList: a 2rem row with the values centered in it.
                Item {
                    Layout.fillWidth: true
                    implicitHeight: Math.max(2 * root.rem, customStats.implicitHeight)
                Flow {
                    id: customStats
                    width: parent.width
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: root.rem
                    Stat { name: qsTr("All words:"); value: catalog.customStats.count.toLocaleString(Qt.locale(), 'f', 0) }
                    Stat { name: qsTr("Unique words:"); value: catalog.customStats.unique.toLocaleString(Qt.locale(), 'f', 0) }
                    Stat { name: qsTr("Average word length:"); value: catalog.customStats.average.toLocaleString(Qt.locale(), 'f', 2) }
                }
                }
                TextProcessing { prefix: "lesson.customText"; shuffle: true }
            }

            // Source code.
            ColumnLayout {
                Layout.fillWidth: true
                // As the numbers options: a 2rem row, not a range row.
                Layout.bottomMargin: -0.2 * root.rem
                visible: root.lessonType === "code"
                spacing: root.rem
                FieldRow {
                    label: qsTr("Syntax:")
                    Combo {
                        objectName: "lesson.code.syntax"
                        entries: catalog.syntaxes
                        current: root.v["lesson.code.syntax"]
                        onPicked: id => settings.set("lesson.code.syntax", id)
                    }
                    // keybr puts the grammar's flags in the Syntax row.
                    Repeater {
                        model: catalog.syntaxFlags
                        delegate: KCheck {
                            required property string modelData
                            objectName: "flag:" + modelData
                            // The flags are the grammar's own words, so they stay as they are.
                            text: modelData
                            checked: root.v["lesson.code.flags"].indexOf(modelData) >= 0
                            onToggled: on => {
                                const flags = root.v["lesson.code.flags"].filter(f => f !== modelData)
                                if (on)
                                    flags.push(modelData)
                                settings.set("lesson.code.flags", flags)
                            }
                        }
                    }
                }
                Help { text: qsTr("Generate lessons that resemble the specified programming language syntax.") }
            }

            // Numbers.
            ColumnLayout {
                Layout.fillWidth: true
                // A checkbox row is 0.2rem shorter than the range rows the
                // fieldset's padding is measured against.
                Layout.bottomMargin: -0.2 * root.rem
                visible: root.lessonType === "numbers"
                spacing: root.rem
                Check {
                    key: "lesson.numbers.benford"
                    text: qsTr("Benford’s law")
                }
                Help { text: qsTr("<a href=\"https://en.wikipedia.org/wiki/Benford's_law\">Benford’s law</a> is an observation that in many real-life numerical data sets, the leading digit is likely to be small.") }
            }

            // Options of several lesson types.
            TargetSpeed { visible: ["guided", "wordlist", "books", "custom"].indexOf(root.lessonType) >= 0 }

            ColumnLayout {
                Layout.fillWidth: true
                visible: root.lessonType === "guided"
                spacing: root.rem
                FieldRow {
                    label: qsTr("Unlock a next key only when:")
                    Check {
                        key: "lesson.guided.recoverKeys"
                        text: qsTr("The previous keys are also above the target speed")
                    }
                }
                Help { text: qsTr("When you focus on a new key, it is very likely that the speed of previous keys will decrease. If this option is disabled, you unlock a new key by raising only the focused key above the target speed. If this option is enabled, you will have to raise the focused key and all the previous keys above the target speed. This will make unlocking new keys harder. However, this will also make forgetting old keys harder.") }
                Check {
                    Layout.topMargin: root.rem
                    key: "lesson.guided.keyboardOrder"
                    text: qsTr("Sort letters in the order of keyboard keys")
                }
                Help { text: qsTr("Sort letters in such a way that the letters from the home row come first, then the letters from the top row, and finally all the remaining letters. Home row is the row with the CapsLock key. Top row is the row with the Tab key. It is easier and faster to type when your fingers do not need to move away from the home row. This feature works best with optimized layouts, like Dvorak or Colemak. In the Qwerty layout, the only vowel on the home row is A, so it severely limits the choice of words, and the algorithm will use more pseudo-words than usual.") }
                Check {
                    Layout.topMargin: root.rem
                    key: "lesson.guided.naturalWords"
                    text: qsTr("Prefer natural words")
                }
                Help { text: qsTr("Use the dictionary words as much as possible, and if not many such words are available, then use computer-generated pseudo-words. Natural words might be easier to type. Pseudo-words offer a much greater variety of letter combinations. If this option is enabled, you will see more pseudo-words in the beginning, when the letter list is short. However, as you unlock few more letters, there is a good chance that only the dictionary words will be used.") }
            }

            RepeatWords { visible: root.lessonType === "guided" || root.lessonType === "wordlist" }

            ColumnLayout {
                Layout.fillWidth: true
                visible: root.lessonType === "guided"
                spacing: root.rem
                FieldRow {
                    label: qsTr("Unlock more letters:")
                    SliderField {
                        key: "lesson.guided.alphabetSize"
                        factor: 100
                        from: 1
                    }
                }
                Help { text: qsTr("Manually unlock the remaining letters. Use this option if want a greater variety of words. We recommend using this option sparingly and stick to the algorithm to unlock letters for you.") }
            }

            Mangling { visible: root.lessonType === "guided" || root.lessonType === "wordlist" }
            LessonLength { visible: ["guided", "wordlist", "books", "custom"].indexOf(root.lessonType) >= 0 }

            }

            // keybr's LessonPreview: the key set, the focused key and a sample text.
            FieldSet {
                legend: qsTr("Lesson preview")
                objectName: "lessonPreview"
                // keybr's .root: at most 60rem wide, centered.
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 60 * root.rem
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 0.4 * root.rem
                    spacing: 0.6 * root.rem
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: root.rem
                        Txt {
                            Layout.preferredWidth: 10 * root.rem - root.rem
                            horizontalAlignment: Text.AlignRight
                            Layout.alignment: Qt.AlignTop
                            text: qsTr("All keys:")
                            color: win.nameColor
                            elide: Text.ElideRight
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 1
                            Repeater {
                                objectName: "previewKeys"
                                model: catalog.previewKeys
                                delegate: PreviewKey {
                                    required property var modelData
                                    key: modelData
                                }
                            }
                        }
                    }
                    RowLayout {
                        // As tall with the key as without it, as keybr's row is.
                        Layout.minimumHeight: previewFocusKey.implicitHeight
                        Layout.fillWidth: true
                        spacing: root.rem
                        Txt {
                            Layout.preferredWidth: 10 * root.rem - root.rem
                            horizontalAlignment: Text.AlignRight
                            text: qsTr("Current key:")
                            color: win.nameColor
                            elide: Text.ElideRight
                        }
                        PreviewKey {
                            id: previewFocusKey
                            visible: catalog.previewFocus !== ""
                            key: ({ label: catalog.previewFocus, included: true, focused: true, forced: false, confidence: -1 })
                        }
                        Txt {
                            Layout.fillWidth: true
                            objectName: "previewFocus"
                            elide: Text.ElideRight
                            text: catalog.previewFocus !== "" ? qsTr("Not calibrated, need more samples.") : qsTr("All keys are unlocked.")
                        }
                    }
                    // The same board as the practice page, so whitespace and
                    // code colors look alike, and lesson text is never read
                    // as markup.
                    TextBoard {
                        Layout.fillWidth: true
                        Layout.topMargin: 0.6 * root.rem
                        objectName: "previewText"
                        chars: catalog.previewChars
                        font.family: catalog.textFont.family
                        font.weight: catalog.textFont.weight
                        font.italic: catalog.textFont.italic
                        font.pixelSize: Math.round(2 * root.rem)
                        lineHeight: 1.2
                        textColor: theme.foreground
                        keywordColor: win.keywordColor
                        stringColor: win.stringColor
                        numberColor: win.numberColor
                        commentColor: win.commentColor
                        whitespaceColor: win.specialColor
                        caretShape: 0
                        whitespaceStyle: ["space", "bar", "bullet"].indexOf(root.v["textDisplay.whitespaceStyle"]) + 1
                    }
                }
            }

            FieldSet {
            FieldRow {
                label: qsTr("Daily goal:")
                SliderField {
                    key: "lesson.dailyGoal"
                    from: 0
                    to: 120
                    step: 5
                    valueText: root.v["lesson.dailyGoal"] === 0 ? qsTr("Not set") : qsTr("%Ln minutes", "", Math.round(root.v["lesson.dailyGoal"]))
                }
            }
            Help { Layout.topMargin: -root.rem; text: qsTr("Set the time you want to spend on the exercises daily. It is a simple reminder which does not limit you in any way. You can stop practicing whenever you want.") }
            }

            Heading { text: qsTr("Typing") }

            FieldSet {
                legend: qsTr("Typing options")
            Help { text: qsTr("These are the typing assists which help your preserve your concentration and keep the flow by automatically correcting your errors.") }
            Check {
                key: "textInput.stopOnError"
                text: qsTr("Stop cursor on error")
            }
            Help { Layout.topMargin: -root.rem; text: qsTr("If enabled, the text cursor stops advancing until the right key is pressed at the current position. If disabled, all errors will be accumulated in the text input field and must be cleared with the delete key.") }
            Check {
                key: "textInput.forgiveErrors"
                text: qsTr("Forgive errors")
            }
            Help { Layout.topMargin: -root.rem; text: qsTr("If enabled, the text input field will forgive some kinds of errors by automatically fixing them. These are errors such as typing a wrong character or skipping a character.") }
            Check {
                key: "textInput.spaceSkipsWords"
                text: qsTr("Space skips words")
            }
            Help { Layout.topMargin: -root.rem; text: qsTr("If enabled, pressing the space key in the middle of a word will skip the remaining characters of the word and position cursor at the beginning of the next word.") }
            }

            FieldSet {
                legend: qsTr("Text appearance")
            ColumnLayout {
                Layout.fillWidth: true
                spacing: root.rem
            // keybr's ExampleText: the language's example sentence typed one
            // character every half second, in the chosen font, whitespace and
            // cursor, above a separator.
            Item {
                Layout.fillWidth: true
                implicitHeight: example.height + root.rem
                TextBoard {
                    id: example
                    objectName: "exampleText"
                    property var codePoints: Array.from(catalog.exampleText).map(c => c.codePointAt(0))
                    property int pos: 0
                    onCodePointsChanged: pos = 0
                    anchors.horizontalCenter: parent.horizontalCenter
                    // The sentence's own width, and one more character for
                    // the cursor at its end.
                    width: Math.min(parent.width, Math.ceil(exampleMetrics.advanceWidth(catalog.exampleText + " ")))
                    FontMetrics {
                        id: exampleMetrics
                        font: example.font
                    }
                    height: implicitHeight
                    // CharAttr: Normal 0, Hit 1, Cursor 4, packed under the code point.
                    chars: codePoints.map((c, i) => c << 6 | (i < pos ? 1 : i === pos ? 4 : 0))
                    font.family: catalog.textFont.family
                    font.weight: catalog.textFont.weight
                    font.italic: catalog.textFont.italic
                    font.pixelSize: Math.round(2 * root.rem)
                    lineHeight: 1.2
                    textColor: theme.foreground
                    hitColor: win.hitColor
                    missColor: win.errorColor
                    caretColor: theme.foreground
                    caretTextColor: theme.background
                    whitespaceColor: win.specialColor
                    caretShape: ["block", "box", "line", "underline"].indexOf(root.v["textDisplay.caretShapeStyle"]) + 1
                    whitespaceStyle: ["space", "bar", "bullet"].indexOf(root.v["textDisplay.whitespaceStyle"]) + 1
                    smoothCaret: root.v["textDisplay.caretMovementStyle"] === "smooth"
                    Timer {
                        interval: 500
                        repeat: true
                        running: root.visible
                        onTriggered: example.pos = example.pos >= example.codePoints.length ? 0 : example.pos + 1
                    }
                }
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 1
                    color: root.line
                }
            }
            FieldRow {
                labelWidth: 10 * root.rem
                label: qsTr("Font:")
                Combo {
                    objectName: "textDisplay.font"
                    entries: catalog.fonts
                    current: catalog.fontId
                    onPicked: id => settings.set("textDisplay.font", id)
                }
            }
            FieldRow {
                labelWidth: 10 * root.rem
                label: qsTr("Whitespace:")
                Radios { key: "textDisplay.whitespaceStyle"; entries: catalog.whitespaceStyles }
            }
            FieldRow {
                labelWidth: 10 * root.rem
                label: qsTr("Cursor shape:")
                Radios { key: "textDisplay.caretShapeStyle"; entries: catalog.caretShapes }
            }
            FieldRow {
                labelWidth: 10 * root.rem
                label: qsTr("Cursor movement:")
                Radios { key: "textDisplay.caretMovementStyle"; entries: catalog.caretMovements }
            }
            // keybr puts the volume on the same row as the sound modes.
            FieldRow {
                labelWidth: 10 * root.rem
                label: qsTr("Play sounds:")
                // One row, unlike Radios' Flow, which wraps under a sibling.
                Row {
                    spacing: root.rem
                    Repeater {
                        model: catalog.playSoundsModes
                        delegate: KRadio {
                            required property var modelData
                            objectName: "textInput.playSounds:" + modelData.id
                            text: modelData.name
                            checked: root.v["textInput.playSounds"] === modelData.id
                            onClicked: settings.set("textInput.playSounds", modelData.id)
                        }
                    }
                }
                Txt { text: qsTr("Volume:") }
                SliderField {
                    key: "textInput.soundVolume"
                    factor: 100
                    // keybr's flex row squeezes the range to what is left.
                    sliderWidth: 12 * root.rem
                }
            }
            FieldRow {
                labelWidth: 10 * root.rem
                label: qsTr("Sound theme:")
                Combo {
                    objectName: "textInput.soundTheme"
                    entries: catalog.soundThemes
                    current: root.v["textInput.soundTheme"]
                    onPicked: id => settings.set("textInput.soundTheme", id)
                }
                // keybr's SoundThemePreview: toggles a key sound every 300 ms.
                PlayButton {
                    objectName: "soundPreview"
                    playing: preview.playing
                    onClicked: preview.playing = !preview.playing
                }
            }
            }
            // Qt Multimedia starts only while sounds are on or previewed, as
            // in the practice view.
            Loader {
                id: preview
                property bool playing: false
                // Hidden, so that the fieldset's layout gives it no spacing.
                visible: false
                active: root.soundsOn || playing
                // Untyped, so that it needs no more than a play() to sound.
                property var player: item
                sourceComponent: SoundPlayer {
                    soundTheme: root.v["textInput.soundTheme"]
                    volume: root.v["textInput.soundVolume"]
                    mode: "all"
                }
                Timer {
                    interval: 300
                    repeat: true
                    triggeredOnStart: true
                    running: preview.playing && root.visible
                    onTriggered: if (preview.player) preview.player.play(0)
                }
            }

            }

            Heading { text: qsTr("Keyboard") }

            FieldSet {
                legend: qsTr("Options")
            FieldRow {
                label: qsTr("Language:")
                Combo {
                    objectName: "keyboard.language"
                    entries: catalog.languages
                    current: catalog.languageId
                    onPicked: id => catalog.setLanguage(id)
                }
                Txt { text: qsTr("Layout:") }
                Combo {
                    objectName: "keyboard.layout"
                    entries: catalog.layouts
                    current: catalog.layoutId
                    onPicked: id => catalog.setLayout(id)
                }
            }
            KCheck {
                objectName: "emulateForward"
                // A field row after a field row: keybr's 1rem, not 2rem.
                Layout.topMargin: -root.rem
                text: qsTr("Emulate layout")
                enabled: catalog.layoutEmulates
                checked: root.v["keyboard.emulation"] === "forward"
                onToggled: on => settings.set("keyboard.emulation", on ? "forward" : "none")
            }
            Help { Layout.topMargin: -root.rem; text: qsTr("Keyboard emulation ignores the keyboard layout configured in your system and allows you to practice the selected keyboard regardless of how your system is configured. It is more convenient to keep the emulation option enabled. If the above option is disabled (greyed out), this means the layout cannot be emulated (mainly for layouts which use dead keys).") }
            KCheck {
                objectName: "emulateReverse"
                text: qsTr("Keyboard hardware emulates layout")
                enabled: catalog.layoutEmulates
                checked: root.v["keyboard.emulation"] === "reverse"
                onToggled: on => settings.set("keyboard.emulation", on ? "reverse" : "none")
            }
            Help { Layout.topMargin: -root.rem; text: qsTr("Use this option if you have a hardware layout switcher on your keyboard, and you see that incorrect keys are highlighted on the virtual keyboard.") }

            }

            FieldSet {
                legend: qsTr("Preview")
            KeyboardView {
                id: keyboardPreview
                objectName: "keyboardPreview"
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Math.min(parent.width, 44 * root.rem)
                Layout.preferredHeight: implicitHeight
                layoutId: catalog.layoutId
                geometryId: catalog.geometryId
                zonesId: catalog.zonesId
                // The pointer walks through the language's letters, so the colors and
                // the highlight are both on show.
                property int pointerIndex: 0
                nextCodePoint: root.v["keyboard.pointers"] && catalog.exampleLetters.length > 0
                               ? catalog.exampleLetters[pointerIndex % catalog.exampleLetters.length] : 0
                showZones: root.v["keyboard.colors"]
                pointerDelay: 0
                zoneColors: win.zoneColors
                font.pixelSize: 12
                frameColor: win.darken(theme.background, 0.05)
                keyColor: theme.background
                keyTextColor: theme.foreground
                deadTextColor: theme.colors.red || "#cc0000"
                ligatureTextColor: theme.colors.blue || "#6666ff"
                depressedColor: theme.foreground
                depressedTextColor: theme.background
                Timer {
                    interval: 1000
                    repeat: true
                    // Only while it can be seen.
                    running: root.visible && root.v["keyboard.pointers"] && root.Window.active
                    onTriggered: keyboardPreview.pointerIndex++
                }
            }
            FieldRow {
                Layout.topMargin: -root.rem
                label: qsTr("Geometry:")
                Combo {
                    objectName: "keyboard.geometry"
                    entries: catalog.geometries
                    current: catalog.geometryId
                    onPicked: id => catalog.setGeometry(id)
                }
                Txt { text: qsTr("Zones:"); visible: catalog.zones.length > 0 }
                Combo {
                    visible: catalog.zones.length > 0
                    objectName: "keyboard.zones"
                    entries: catalog.zones
                    current: catalog.zonesId
                    onPicked: id => catalog.setZones(id)
                }
            }
            Check {
                Layout.topMargin: -root.rem // keybr's FieldLists collapse to 1rem apart.
                key: "keyboard.colors"
                text: qsTr("Colored keys")
            }
            Help { Layout.topMargin: -root.rem; text: qsTr("Show color coding of the keyboard zones. Use this option to learn which finger to use to press a key.") }
            Check {
                key: "keyboard.pointers"
                text: qsTr("Highlight keys")
            }
            Help { Layout.topMargin: -root.rem; text: qsTr("Highlight a key that must to be pressed next. Use this option to quickly find the position of a key if you don’t know the keyboard layout well.") }
            }

            Heading { text: qsTr("Miscellaneous") }

            FieldSet {
                legend: qsTr("Interface options")
            FieldRow {
                label: qsTr("Measure typing speed in:")
                Combo {
                    objectName: "ui.speedUnit"
                    entries: catalog.speedUnits
                    current: root.v["ui.speedUnit"]
                    onPicked: id => settings.set("ui.speedUnit", id)
                }
            }
            Help { Layout.topMargin: -root.rem; text: qsTr("For the purpose of typing measurement, each word is standardized to be five characters or keystrokes in English, including spaces and punctuation.") }
            FieldRow {
                label: qsTr("Interface size:")
                SliderField {
                    key: "ui.zoom"
                    factor: 100
                    from: 50
                    to: 200
                    step: 10
                    valueText: Math.round(root.v["ui.zoom"] * 100) + "%"
                }
            }
            Help { Layout.topMargin: -root.rem; text: qsTr("Makes everything bigger or smaller. Ctrl+= and Ctrl+- do the same, and Ctrl+0 goes back to 100%.") }
            }

            FieldSet {
                legend: qsTr("Data")
            // A damaged results file is left alone until the user decides.
            Rectangle {
                objectName: "corruptNotice"
                Layout.fillWidth: true
                Layout.topMargin: 8
                visible: store.error !== ""
                implicitHeight: corrupt.implicitHeight + 24
                color: Qt.alpha(theme.colors.red, 0.15)
                border.color: theme.colors.red
                
                ColumnLayout {
                    id: corrupt
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: root.rem
                    Txt {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        font.bold: true
                        text: qsTr("The file with your results is damaged.")
                    }
                    Txt {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("Nothing is written to it and nothing is deleted, so no lesson is saved for now. You can move it aside, to a file next to it that ends in .corrupt, and start with an empty history.")
                    }
                    Txt {
                        Layout.fillWidth: true
                        wrapMode: Text.WrapAnywhere
                        font.pixelSize: 12
                        color: root.secondary
                        text: store.error
                    }
                    KButton {
                        objectName: "discardCorrupt"
                        text: qsTr("Move it aside")
                        onClicked: discardDialog.open()
                    }
                }
            }

            Txt {
                objectName: "resultCount"
                Layout.topMargin: 8
                text: qsTr("%Ln results stored", "", store.count)
            }
            RowLayout {
                spacing: root.rem
                KButton {
                    objectName: "importResults"
                    text: qsTr("Import results")
                    enabled: !transfer.busy
                    onClicked: transfer.importResults()
                }
                KButton {
                    objectName: "exportResults"
                    text: qsTr("Export results")
                    enabled: !transfer.busy && store.count > 0 && store.error === ""
                    onClicked: transfer.exportResults()
                }
            }
            Txt {
                objectName: "transferOutcome"
                Layout.fillWidth: true
                visible: text !== ""
                wrapMode: Text.WordWrap
                text: root.outcomeText(transfer.outcome)
                color: transfer.outcome.error ? theme.colors.red : theme.colors.green
            }
            Help { Layout.topMargin: -root.rem; text: qsTr("Results are kept in the format keybr.com exports, so the file from your profile page there imports here, and the file written here imports there. Results already stored are skipped.") }
            }
        }
    }

    // keybr's sticky footer: Reset on the start side, Done on the end side.
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 6 * root.rem
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.alpha(theme.background, 0) }
            GradientStop { position: 0.4; color: theme.background }
        }
        RowLayout {
            x: Math.max(root.rem, (parent.width - width) / 2)
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 2 * root.rem
            width: Math.min(parent.width - 2 * root.rem, 70 * root.rem)
            spacing: root.rem
            KButton {
                objectName: "resetSettings"
                Layout.preferredWidth: 16 * root.rem // keybr's Button size={16}.
                text: qsTr("Reset")
                glyph: "\u2715" // Not the wastebasket emoji, which draws in color.
                onClicked: resetDialog.open()
            }
            Item { Layout.fillWidth: true }
            KButton {
                objectName: "done"
                Layout.preferredWidth: 16 * root.rem
                text: qsTr("Done")
                glyph: "✓"
                onClicked: root.Window.window.showView(0)
            }
        }
    }

    Confirm {
        id: resetDialog
        objectName: "resetDialog"
        title: qsTr("Reset settings?")
        message: qsTr("Every setting returns to its default. Your results are kept.")
        acceptText: qsTr("Reset")
        onConfirmed: settings.reset()
        onClosed: root.forceActiveFocus()
    }

    Confirm {
        id: discardDialog
        objectName: "discardDialog"
        title: qsTr("Move the damaged file aside?")
        message: qsTr("The file is renamed with .corrupt added to its name and an empty history starts. Nothing is deleted.")
        acceptText: qsTr("Move it aside")
        onConfirmed: transfer.discardCorrupt()
        onClosed: root.forceActiveFocus()
    }
}
