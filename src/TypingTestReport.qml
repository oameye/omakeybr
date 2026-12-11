import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Omakeybr

// keybr's typing test report (ReportScreen.tsx), in its order: the speed and
// the accuracy as large indicators, the characters, errors and time, the
// speed histogram and where the test lies in it, the accuracy histogram and
// the same, the time to type histogram, the speed over time, then the replay
// of the test and the button for the next one.
Flickable {
    id: root

    // The typing test page, for its number formats and settings.
    required property var view
    readonly property var report: typingTest.report
    readonly property var replay: typingTest.replay
    readonly property var speedChart: report.speedChart ?? ({})
    readonly property var accuracyChart: report.accuracyChart ?? ({})
    readonly property var timeChart: report.timeToTypeChart ?? ({})
    readonly property var rollingChart: report.rollingChart ?? ({})

    // The replay loops on timers that repaint the page, so they run only
    // while the report is on screen, from the start each time it is shown.
    onVisibleChanged: {
        if (visible && typingTest.state === "finished")
            replay.play()
        else
            replay.stop()
    }

    contentWidth: width
    contentHeight: column.implicitHeight + 4 * win.rem
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { }

    function topShare(value) { return Math.max(0, 1 - value) }
    // Five evenly spaced values from `lo` to `hi`, as `makeTicks`.
    function ticks(lo, hi, format) {
        const out = []
        for (let i = 0; i < 5; ++i)
            out.push(format(lo + (hi - lo) / 4 * i))
        return out
    }
    function speedLabel(cpm) { return view.speedText(cpm) + view.speedUnit }
    function names(text, values) {
        // "%1" in the text become the values, set apart in the value color.
        let out = text
        values.forEach((v, i) => out = out.replace("%" + (i + 1), "<font color=\"" + win.valueColor + "\" face=\"" + win.monoFamily + "\">" + v + "</font>"))
        return out
    }

    component Indicator: ColumnLayout {
        id: indicator
        property string name
        property string value
        property string unit
        Layout.preferredWidth: 20 * win.rem
        Layout.minimumWidth: 20 * win.rem
        Layout.maximumWidth: 20 * win.rem
        spacing: 0
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: valueText.implicitHeight + 0.4 * win.rem
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                Label {
                    id: valueText
                    text: indicator.value
                    color: win.valueColor
                    font.family: win.monoFamily
                    font.pixelSize: Math.round(5 * win.rem)
                    font.bold: true
                }
                Label {
                    anchors.baseline: valueText.baseline
                    text: indicator.unit
                    color: win.valueColor
                    font.family: win.monoFamily
                    font.pixelSize: Math.round(2 * win.rem)
                }
            }
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: win.separatorColor
            }
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: indicator.name
            color: win.nameColor
            font.pixelSize: Math.round(win.rem)
        }
    }

    // Upstream's name and value, 0.2rem apart on one baseline, as the value's
    // monospace font is taller than the name's.
    component NameValue: Item {
        property string name
        property string value
        implicitWidth: nameText.width + 0.2 * win.rem + valueText.width
        implicitHeight: Math.max(nameText.height, valueText.height)
        Label {
            id: nameText
            text: parent.name
            color: win.nameColor
            font.pixelSize: Math.round(win.rem)
        }
        Label {
            id: valueText
            anchors.baseline: nameText.baseline
            x: nameText.width + 0.2 * win.rem
            text: parent.value
            color: win.valueColor
            font.family: win.monoFamily
            font.pixelSize: Math.round(win.rem)
        }
    }

    component Para: Label {
        Layout.alignment: Qt.AlignHCenter
        Layout.maximumWidth: 50 * win.rem
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        // Rich text, since styled text ignores a font face and the values
        // set apart in the sentences are in the value font.
        textFormat: Text.RichText
        // Upstream's Para is the body text color; its Name spans are dimmer.
        color: theme.foreground
        font.pixelSize: Math.round(win.rem)
    }

    component Report: ChartItem {
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: Math.min(45 * win.rem, root.width - 2 * win.rem)
        Layout.preferredHeight: 15 * win.rem
        // Upstream's chart palette (palettes.less), taken from the theme's
        // green, magenta and red, and its 0.7rem value font.
        font.family: win.monoFamily
        font.pixelSize: Math.round(0.7 * win.rem)
        lineHeight: Math.round(win.rem)
        textColor: win.nameColor
        gridColor: win.separatorColor
        valueColor: win.valueColor
        speedColor: win.chartColor(theme.colors.green)
        thresholdColor: win.chartColor(theme.colors.magenta)
        accuracyColor: win.chartColor(theme.colors.red || win.errorColor)
        emptyText: qsTr("Not enough data")
    }

    ColumnLayout {
        id: column
        width: Math.min(root.width - 2 * win.rem, 58 * win.rem)
        x: Math.round((root.width - width) / 2)
        y: 1.7 * win.rem
        spacing: 1.1 * win.rem

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            // Upstream's separator has no height in its flex row, so only its
            // 1rem margins remain between the indicators.
            spacing: 2 * win.rem
            Indicator {
                objectName: "speedIndicator"
                name: qsTr("Speed")
                value: root.view.speedText(root.report.speed ?? 0)
                unit: root.view.speedUnit
            }
            Indicator {
                objectName: "accuracyIndicator"
                name: qsTr("Accuracy")
                value: root.view.number((root.report.accuracy ?? 0) * 100, 2)
                unit: qsTr("%")
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 0.4 * win.rem
            NameValue { name: qsTr("Characters:"); value: root.view.number(root.report.length ?? 0, 0) }
            NameValue { name: qsTr("Errors:"); value: root.view.number(root.report.errors ?? 0, 0) }
            NameValue { name: qsTr("Time:"); value: root.view.duration(root.report.time ?? 0) }
        }

        Report {
            objectName: "speedHistogram"
            kind: "histogram"
            bars: root.speedChart.bars ?? []
            ticks: root.ticks(root.speedChart.min ?? 0, root.speedChart.max ?? 0, root.speedLabel)
            rightTicks: root.ticks(root.speedChart.cdfMin ?? 0, root.speedChart.cdfMax ?? 0, v => root.view.percent(v))
            thresholds: [{ x: root.speedChart.x ?? -1, label: root.speedLabel(root.report.speed ?? 0),
                           y: root.speedChart.y ?? 0, yLabel: root.view.percent(root.speedChart.beats ?? 0) }]
        }
        Para {
            objectName: "speedBeats"
            color: win.nameColor
            text: root.names(qsTr("Faster than %1 of all other people."), [root.view.percent(root.report.speedBeats ?? 0)])
                + " " + root.names(qsTr("You are in the top %1."), [root.view.percent(root.topShare(root.report.speedBeats ?? 0))])
        }

        Report {
            objectName: "accuracyHistogram"
            kind: "histogram"
            bars: root.accuracyChart.bars ?? []
            ticks: root.ticks(root.accuracyChart.min ?? 0, root.accuracyChart.max ?? 0, v => root.view.percent(v))
            rightTicks: root.ticks(root.accuracyChart.cdfMin ?? 0, root.accuracyChart.cdfMax ?? 0, v => root.view.percent(v))
            thresholds: [{ x: root.accuracyChart.x ?? -1, label: root.view.percent(root.report.accuracy ?? 0),
                           y: root.accuracyChart.y ?? 0, yLabel: root.view.percent(root.accuracyChart.beats ?? 0) }]
        }
        Para {
            objectName: "accuracyBeats"
            color: win.nameColor
            text: root.names(qsTr("More accurate than %1 of all other people."), [root.view.percent(root.report.accuracyBeats ?? 0)])
                + " " + root.names(qsTr("You are in the top %1."), [root.view.percent(root.topShare(root.report.accuracyBeats ?? 0))])
        }

        Report {
            objectName: "timeToTypeHistogram"
            kind: "histogram"
            bars: root.timeChart.bars ?? []
            ticks: root.ticks(root.timeChart.min ?? 0, root.timeChart.max ?? 0, root.speedLabel)
        }
        Para { text: qsTr("Time to type a character histogram.") }

        Report {
            objectName: "chart"
            kind: "rolling"
            rolling: Object.assign({}, root.rollingChart, { average: root.report.speed ?? 0, averageLabel: root.speedLabel(root.report.speed ?? 0) })
            ticks: root.ticks(root.rollingChart.xMin ?? 0, root.rollingChart.xMax ?? 0, ms => root.view.clock(ms))
            leftTicks: root.ticks(root.rollingChart.yMin ?? 0, root.rollingChart.yMax ?? 0, root.speedLabel)
        }
        Para { text: qsTr("Typing speed change over time chart.") }

        Item { Layout.preferredHeight: 2 * win.rem }

        // Replay.tsx: the test typed again, with the keys held down.
        ColumnLayout {
            id: replayBox
            objectName: "replay"
            Layout.fillWidth: true
            spacing: win.rem

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 0.4 * win.rem
                NameValue {
                    objectName: "replayProgress"
                    name: qsTr("Progress:")
                    value: root.view.number(root.replay.progress, 0) + "/" + root.view.number(root.replay.length, 0)
                }
                NameValue { name: qsTr("Time:"); value: root.view.clock(root.replay.time) }
                NameValue { name: qsTr("Speed:"); value: root.view.speedText(root.replay.speed) + root.view.speedUnit }
            }

            TextBoard {
                objectName: "replayText"
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Math.max(column.width, implicitWidth)
                Layout.preferredHeight: implicitHeight
                chars: root.replay.chars
                font.family: catalog.textFont.family
                font.weight: catalog.textFont.weight
                font.italic: catalog.textFont.italic
                // TextLines.module.less: 2rem, centered and free to overflow the
                // column, as the test screen's lines are.
                font.pixelSize: Math.round(2 * win.rem)
                textColor: win.valueColor
                hitColor: win.hitColor
                missColor: win.errorColor
                caretColor: win.valueColor
                caretTextColor: win.valueColor
                whitespaceColor: win.specialColor
                caretShape: ["block", "box", "line", "underline"].indexOf(root.view.prefs["textDisplay.caretShapeStyle"]) + 1
                whitespaceStyle: ["space", "bar", "bullet"].indexOf(root.view.prefs["textDisplay.whitespaceStyle"]) + 1
                smoothCaret: root.view.prefs["textDisplay.caretMovementStyle"] === "smooth"
            }

            KeyboardView {
                objectName: "replayKeyboard"
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Math.min(column.width, 44 * win.rem)
                Layout.preferredHeight: implicitHeight
                layoutId: backend.layoutId
                geometryId: backend.geometryId
                zonesId: backend.zonesId
                depressedKeys: root.replay.depressedKeys
                font.pixelSize: Math.round(0.9 * win.rem)
                // theme.less: the frame is --primary-d1, the keys --primary with
                // --secondary symbols, and a depressed key the two swapped.
                frameColor: win.darken(theme.background, 0.05)
                keyColor: theme.background
                keyTextColor: theme.foreground
                deadTextColor: theme.colors.red || "#cc0000"
                ligatureTextColor: theme.colors.blue || "#6666ff"
                depressedColor: theme.foreground
                depressedTextColor: theme.background
            }
        }

        // keybr's 3rem spacer, less the replay's own bottom margin that the
        // column's spacing already gives.
        Item { Layout.preferredHeight: 0.8 * win.rem }

        Button {
            id: nextButton
            objectName: "nextButton"
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Next test")
            highlighted: true
            focusPolicy: Qt.NoFocus
            topInset: 0
            bottomInset: 0
            topPadding: 0
            bottomPadding: 0
            leftPadding: 0
            rightPadding: 0
            implicitHeight: 2 * win.rem
            onClicked: typingTest.newTest()
            // keybr's accent button: 0.85rem capitals in a 2rem box at least
            // 10rem wide.
            contentItem: Item {
                implicitWidth: nextRow.implicitWidth + 2 * win.rem
                Row {
                    id: nextRow
                    anchors.centerIn: parent
                    spacing: 0.2 * win.rem
                    // mdiSkipNext: a triangle and a bar, drawn in the label color.
                    Canvas {
                        id: skipIcon
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.round(1.8 * win.rem)
                        height: width
                        property color tint: theme.accentForeground
                        onTintChanged: requestPaint()
                        onWidthChanged: requestPaint()
                        onPaint: {
                            const c = getContext("2d"), u = width / 24
                            c.reset()
                            c.fillStyle = tint
                            c.beginPath()
                            c.moveTo(6 * u, 18 * u); c.lineTo(14.5 * u, 12 * u); c.lineTo(6 * u, 6 * u)
                            c.closePath()
                            c.fill()
                            c.fillRect(16 * u, 6 * u, 2 * u, 12 * u)
                        }
                    }
                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        text: nextButton.text.toUpperCase()
                        color: theme.accentForeground
                        font.pixelSize: Math.round(0.85 * win.rem)
                    }
                }
            }
            background: Rectangle {
                implicitWidth: 10 * win.rem
                implicitHeight: 2 * win.rem
                color: nextButton.down ? Qt.darker(theme.accent, 1.2) : nextButton.hovered ? Qt.lighter(theme.accent, 1.12) : theme.accent
                radius: 0.25 * win.rem
            }
        }
        Para {
            objectName: "enterHint"
            textFormat: Text.RichText
            text: qsTr("Press %1 to start a new test.").arg("<span style=\"color: " + win.valueColor + "; background-color: " + win.darken(theme.background, 0.05) + ";\">&nbsp;Enter&nbsp;</span>")
        }
    }
}
