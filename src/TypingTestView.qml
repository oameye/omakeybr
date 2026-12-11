import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Omakeybr

// keybr's typing test: pick a duration and a text source, type the lines
// as they scroll, then read the report.
FocusScope {
    id: root
    focus: true

    property bool typingEnabled: true
    // Characters per minute to the chosen unit, and the unit's name.
    property real speedFactor: 0.2
    property string speedUnit: "wpm"

    readonly property var prefs: settings.values
    readonly property bool finished: typingTest.state === "finished"
    readonly property var report: typingTest.report
    readonly property var durations: [
        { label: qsTr("15 seconds"), type: "time", value: 15000 },
        { label: qsTr("30 seconds"), type: "time", value: 30000 },
        { label: qsTr("one minute"), type: "time", value: 60000 },
        { label: qsTr("100 characters"), type: "length", value: 100 },
        { label: qsTr("500 characters"), type: "length", value: 500 },
        { label: qsTr("1000 characters"), type: "length", value: 1000 }
    ]
    readonly property var sources: [
        { text: qsTr("Common words"), value: "commonwords" },
        { text: qsTr("Pseudo-words"), value: "pseudowords" },
        { text: qsTr("Book"), value: "book" },
        { text: qsTr("Quotes"), value: "quotes" }
    ]
    readonly property string source: prefs["typingTest.textSource.type"]
    readonly property var languages: settings.choices("typingTest.textSource.language").map(code => {
        const name = Qt.locale(code).nativeLanguageName
        return { text: name !== "" ? name.charAt(0).toUpperCase() + name.slice(1) : code, value: code }
    })
    readonly property var books: typingTest.books.map(b => ({ text: b.title, value: b.id }))

    function indexOf(list, key, value) {
        for (let i = 0; i < list.length; ++i)
            if (list[i][key] === value)
                return i
        return -1
    }
    // Numbers as keybr's intl formats them: at most `digits` decimals, none
    // that are zero at the end.
    function number(value, digits) {
        const fixed = Number(value).toFixed(digits)
        const decimals = fixed.indexOf(".") < 0 ? 0 : fixed.replace(/0+$/, "").length - fixed.indexOf(".") - 1
        return Number(fixed).toLocaleString(Qt.locale(), 'f', Math.max(0, decimals))
    }
    // `formatSpeed` of lesson-ui: one decimal in words and characters per
    // minute, two per second. The unit follows without a space.
    function speedText(cpm) {
        const perSecond = prefs["ui.speedUnit"] === "wps" || prefs["ui.speedUnit"] === "cps"
        return (cpm * speedFactor).toLocaleString(Qt.locale(), 'f', perSecond ? 2 : 1)
    }
    function speedWithUnit(cpm) { return speedText(cpm) + speedUnit }
    // `formatPercents`: of a fraction, with at most two decimals unless asked for exactly `exact`.
    function percent(fraction, exact) {
        if (exact !== undefined)
            return (fraction * 100).toLocaleString(Qt.locale(), 'f', exact) + "%"
        return number(fraction * 100, 2) + "%"
    }
    // `formatDuration` of widget, with hundredths of a second.
    function clock(ms) {
        const cs = Math.floor(Math.max(0, ms) / 10)
        const two = n => (n < 10 ? "0" : "") + n
        return two(Math.floor(cs / 360000)) + ":" + two(Math.floor(cs / 6000) % 60) + ":"
            + two(Math.floor(cs / 100) % 60) + "." + two(cs % 100)
    }
    function duration(ms) { return clock(ms) }
    function isDuration(d) {
        return typingTest.durationType === d.type && typingTest.durationValue === d.value
    }

    // Holds the focus while typing, so composed characters arrive too.
    TypingSurface {
        id: surface
        objectName: "typingSurface"
        anchors.fill: parent
        focus: true
        onCommitted: text => { if (root.typingEnabled && !settingsPage.visible) typingTest.inputText(text) }
    }

    Keys.onPressed: event => {
        if (root.typingEnabled && !settingsPage.visible)
            event.accepted = typingTest.keyPressed(event.key, event.text, event.modifiers, event.nativeScanCode, event.isAutoRepeat)
    }
    Keys.onReleased: event => typingTest.keyReleased(event.key, event.nativeScanCode, event.isAutoRepeat)
    onActiveFocusChanged: if (!activeFocus) typingTest.releaseAllKeys()

    Connections {
        target: typingTest
        function onFeedback(kind) { if (sounds.item) sounds.item.play(kind) }
    }

    Loader {
        id: sounds
        active: root.prefs["textInput.playSounds"] !== "none"
        sourceComponent: SoundPlayer {
            soundTheme: root.prefs["textInput.soundTheme"]
            volume: root.prefs["textInput.soundVolume"]
            mode: root.prefs["textInput.playSounds"]
        }
    }

    // keybr's page column: 58rem wide, the mode links at the top, the lines
    // a few rem below them, the status bar under the lines.
    ColumnLayout {
        id: page
        visible: !root.finished && !settingsPage.visible
        width: Math.min(parent.width - 2 * win.rem, 58 * win.rem)
        // Upstream's 70rem screen, centered, holds a 60rem text box with
        // 1rem padding, so the lines are a centered 58rem column.
        anchors.horizontalCenter: parent.horizontalCenter
        // Measured against keybr's page: its mode links are centered in a
        // 2rem row 2rem from the top, and its first line begins 14rem down.
        anchors.top: parent.top
        anchors.topMargin: 2.3 * win.rem
        anchors.bottom: parent.bottom
        anchors.bottomMargin: win.rem
        spacing: 0

        // The test's duration and the settings, as upstream's toolbar.
        RowLayout {
            objectName: "toolbar"
            Layout.alignment: Qt.AlignHCenter
            Layout.leftMargin: 0.6 * win.rem
            spacing: 0
            // A running test keeps its settings.
            enabled: typingTest.state !== "running"
            opacity: enabled ? 1 : 0.35

            Repeater {
                model: root.durations
                delegate: RowLayout {
                    id: mode
                    required property var modelData
                    required property int index
                    readonly property bool active: root.isDuration(modelData)
                    spacing: 0
                    Label {
                        visible: mode.index > 0
                        text: " | "
                        color: win.nameColor
                        font.pixelSize: Math.round(win.rem)
                    }
                    Label {
                        text: mode.modelData.label
                        color: win.valueColor
                        font.pixelSize: Math.round(win.rem)
                        font.underline: mode.active || link.containsMouse
                        MouseArea {
                            id: link
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                settings.set("typingTest.duration.type", mode.modelData.type)
                                settings.set("typingTest.duration.value", mode.modelData.value)
                            }
                        }
                    }
                }
            }
            Gear {
                Layout.leftMargin: 1.5 * win.rem
                size: Math.round(1.6 * win.rem)
                color: win.valueColor
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -win.rem / 2
                    cursorShape: Qt.PointingHandCursor
                    onClicked: settingsPage.opened ? settingsPage.close() : settingsPage.open()
                }
            }
        }

        Item { Layout.preferredHeight: 10.4 * win.rem; Layout.maximumHeight: 10.4 * win.rem; Layout.minimumHeight: 10.4 * win.rem }

        // The lines being typed, then the status bar.
        ColumnLayout {
            id: testScreen
            objectName: "testScreen"
            visible: !root.finished
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: 0

            Column {
                id: lines
                Layout.fillWidth: true

                Repeater {
                    model: typingTest.lineCount
                    delegate: Item {
                        id: line
                        required property int index
                        width: lines.width
                        height: Math.round(1.2 * board.font.pixelSize) + 1
                        TextBoard {
                            id: board
                            y: Math.round((parent.height - 1 - implicitHeight) / 2)
                            width: parent.width
                            height: implicitHeight
                            chars: typingTest.lines[line.index] ?? []
                            font.family: catalog.textFont.family
                            font.weight: catalog.textFont.weight
                            font.italic: catalog.textFont.italic
                            // 2rem and unwrapped as upstream, so a long line overflows the column.
                            font.pixelSize: Math.round(2 * win.rem)
                            textColor: win.valueColor
                            hitColor: win.hitColor
                            missColor: win.errorColor
                            // A board without a cursor character parks its caret at the end, so only the line being typed shows one.
                            caretColor: line.index === typingTest.activeLine ? win.valueColor : "transparent"
                            caretTextColor: win.valueColor
                            whitespaceColor: win.specialColor
                            caretShape: ["block", "box", "line", "underline"].indexOf(root.prefs["textDisplay.caretShapeStyle"]) + 1
                            whitespaceStyle: ["space", "bar", "bullet"].indexOf(root.prefs["textDisplay.whitespaceStyle"]) + 1
                            smoothCaret: root.prefs["textDisplay.caretMovementStyle"] === "smooth"
                        }
                        Rectangle {
                            anchors.bottom: parent.bottom
                            width: parent.width
                            height: 1
                            color: win.separatorColor
                        }
                    }
                }
            }

            // Time, characters, progress and speed, over a bar that fills as
            // the test goes (TestProgress.tsx).
            Rectangle {
                objectName: "progress"
                Layout.fillWidth: true
                Layout.topMargin: 0.8 * win.rem
                Layout.preferredHeight: 1.8 * win.rem
                color: win.lighten(theme.background, 0.03)
                Rectangle {
                    objectName: "progressBar"
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: parent.width * Math.max(0, Math.min(1, typingTest.progress))
                    color: win.darken(theme.background, 0.05)
                }
                Label {
                    objectName: "remaining"
                    anchors.centerIn: parent
                    font.family: win.monoFamily
                    font.pixelSize: Math.round(win.rem)
                    color: win.valueColor
                    textFormat: Text.StyledText
                    renderType: Text.NativeRendering
                    readonly property string slash: " <font color=\"" + win.nameColor + "\">/</font> "
                    text: [root.clock(typingTest.elapsed),
                        root.number(typingTest.length, 0),
                        root.percent(typingTest.progress, 2),
                        root.speedWithUnit(typingTest.speed)].join(slash)
                }
            }

            Label {
                Layout.fillWidth: true
                Layout.topMargin: win.rem
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                visible: typingTest.error !== ""
                text: typingTest.error
                font.pixelSize: Math.round(win.rem)
                color: win.errorColor
            }
        }

        Item { Layout.fillHeight: true; visible: !root.finished }

    }

    TypingTestReport {
        id: reportScreen
        objectName: "report"
        visible: root.finished
        anchors.fill: parent
        view: root
    }

    // keybr's settings screen, from the gear: a page of its own in place of
    // the test, 70rem wide, closed by its Done button.
    Flickable {
        id: settingsPage
        objectName: "sourcePopup"
        readonly property bool opened: visible
        function open() { visible = true }
        function close() { visible = false; root.forceActiveFocus() }
        visible: false
        anchors.fill: parent
        contentWidth: width
        contentHeight: settingsForm.implicitHeight + 4 * win.rem
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }
        TypingTestSettings {
            id: settingsForm
            width: Math.min(settingsPage.width - 2 * win.rem, 70 * win.rem)
            x: Math.round((settingsPage.width - width) / 2)
            y: 2 * win.rem
            test: typingTest
            onDone: settingsPage.close()
        }
    }
}
