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
    function speedText(cpm) {
        const v = cpm * speedFactor
        return v.toLocaleString(Qt.locale(), 'f', v < 10 ? 1 : 0)
    }
    function speedWithUnit(cpm) { return qsTr("%1 %2").arg(speedText(cpm)).arg(speedUnit) }
    function percent(fraction, digits) { return (fraction * 100).toLocaleString(Qt.locale(), 'f', digits) + "%" }
    // Minutes and seconds, with tenths of a second.
    function duration(ms) {
        const total = Math.max(0, ms) / 1000
        const minutes = Math.floor(total / 60)
        const seconds = total - minutes * 60
        const zero = (0).toLocaleString(Qt.locale(), 'f', 0)
        return minutes.toLocaleString(Qt.locale(), 'f', 0) + ":" + (seconds < 10 ? zero : "")
            + seconds.toLocaleString(Qt.locale(), 'f', 1)
    }
    function isDuration(d) {
        return typingTest.durationType === d.type && typingTest.durationValue === d.value
    }

    Keys.onPressed: event => {
        if (root.typingEnabled)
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

    function clock(ms) {
        const cs = Math.floor(Math.max(0, ms) / 10)
        const two = n => (n < 10 ? "0" : "") + n
        return two(Math.floor(cs / 360000)) + ":" + two(Math.floor(cs / 6000) % 60) + ":"
            + two(Math.floor(cs / 100) % 60) + "." + two(cs % 100)
    }

    // keybr's page column: 58rem wide, the mode links at the top, the lines
    // a few rem below them, the status bar under the lines.
    ColumnLayout {
        id: page
        width: Math.min(parent.width - 2 * win.rem, 58 * win.rem)
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 4 * win.rem
        anchors.bottom: parent.bottom
        anchors.bottomMargin: win.rem
        spacing: 0

        // The test's duration and the settings, as upstream's toolbar.
        RowLayout {
            objectName: "toolbar"
            Layout.alignment: Qt.AlignHCenter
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
                    Text {
                        visible: mode.index > 0
                        text: " | "
                        color: win.nameColor
                        font.pixelSize: Math.round(1.2 * win.rem)
                    }
                    Text {
                        text: mode.modelData.label
                        color: win.valueColor
                        font.pixelSize: Math.round(1.2 * win.rem)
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
            Text {
                Layout.leftMargin: 1.5 * win.rem
                text: "\u26ED"
                color: win.nameColor
                font.pixelSize: Math.round(1.8 * win.rem)
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -win.rem / 2
                    cursorShape: Qt.PointingHandCursor
                    onClicked: sourcePopup.opened ? sourcePopup.close() : sourcePopup.open()
                }
            }
        }

        Item { Layout.preferredHeight: 8 * win.rem; Layout.maximumHeight: 8 * win.rem; Layout.minimumHeight: 8 * win.rem }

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
                        height: Math.round(1.5 * board.font.pixelSize) + 1
                        TextBoard {
                            id: board
                            y: Math.round((parent.height - 1 - implicitHeight) / 2)
                            width: parent.width
                            height: implicitHeight
                            chars: typingTest.lines[line.index] ?? []
                            font.family: win.monoFamily
                            // Fits the 55 columns of a line, so a line is one row.
                            font.pixelSize: Math.floor(Math.min(2 * win.rem, lines.width / (55 * 0.62)))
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

            // Time, characters, accuracy and speed.
            Rectangle {
                objectName: "progress"
                Layout.fillWidth: true
                Layout.topMargin: 0.8 * win.rem
                Layout.preferredHeight: 1.8 * win.rem
                color: win.surfaceColor
                Text {
                    objectName: "remaining"
                    anchors.centerIn: parent
                    font.family: win.monoFamily
                    font.pixelSize: Math.round(win.rem)
                    color: win.valueColor
                    textFormat: Text.StyledText
                    renderType: Text.NativeRendering
                    readonly property string slash: " <font color=\"" + win.nameColor + "\">/</font> "
                    text: [root.clock(typingTest.elapsed),
                        typingTest.length,
                        typingTest.state === "running" ? "-.--%" : root.percent(0, 2),
                        root.speedWithUnit(typingTest.speed).replace(" ", "")].join(slash)
                }
            }

            Text {
                Layout.fillWidth: true
                Layout.topMargin: win.rem
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                visible: typingTest.error !== ""
                text: typingTest.error
                font.pixelSize: Math.round(1.2 * win.rem)
                color: win.errorColor
            }
        }

        Item { Layout.fillHeight: true; visible: !root.finished }

        // The report, after the test: small name and value rows, the speed large.
        ColumnLayout {
            id: reportScreen
            objectName: "report"
            visible: root.finished
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: win.rem

            Row {
                Layout.alignment: Qt.AlignHCenter
                spacing: win.rem
                Text {
                    text: root.speedText(root.report.speed ?? 0)
                    color: win.valueColor
                    font.pixelSize: Math.round(8 * win.rem)
                }
                Text {
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: win.rem
                    text: root.speedUnit
                    color: win.nameColor
                    font.pixelSize: Math.round(1.8 * win.rem)
                }
            }

            Repeater {
                model: [
                    { title: qsTr("Accuracy"), value: root.percent(root.report.accuracy ?? 0, 2) },
                    { title: qsTr("Characters"), value: (root.report.length ?? 0).toLocaleString(Qt.locale(), 'f', 0) },
                    { title: qsTr("Errors"), value: (root.report.errors ?? 0).toLocaleString(Qt.locale(), 'f', 0) },
                    { title: qsTr("Time"), value: root.duration(root.report.time ?? 0) }
                ]
                delegate: Item {
                    id: stat
                    required property var modelData
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 24 * win.rem
                    Layout.preferredHeight: 1.8 * win.rem
                    Text {
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        text: stat.modelData.title
                        color: win.nameColor
                        font.pixelSize: Math.round(1.2 * win.rem)
                    }
                    Text {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        text: stat.modelData.value
                        color: win.valueColor
                        font.family: win.monoFamily
                        font.pixelSize: Math.round(1.4 * win.rem)
                    }
                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: 1
                        color: win.separatorColor
                    }
                }
            }

            ChartItem {
                id: chart
                objectName: "chart"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 120
                Layout.alignment: Qt.AlignHCenter
                font.pixelSize: Math.round(win.rem)
                textColor: win.nameColor
                gridColor: win.separatorColor
                emptyText: qsTr("Too few characters for a chart")
                yMin: 0
                series: {
                    const points = root.report.points ?? []
                    const scaled = [], mistakes = []
                    for (let i = 0; i + 1 < points.length; i += 2)
                        scaled.push(points[i], points[i + 1] * root.speedFactor)
                    const slips = root.report.errorPoints ?? []
                    for (let i = 0; i + 1 < slips.length; i += 2)
                        mistakes.push(slips[i], slips[i + 1] * root.speedFactor)
                    if (scaled.length < 4)
                        return []
                    const average = (root.report.speed ?? 0) * root.speedFactor
                    return [
                        { points: [scaled[0], average, scaled[scaled.length - 2], average], color: win.nameColor, width: 1 },
                        { points: scaled, color: theme.accent },
                        { points: mistakes, color: win.errorColor, dots: true }
                    ]
                }
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                color: win.nameColor
                text: qsTr("Typing speed over time, mistakes in red")
                font.pixelSize: Math.round(win.rem)
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: win.rem
                Button {
                    objectName: "nextButton"
                    text: qsTr("Next test")
                    highlighted: true
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    onClicked: typingTest.newTest()
                    // Material colors a highlighted caption by its own rule, unreadable on some accents.
                    contentItem: Label {
                        text: parent.text
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        color: theme.accentForeground
                    }
                }
                Button {
                    objectName: "repeatButton"
                    text: qsTr("Repeat this text")
                    flat: true
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    onClicked: typingTest.restart()
                }
            }
        }

    }
    // The text source, as keybr's settings dialog.
    Popup {
        id: sourcePopup
        objectName: "sourcePopup"
        parent: page
        x: Math.round((page.width - width) / 2)
        y: 3 * win.rem
        padding: win.rem
        modal: false
        onClosed: root.forceActiveFocus()
        background: Rectangle {
            color: win.surfaceColor
            border.color: win.separatorColor
            radius: theme.radius
        }
        contentItem: GridLayout {
            columns: 2
            rowSpacing: 0.8 * win.rem
            columnSpacing: win.rem
            Text {
                text: qsTr("Text source")
                color: win.nameColor
                font.pixelSize: Math.round(1.2 * win.rem)
            }
            ComboBox {
                objectName: "sourceBox"
                focusPolicy: Qt.NoFocus
                Material.roundedScale: theme.radius
                Layout.preferredWidth: 18 * win.rem
                font.pixelSize: Math.round(1.1 * win.rem)
                implicitHeight: 2.8 * win.rem
                topPadding: 0
                bottomPadding: 0
                model: root.sources
                textRole: "text"
                currentIndex: root.indexOf(root.sources, "value", root.source)
                onActivated: index => settings.set("typingTest.textSource.type", root.sources[index].value)
            }
            Text {
                visible: root.source === "commonwords" || root.source === "pseudowords"
                text: qsTr("Language")
                color: win.nameColor
                font.pixelSize: Math.round(1.2 * win.rem)
            }
            ComboBox {
                objectName: "languageBox"
                visible: root.source === "commonwords" || root.source === "pseudowords"
                focusPolicy: Qt.NoFocus
                Material.roundedScale: theme.radius
                Layout.preferredWidth: 18 * win.rem
                font.pixelSize: Math.round(1.1 * win.rem)
                implicitHeight: 2.8 * win.rem
                topPadding: 0
                bottomPadding: 0
                model: root.languages
                textRole: "text"
                currentIndex: root.indexOf(root.languages, "value", root.prefs["typingTest.textSource.language"])
                onActivated: index => settings.set("typingTest.textSource.language", root.languages[index].value)
            }
            Text {
                visible: root.source === "book"
                text: qsTr("Book")
                color: win.nameColor
                font.pixelSize: Math.round(1.2 * win.rem)
            }
            ComboBox {
                objectName: "bookBox"
                visible: root.source === "book"
                focusPolicy: Qt.NoFocus
                Material.roundedScale: theme.radius
                Layout.preferredWidth: 28 * win.rem
                font.pixelSize: Math.round(1.1 * win.rem)
                implicitHeight: 2.8 * win.rem
                topPadding: 0
                bottomPadding: 0
                model: root.books
                textRole: "text"
                currentIndex: root.indexOf(root.books, "value", root.prefs["typingTest.book"])
                onActivated: index => settings.set("typingTest.book", root.books[index].value)
            }
        }
    }
}
