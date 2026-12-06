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

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 32
        anchors.topMargin: 16
        spacing: 16

        // The test's duration and text, as upstream's toolbar and settings.
        ColumnLayout {
            objectName: "toolbar"
            Layout.alignment: Qt.AlignHCenter
            spacing: 8
            // A running test keeps its settings.
            enabled: typingTest.state !== "running"
            opacity: enabled ? 1 : 0.35

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 0
                Repeater {
                    model: root.durations
                    delegate: Button {
                        id: durationButton
                        required property var modelData
                        readonly property bool active: root.isDuration(modelData)
                        flat: true
                        focusPolicy: Qt.NoFocus
                        Material.roundedScale: theme.radius
                        onClicked: {
                            settings.set("typingTest.duration.type", modelData.type)
                            settings.set("typingTest.duration.value", modelData.value)
                        }
                        contentItem: Label {
                            text: durationButton.modelData.label
                            font.bold: durationButton.active
                            horizontalAlignment: Text.AlignHCenter
                            color: durationButton.active ? theme.accent : Qt.alpha(theme.foreground, 0.55)
                        }
                    }
                }
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 12

                ComboBox {
                    objectName: "sourceBox"
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    Layout.preferredWidth: 190
                    model: root.sources
                    textRole: "text"
                    currentIndex: root.indexOf(root.sources, "value", root.source)
                    onActivated: index => settings.set("typingTest.textSource.type", root.sources[index].value)
                }
                ComboBox {
                    objectName: "languageBox"
                    visible: root.source === "commonwords" || root.source === "pseudowords"
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    Layout.preferredWidth: 190
                    model: root.languages
                    textRole: "text"
                    currentIndex: root.indexOf(root.languages, "value", root.prefs["typingTest.textSource.language"])
                    onActivated: index => settings.set("typingTest.textSource.language", root.languages[index].value)
                }
                ComboBox {
                    objectName: "bookBox"
                    visible: root.source === "book"
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    Layout.preferredWidth: 340
                    model: root.books
                    textRole: "text"
                    currentIndex: root.indexOf(root.books, "value", root.prefs["typingTest.book"])
                    onActivated: index => settings.set("typingTest.book", root.books[index].value)
                }
            }
        }

        // The lines being typed.
        Item {
            id: testScreen
            objectName: "testScreen"
            visible: !root.finished
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width, 960)
                spacing: 20

                Column {
                    id: lines
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: typingTest.lineCount
                        delegate: TextBoard {
                            required property int index
                            width: lines.width
                            height: implicitHeight
                            chars: typingTest.lines[index] ?? []
                            font.family: "monospace"
                            // Fits the 55 columns of a line, so a line is one row.
                            font.pixelSize: Math.max(14, Math.min(26, Math.floor(lines.width / 35)))
                            textColor: theme.foreground
                            hitColor: Qt.alpha(theme.foreground, 0.35)
                            missColor: theme.colors.red
                            // A board without a cursor character parks its caret at the end, so only the line being typed shows one.
                            caretColor: index === typingTest.activeLine ? theme.accent : "transparent"
                            caretTextColor: theme.accentForeground
                            whitespaceColor: Qt.alpha(theme.foreground, 0.25)
                            caretShape: ["block", "box", "line", "underline"].indexOf(root.prefs["textDisplay.caretShapeStyle"]) + 1
                            whitespaceStyle: ["space", "bar", "bullet"].indexOf(root.prefs["textDisplay.whitespaceStyle"]) + 1
                            smoothCaret: root.prefs["textDisplay.caretMovementStyle"] === "smooth"
                        }
                    }
                }

                // How much of the test is done.
                ColumnLayout {
                    objectName: "progress"
                    Layout.fillWidth: true
                    spacing: 8

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 3
                        color: theme.colors.selection
                        Rectangle {
                            width: parent.width * Math.min(1, typingTest.progress)
                            height: parent.height
                            color: theme.accent
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 24
                        Label {
                            objectName: "remaining"
                            color: theme.accent
                            font.pixelSize: 20
                            text: typingTest.durationType === "time"
                                ? root.duration(typingTest.remaining)
                                : qsTr("%Ln characters left", "", Math.round(typingTest.remaining))
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            color: Qt.alpha(theme.foreground, 0.55)
                            text: typingTest.state === "ready"
                                ? qsTr("Start typing to begin")
                                : qsTr("%Ln characters", "", typingTest.length)
                        }
                        Label {
                            color: Qt.alpha(theme.foreground, 0.55)
                            visible: typingTest.state !== "ready"
                            text: root.speedWithUnit(typingTest.speed)
                        }
                    }
                }

                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    visible: typingTest.error !== ""
                    text: typingTest.error
                    color: theme.colors.red
                }
            }
        }

        // The report, after the test.
        ColumnLayout {
            id: reportScreen
            objectName: "report"
            visible: root.finished
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 20

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 72

                Repeater {
                    model: [
                        { title: qsTr("Speed"), value: root.speedText(root.report.speed ?? 0), unit: root.speedUnit },
                        { title: qsTr("Accuracy"), value: root.percent(root.report.accuracy ?? 0, 2), unit: "" }
                    ]
                    delegate: ColumnLayout {
                        required property var modelData
                        spacing: 0
                        Label {
                            text: modelData.title
                            color: Qt.alpha(theme.foreground, 0.55)
                            font.pixelSize: 12
                        }
                        RowLayout {
                            spacing: 8
                            Label {
                                text: modelData.value
                                color: theme.accent
                                font.pixelSize: 48
                            }
                            Label {
                                text: modelData.unit
                                visible: modelData.unit !== ""
                                color: Qt.alpha(theme.foreground, 0.55)
                                font.pixelSize: 18
                                Layout.alignment: Qt.AlignBottom
                                Layout.bottomMargin: 10
                            }
                        }
                    }
                }
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 48
                Metric {
                    title: qsTr("Characters")
                    value: (root.report.length ?? 0).toLocaleString(Qt.locale(), 'f', 0)
                }
                Metric {
                    title: qsTr("Errors")
                    value: (root.report.errors ?? 0).toLocaleString(Qt.locale(), 'f', 0)
                }
                Metric {
                    title: qsTr("Time")
                    value: root.duration(root.report.time ?? 0)
                }
            }

            ChartItem {
                id: chart
                objectName: "chart"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 120
                Layout.maximumWidth: 960
                Layout.alignment: Qt.AlignHCenter
                font.pixelSize: 11
                textColor: Qt.alpha(theme.foreground, 0.6)
                gridColor: Qt.alpha(theme.foreground, 0.12)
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
                        { points: [scaled[0], average, scaled[scaled.length - 2], average], color: Qt.alpha(theme.foreground, 0.4), width: 1 },
                        { points: scaled, color: theme.accent },
                        { points: mistakes, color: theme.colors.red, dots: true }
                    ]
                }
            }

            Label {
                Layout.alignment: Qt.AlignHCenter
                color: Qt.alpha(theme.foreground, 0.55)
                text: qsTr("Typing speed over time, mistakes in red")
                font.pixelSize: 12
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 12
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

        Label {
            Layout.alignment: Qt.AlignHCenter
            color: Qt.alpha(theme.foreground, 0.55)
            text: root.finished
                ? qsTr("Enter next test · Ctrl+R repeat this text · F1 shortcuts")
                : qsTr("Ctrl+R start over · Ctrl+N new text · F1 shortcuts")
        }
    }
}
