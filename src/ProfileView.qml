import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Omakeybr

// The profile page, keybr's page-profile: how practice has gone so far, as
// numbers, charts, a calendar and a heatmap of the keyboard. Everything it
// shows comes from `profile`; this file only lays it out.
FocusScope {
    id: root
    focus: true

    // Characters per minute to the chosen unit, and the unit's name.
    property real speedFactor: 0.2
    property string speedUnit: "wpm"

    readonly property bool empty: profile.resultCount === 0
    readonly property int decimals: speedFactor < 0.1 ? 2 : 1
    readonly property color muted: Qt.alpha(theme.foreground, 0.55)
    // What each series of a chart is drawn in.
    readonly property var tones: ({
        // keybr's chart palette by hue: speed green, accuracy red, complexity
        // purple (the theme's blue), the target pink (the theme's magenta).
        speed: win.chartColor(theme.colors.green), trend: win.chartColor(theme.colors.green), accuracy: win.chartColor(theme.colors.red),
        complexity: win.chartColor(theme.colors.blue), target: win.chartColor(theme.colors.magenta)
    })
    property string speedPeriod: "average"
    property string accuracyPeriod: "average"
    property bool explain: true
    property int histogramTab: 0
    // The flickable of the page showing now.
    readonly property Flickable page: (empty ? emptyPage.item : filledPage.item) as Flickable

    Binding { target: profile; property: "active"; value: root.StackLayout.isCurrentItem === true }
    Binding { target: profile; property: "speedFactor"; value: root.speedFactor }

    function speedText(value) { return value.toLocaleString(Qt.locale(), 'f', decimals) }
    function withUnit(value) { return qsTr("%1%2").arg(speedText(value)).arg(speedUnit) } // keybr writes "35.0wpm".
    function percent(fraction, digits) { return qsTr("%1%").arg((fraction * 100).toLocaleString(Qt.locale(), 'f', digits)) }
    function integer(value) { return Math.round(value).toLocaleString(Qt.locale(), 'f', 0) }
    function clock(ms) {
        const pad = n => (n < 10 ? "0" : "") + n
        const seconds = Math.floor(ms / 1000)
        return pad(Math.floor(seconds / 3600)) + ":" + pad(Math.floor(seconds / 60) % 60) + ":" + pad(seconds % 60)
    }
    function duration(ms) {
        const minutes = Math.floor(ms / 60000)
        if (minutes >= 60)
            return qsTr("%1 h %2 min").arg(integer(Math.floor(minutes / 60))).arg(integer(minutes % 60))
        if (minutes > 0)
            return qsTr("%1 min %2 s").arg(integer(minutes)).arg(integer(Math.floor(ms / 1000) % 60))
        return qsTr("%1 s").arg(integer(Math.floor(ms / 1000)))
    }
    function colored(list) { return list.map(s => Object.assign({}, s, { color: tones[s.key] })) }
    function scrollBy(delta) {
        if (!page)
            return
        page.contentY = Math.max(0, Math.min(Math.max(0, page.contentHeight - page.height), page.contentY + delta))
    }
    function selectKey(step) {
        const keys = profile.keys
        let index = keys.findIndex(k => k.codePoint === profile.selectedKey)
        if (index < 0 || keys.length === 0)
            return
        index = Math.max(0, Math.min(keys.length - 1, index + step))
        profile.selectedKey = keys[index].codePoint
    }

    // Bare keys are free here: nothing on this page is typed into.
    Keys.onPressed: event => {
        if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
            return
        const rtl = Qt.application.layoutDirection === Qt.RightToLeft
        event.accepted = true
        switch (event.key) {
        case Qt.Key_PageDown: scrollBy(page.height * 0.9); break
        case Qt.Key_PageUp: scrollBy(-page.height * 0.9); break
        case Qt.Key_Down: scrollBy(80); break
        case Qt.Key_Up: scrollBy(-80); break
        case Qt.Key_Home: scrollBy(-page.contentHeight); break
        case Qt.Key_End: scrollBy(page.contentHeight); break
        case Qt.Key_Left: selectKey(rtl ? 1 : -1); break
        case Qt.Key_Right: selectKey(rtl ? -1 : 1); break
        default: event.accepted = false
        }
    }

    Component.onCompleted: forceActiveFocus()


    Loader {
        id: emptyPage
        objectName: "profileEmpty"
        anchors.fill: parent
        visible: root.empty
        active: root.empty
        sourceComponent: pageComponent
    }
    Loader {
        id: filledPage
        objectName: "profileFlick"
        readonly property real contentY: item ? item.contentY : 0
        anchors.fill: parent
        visible: !root.empty
        active: !root.empty
        sourceComponent: pageComponent
    }

    Component {
        id: pageComponent
        Flickable {
            id: flick
            clip: true
            contentWidth: width
            contentHeight: column.implicitHeight + win.rem * 4
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}

            ColumnLayout {
                id: column
                y: win.rem * 2
                x: (flick.width - width) / 2
                width: Math.min(flick.width - win.rem * 2, win.rem * 70)
                spacing: win.rem
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: win.rem

                    Rectangle {
                        Layout.alignment: Qt.AlignRight
                        // keybr's Button: 1.5rem of padding, at least 10rem wide.
                        implicitWidth: Math.max(win.rem * 10, explainLabel.implicitWidth + win.rem * 3)
                        implicitHeight: win.rem * 2
                        color: theme.accent
                        Label {
                            id: explainLabel
                            anchors.centerIn: parent
                            text: (root.explain ? "▼ " : "▶ ") + (root.explain ? qsTr("Hide explanations") : qsTr("Show explanations")).toUpperCase()
                            font.pixelSize: Math.round(win.rem * 0.85)
                            font.capitalization: Font.AllUppercase
                            color: theme.accentForeground
                        }
                        MouseArea { anchors.fill: parent; onClicked: root.explain = !root.explain }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: win.rem
                        Label {
                            text: qsTr("Show statistics for:")
                            font.pixelSize: win.rem
                            color: win.valueColor
                        }
                        ProfileSelector {
                            objectName: "layoutSelector"
                            options: profile.layouts
                            current: profile.layoutId
                            onSelected: id => profile.layoutId = id
                        }
                        ProfileSelector {
                            objectName: "classSelector"
                            options: profile.characterClasses
                            current: profile.characterClass
                            onSelected: id => profile.characterClass = id
                        }
                        Item { Layout.fillWidth: true }
                    }
                }

                ColumnLayout {
                    spacing: win.rem
                    Layout.fillWidth: true

                    Repeater {
                        model: [
                            { title: qsTr("All Time Statistics"), stats: profile.allTime },
                            { title: qsTr("Statistics for Today"), stats: profile.today }
                        ]
                        delegate: ColumnLayout {
                            id: summary
                            required property var modelData
                            readonly property var stats: modelData.stats
                            Layout.fillWidth: true
                            spacing: win.rem

                            Label {
                                text: summary.modelData.title
                                font.pixelSize: win.rem * 1.6
                                Layout.preferredHeight: win.rem * 2.4
                                verticalAlignment: Text.AlignVCenter
                                color: theme.foreground
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: win.rem
                                ProfileStat { title: qsTr("Time"); value: root.clock(summary.stats.time) }
                                ProfileStat { title: qsTr("Lessons"); value: root.integer(summary.stats.count) }
                                ProfileStat { title: qsTr("Top speed"); value: summary.stats.topSpeed > 0 ? root.withUnit(summary.stats.topSpeed) : qsTr("N/A") }
                                ProfileStat { title: qsTr("Average speed"); value: summary.stats.averageSpeed > 0 ? root.withUnit(summary.stats.averageSpeed) : qsTr("N/A") }
                                ProfileStat { title: qsTr("Top accuracy"); value: summary.stats.topAccuracy > 0 ? root.percent(summary.stats.topAccuracy, 1) : qsTr("N/A") }
                                ProfileStat { title: qsTr("Average accuracy"); value: summary.stats.averageAccuracy > 0 ? root.percent(summary.stats.averageAccuracy, 1) : qsTr("N/A") }
                            }
                        }
                    }
                }

                ProfileSection {
                    objectName: "streaksSection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Accuracy Streaks")
                    description: qsTr("Above are listed the longest continuous sequences of lessons with accuracy above a given threshold, along with statistics about every such sequence. The longer the sequence of lessons, the better.")

                    Label {
                        id: noStreaks
                        visible: profile.streaks.length === 0
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        color: win.valueColor
                        font.pixelSize: win.rem
                        // keybr's Para: a 1.5rem line.
                        topPadding: Math.max(0, (win.rem * 1.5 - noStreaksMetrics.height) / 2)
                        bottomPadding: topPadding
                        FontMetrics { id: noStreaksMetrics; font: noStreaks.font }
                        text: qsTr("You don’t have any accuracy streaks. Consider completing a lesson with a highest accuracy possible, regardless of typing speed.")
                    }
                    Repeater {
                        model: profile.streaks
                        delegate: RowLayout {
                            id: streak
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: win.rem
                            ProfileStat { valueSize: 1.4; title: qsTr("Accuracy threshold"); value: root.percent(streak.modelData.level, 0) }
                            ProfileStat { valueSize: 1.4; title: qsTr("Lessons"); value: root.integer(streak.modelData.lessons) }
                            ProfileStat { valueSize: 1.4; title: qsTr("Characters"); value: root.integer(streak.modelData.characters) }
                            ProfileStat { valueSize: 1.4; title: qsTr("Top speed"); value: root.withUnit(streak.modelData.topSpeed) }
                            ProfileStat { valueSize: 1.4; title: qsTr("Average speed"); value: root.withUnit(streak.modelData.averageSpeed) }
                            ProfileStat { valueSize: 1.4; title: qsTr("Start date"); value: new Date(streak.modelData.startTime).toLocaleDateString(Qt.locale(), Locale.ShortFormat) }
                        }
                    }
                }

                // keybr's TabList: a 3rem lead-in, 3rem tall tabs at least 10rem
                // wide, and a separator line under everything but the open tab.
                RowLayout {
                    id: tabRow
                    Layout.fillWidth: true
                    Layout.bottomMargin: 0
                    spacing: 0
                    readonly property color line: (theme.light ? win.darken(theme.background, 0.05) : win.lighten(theme.background, 0.05))
                    Rectangle {
                        implicitWidth: win.rem * 3
                        implicitHeight: win.rem * 3
                        color: "transparent"
                        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: tabRow.line }
                    }
                    Repeater {
                        model: [qsTr("Relative Typing Speed"), qsTr("Relative Accuracy")]
                        delegate: RowLayout {
                            id: tab
                            required property int index
                            required property string modelData
                            readonly property bool current: root.histogramTab === index
                            spacing: 0
                            Rectangle {
                                visible: tab.index > 0
                                implicitWidth: win.rem
                                implicitHeight: win.rem * 3
                                color: "transparent"
                                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: tabRow.line }
                            }
                            Rectangle {
                                implicitWidth: Math.max(win.rem * 10, tabLabel.implicitWidth + win.rem * 2)
                                implicitHeight: win.rem * 3
                                color: "transparent"
                                Rectangle { width: parent.width; height: 1; color: tabRow.line }
                                Rectangle { width: 1; height: parent.height; color: tabRow.line }
                                Rectangle { x: parent.width - 1; width: 1; height: parent.height; color: tabRow.line }
                                Rectangle { visible: !tab.current; anchors.bottom: parent.bottom; width: parent.width; height: 1; color: tabRow.line }
                                Label {
                                    id: tabLabel
                                    anchors.centerIn: parent
                                    text: tab.modelData
                                    font.pixelSize: win.rem
                                    color: tab.current ? theme.foreground : win.mix(theme.background, theme.foreground, 0.6)
                                }
                                MouseArea { anchors.fill: parent; onClicked: root.histogramTab = tab.index }
                            }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: win.rem * 3
                        color: "transparent"
                        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: tabRow.line }
                    }
                }

                // Where the speed and the accuracy stand among all keybr users.
                Repeater {
                    model: [
                        { speed: true, title: qsTr("Relative Typing Speed"), description: qsTr("See how fast you type relative to other users. The higher the bar is, the more people type at that speed. Your position is marked with the colored vertical lines."), lead: qsTr("This is a histogram of the typing speeds of all users, and your position in relation to them.") },
                        { speed: false, title: qsTr("Relative Accuracy"), description: qsTr("See how accurate you type relative to other users. The higher the bar is, the more people type at that accuracy. Your position is marked with the colored vertical lines."), lead: qsTr("This is a histogram of the accuracies of all users, and your position in relation to them.") }
                    ]
                    delegate: ProfileSection {
                        id: histogram
                        required property var modelData
                        readonly property bool speed: modelData.speed
                        readonly property var stats: speed ? profile.speedHistogram : profile.accuracyHistogram
                        readonly property string period: speed ? root.speedPeriod : root.accuracyPeriod
                        readonly property real beats: period === "top" ? stats.topBeats : stats.averageBeats
                        readonly property real position: period === "top" ? stats.topPosition : stats.averagePosition
                        readonly property real value: period === "top" ? stats.top : stats.average
                        readonly property string beatsText: beats >= 0 ? root.percent(beats, 0) : qsTr("N/A")

                        visible: root.histogramTab === (speed ? 0 : 1)
                        objectName: speed ? "speedHistogramSection" : "accuracyHistogramSection"
                        Layout.fillWidth: true
                        explain: root.explain
                        title: modelData.title
                        description: modelData.description
                        lead: modelData.lead

                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            font.pixelSize: win.rem
                            color: win.valueColor
                            text: histogram.speed
                                ? (histogram.period === "top"
                                    ? qsTr("Your all time top speed beats %1 of all other people.")
                                    : qsTr("Your all time average speed beats %1 of all other people.")).arg(histogram.beatsText)
                                : (histogram.period === "top"
                                    ? qsTr("Your all time top accuracy beats %1 of all other people.")
                                    : qsTr("Your all time average accuracy beats %1 of all other people.")).arg(histogram.beatsText)
                        }
                        ChartItem {
                            Layout.fillWidth: true
                            Layout.leftMargin: -win.rem
                            Layout.rightMargin: -win.rem
                            Layout.preferredHeight: win.rem * 25
                            kind: "histogram"
                            bars: histogram.stats.bars
                            thresholds: histogram.position >= 0 ? [{
                                x: histogram.position,
                                label: histogram.speed ? root.withUnit(histogram.value) : root.percent(histogram.value, 1),
                                y: histogram.beats,
                                yLabel: root.percent(histogram.beats, 0)
                            }] : []
                            ticks: histogram.speed
                                ? [0, 1, 2, 3, 4].map(i => root.withUnit(i / 4 * (histogram.stats.bars.length - 1) * root.speedFactor))
                                : [0, 1, 2, 3, 4].map(i => root.percent(0.8 + i * 0.05, 0))
                            rightTicks: [0, 1, 2, 3, 4].map(i => root.percent(i / 4, 0))
                            lineHeight: win.rem
                            speedColor: win.chartColor(theme.colors.green)
                            thresholdColor: win.chartColor(theme.colors.magenta)
                            valueColor: theme.foreground
                            gridColor: (theme.light ? win.darken(theme.background, 0.1) : win.lighten(theme.background, 0.1))
                            textColor: theme.foreground
                            font.pixelSize: win.rem * 0.7
                            font.family: win.monoFamily
                            emptyTitle: qsTr("Not enough data")
                            emptyText: qsTr("Complete a few more lessons to get more data points.")
                            headerFont.pixelSize: win.rem * 2.2
                            subheaderFont.pixelSize: win.rem
                            keyFont.pixelSize: win.rem
                            keyFont.family: win.monoFamily
                            emptyStyle: "grid"
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Item { Layout.fillWidth: true }
                            ProfileRadio {
                                text: histogram.speed ? qsTr("Average speed") : qsTr("Average accuracy")
                                checked: histogram.period === "average"
                                onClicked: if (histogram.speed) root.speedPeriod = "average"; else root.accuracyPeriod = "average"
                            }
                            ProfileRadio {
                                Layout.leftMargin: win.rem
                                text: histogram.speed ? qsTr("Top speed") : qsTr("Top accuracy")
                                checked: histogram.period === "top"
                                onClicked: if (histogram.speed) root.speedPeriod = "top"; else root.accuracyPeriod = "top"
                            }
                            Item { Layout.fillWidth: true }
                        }
                    }
                }

                ProfileSection {
                    objectName: "progressSection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Learning Progress Overview")
                    lead: qsTr("This chart shows the learning progress overview for all keys.")

                    ChartItem {
                        Layout.fillWidth: true
                        Layout.leftMargin: -win.rem
                        Layout.rightMargin: -win.rem
                        Layout.preferredHeight: win.rem * 35
                        kind: "progress"
                        progress: profile.keyProgress
                        letters: profile.keyProgress.letters
                        slowColor: "#cc0000"
                        fastColor: "#60d788"
                        textColor: root.muted
                        gridColor: (theme.light ? win.darken(theme.background, 0.1) : win.lighten(theme.background, 0.1))
                        valueColor: theme.foreground
                        lineHeight: win.rem
                        font.pixelSize: win.rem * 0.7
                        font.family: win.monoFamily
                        emptyStyle: "progress"
                        emptyTitle: qsTr("Not enough data")
                        emptyText: qsTr("Complete a few more lessons to get more data points.")
                        headerFont.pixelSize: win.rem * 2.2
                        subheaderFont.pixelSize: win.rem
                        keyFont.pixelSize: win.rem
                        keyFont.family: win.monoFamily
                    }
                    ProfileLegend {
                        Layout.fillWidth: true
                        prefix: qsTr("Horizontal axis: lesson number. Vertical axis: typing speed for each individual key,")
                        items: [
                            { color: "#cc0000", text: qsTr("slow") },
                            { color: "#60d788", text: qsTr("fast") }
                        ]
                    }
                }

                ProfileSection {
                    objectName: "speedSection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Typing Speed")
                    lead: qsTr("This chart shows how overall typing speed changes over time.")

                    ChartItem {
                        Layout.fillWidth: true
                        Layout.leftMargin: -win.rem
                        Layout.rightMargin: -win.rem
                        Layout.preferredHeight: win.rem * 25
                        kind: "line"
                        series: root.colored(profile.speedChart.series)
                        yMin: profile.speedChart.yMin ?? 0
                        yMax: profile.speedChart.yMax ?? 0
                        rightMin: profile.speedChart.rightMin ?? 0
                        rightMax: profile.speedChart.rightMax ?? 0
                        rightSuffix: "%"
                        showXTicks: true
                        textColor: root.muted
                        gridColor: (theme.light ? win.darken(theme.background, 0.1) : win.lighten(theme.background, 0.1))
                        font.pixelSize: 11
                        emptyTitle: qsTr("Not enough data")
                        emptyText: qsTr("Complete a few more lessons to get more data points.")
                        headerFont.pixelSize: win.rem * 2.2
                        subheaderFont.pixelSize: win.rem
                        keyFont.pixelSize: win.rem
                        keyFont.family: win.monoFamily
                        valueColor: theme.foreground
                        lineHeight: win.rem
                        emptyStyle: "grid"
                    }
                    ProfileSmoothness {
                        Layout.fillWidth: true
                        value: profile.speedSmoothness
                        onMoved: value => profile.speedSmoothness = value
                    }
                    ProfileLegend {
                        Layout.fillWidth: true
                        prefix: qsTr("Horizontal axis: lesson number. Vertical axis:")
                        items: [
                            { color: root.tones.speed, text: qsTr("typing speed") },
                            { color: root.tones.accuracy, text: qsTr("typing accuracy") },
                            { color: root.tones.complexity, text: qsTr("number of keys in the lessons") }
                        ]
                    }
                }

                ProfileSection {
                    objectName: "keySpeedSection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Key Typing Speed")
                    lead: qsTr("This chart shows the typing speed change for each individual key.")

                    ProfileKeys {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.maximumWidth: parent.width
                        Layout.preferredWidth: lineWidth
                        compact: true
                        keys: profile.keys
                        selectedKey: profile.selectedKey
                        onSelected: codePoint => profile.selectedKey = codePoint
                    }

                    Flow {
                        objectName: "keyDetails"
                        Layout.fillWidth: true
                        spacing: 40
                        readonly property var details: profile.keyDetails

                        Metric {
                            visible: parent.details.calibrated
                            title: qsTr("Last speed")
                            value: qsTr("%1 (%2)").arg(root.withUnit(parent.details.speed ?? 0)).arg(root.percent(parent.details.confidence ?? 0, 0))
                        }
                        Metric {
                            visible: parent.details.calibrated
                            title: qsTr("Top speed")
                            value: qsTr("%1 (%2)").arg(root.withUnit(parent.details.bestSpeed ?? 0)).arg(root.percent(parent.details.bestConfidence ?? 0, 0))
                        }
                        Metric {
                            visible: parent.details.calibrated
                            title: qsTr("Learning rate")
                            value: parent.details.hasLearningRate
                                ? qsTr("%1/lesson").arg((parent.details.learningRate > 0 ? "+" : parent.details.learningRate < 0 ? "−" : "") + root.withUnit(Math.abs(parent.details.learningRate)))
                                : qsTr("Uncertain")
                            detail: parent.details.remainingLessons > 0 ? qsTr("about %Ln lessons to go", "", Math.ceil(parent.details.remainingLessons)) : ""
                            trend: parent.details.hasLearningRate ? Math.sign(parent.details.learningRate) : 0
                        }
                        Label {
                            visible: !parent.details.calibrated
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            font.pixelSize: win.rem
                            color: win.mix(theme.background, theme.foreground, 0.8)
                            text: qsTr("Not calibrated, need more samples.")
                        }
                    }

                    ChartItem {
                        Layout.fillWidth: true
                        Layout.leftMargin: -win.rem
                        Layout.rightMargin: -win.rem
                        Layout.preferredHeight: win.rem * 25
                        kind: "line"
                        series: root.colored(profile.keyChart.series)
                        yMin: profile.keyChart.yMin ?? 0
                        yMax: profile.keyChart.yMax ?? 0
                        showXTicks: true
                        textColor: root.muted
                        gridColor: (theme.light ? win.darken(theme.background, 0.1) : win.lighten(theme.background, 0.1))
                        font.pixelSize: 11
                        emptyTitle: qsTr("Not enough data")
                        emptyText: qsTr("Complete a few more lessons to get more data points.")
                        headerFont.pixelSize: win.rem * 2.2
                        subheaderFont.pixelSize: win.rem
                        keyFont.pixelSize: win.rem
                        keyFont.family: win.monoFamily
                        valueColor: theme.foreground
                        lineHeight: win.rem
                        emptyStyle: "grid"
                    }
                    ProfileSmoothness {
                        Layout.fillWidth: true
                        value: profile.keySmoothness
                        onMoved: value => profile.keySmoothness = value
                    }
                    ProfileLegend {
                        Layout.fillWidth: true
                        prefix: qsTr("Horizontal axis: lesson number. Vertical axis:")
                        items: [
                            { color: root.tones.speed, text: qsTr("typing speed for the currently selected key") },
                            { color: root.tones.target, text: qsTr("target typing speed") }
                        ]
                    }
                }

                ProfileSection {
                    objectName: "keySpeedHistogramSection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Key Typing Speed Histogram")
                    lead: qsTr("This chart shows the average typing speed for each individual key.")

                    ChartItem {
                        Layout.fillWidth: true
                        Layout.leftMargin: -win.rem
                        Layout.rightMargin: -win.rem
                        Layout.preferredHeight: win.rem * 18
                        kind: "bar"
                        // The letter axis, which keybr draws under the empty frame too.
                        letters: profile.keyProgress.letters
                        bars: profile.keySpeedHistogram.bars.map(b => Object.assign({}, b, { color: root.tones.speed }))
                        yMin: 0
                        yMax: profile.keySpeedHistogram.yMax
                        barColor: root.tones.speed
                        textColor: root.muted
                        gridColor: (theme.light ? win.darken(theme.background, 0.1) : win.lighten(theme.background, 0.1))
                        font.pixelSize: 11
                        emptyTitle: qsTr("Not enough data")
                        emptyText: qsTr("Complete a few more lessons to get more data points.")
                        headerFont.pixelSize: win.rem * 2.2
                        subheaderFont.pixelSize: win.rem
                        keyFont.pixelSize: win.rem
                        keyFont.family: win.monoFamily
                        valueColor: theme.foreground
                        lineHeight: win.rem
                        emptyStyle: "frame"
                    }
                }

                ProfileSection {
                    objectName: "frequencySection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Key Frequency Histogram")
                    lead: qsTr("This chart shows relative key frequencies.")

                    // keybr draws the three frames and one message when there is no data.
                    ChartItem {
                        visible: profile.keyHits.bars.length === 0
                        Layout.fillWidth: true
                        Layout.leftMargin: -win.rem
                        Layout.rightMargin: -win.rem
                        Layout.preferredHeight: profile.keyHits.bars.length === 0 ? win.rem * 28 : 0
                        kind: "bar"
                        letters: profile.keyProgress.letters
                        gridColor: (theme.light ? win.darken(theme.background, 0.1) : win.lighten(theme.background, 0.1))
                        valueColor: theme.foreground
                        lineHeight: win.rem
                        emptyStyle: "frames"
                        emptyTitle: qsTr("Not enough data")
                        emptyText: qsTr("Complete a few more lessons to get more data points.")
                        headerFont.pixelSize: win.rem * 2.2
                        subheaderFont.pixelSize: win.rem
                        keyFont.pixelSize: win.rem
                        keyFont.family: win.monoFamily
                    }
                    Repeater {
                        model: [
                            { data: profile.keyHits, color: win.chartColor(theme.colors.blue), decimals: 0 },
                            { data: profile.keyMisses, color: win.chartColor(theme.colors.red), decimals: 0 },
                            { data: profile.keyRatios, color: win.chartColor(theme.colors.magenta), decimals: 2 }
                        ]
                        delegate: Item {
                            id: frequency
                            visible: modelData.data.bars.length > 0
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredHeight: modelData.data.bars.length > 0 ? win.rem * 28 / 3 : 0

                            ChartItem {
                                anchors.fill: parent
                                kind: "bar"
                                bars: frequency.modelData.data.bars
                                barColor: frequency.modelData.color
                                yDecimals: frequency.modelData.decimals
                                textColor: root.muted
                                gridColor: (theme.light ? win.darken(theme.background, 0.1) : win.lighten(theme.background, 0.1))
                                font.pixelSize: 11
                                emptyTitle: qsTr("Not enough data")
                                emptyText: qsTr("Complete a few more lessons to get more data points.")
                                headerFont.pixelSize: win.rem * 2.2
                                subheaderFont.pixelSize: win.rem
                                keyFont.pixelSize: win.rem
                                keyFont.family: win.monoFamily
                                valueColor: theme.foreground
                                lineHeight: win.rem
                                emptyStyle: "frame"
                            }
                        }
                    }
                    ProfileLegend {
                        Layout.fillWidth: true
                        prefix: qsTr("Bar color:")
                        items: [
                            { color: win.chartColor(theme.colors.blue), text: qsTr("hit count") },
                            { color: win.chartColor(theme.colors.red), text: qsTr("miss count") },
                            { color: win.chartColor(theme.colors.magenta), text: qsTr("miss/hit ratio (relative miss frequency)") }
                        ]
                    }
                }


                ProfileSection {
                    objectName: "heatmapSection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Key Frequency Heatmap")
                    lead: qsTr("This chart shows relative key frequencies as a heatmap.")

                    KeyboardView {
                        id: keyboardHeat
                        objectName: "heatmap"
                        Layout.alignment: Qt.AlignHCenter
                        Layout.fillWidth: true
                        Layout.maximumWidth: 820
                        Layout.preferredHeight: implicitHeight
                        layoutId: profile.layoutId
                        geometryId: profile.layoutId === backend.layoutId ? backend.geometryId : ""
                        zonesId: profile.layoutId === backend.layoutId ? backend.zonesId : ""
                        heatmap: profile.hitHeatmap
                        missHeatmap: profile.missHeatmap
                        splitHeatmap: true
                        normalizeHeatmap: true
                        heatmapColor: Qt.alpha(win.chartColor(theme.colors.blue), 0.8)
                        missColor: Qt.alpha(win.chartColor(theme.colors.red), 0.8)
                        font.pixelSize: 12
                        // The keyboard in keybr's keyboard colors (theme.less),
                        // as on the practice page.
                        frameColor: win.darken(theme.background, 0.05)
                        keyColor: theme.background
                        keyTextColor: theme.foreground
                        deadTextColor: theme.colors.red || "#cc0000"
                        ligatureTextColor: theme.colors.blue || "#6666ff"
                    }
                    ProfileLegend {
                        Layout.fillWidth: true
                        prefix: qsTr("Circle color:")
                        items: [
                            { color: win.chartColor(theme.colors.blue), text: qsTr("hit count") },
                            { color: win.chartColor(theme.colors.red), text: qsTr("miss count") }
                        ]
                    }
                }

                ProfileSection {
                    objectName: "calendarSection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Practice Calendar")
                    lead: qsTr("This calendar shows the dates of active learning.")

                    CalendarItem {
                        id: calendar
                        objectName: "calendar"
                        Layout.fillWidth: true
                        Layout.preferredHeight: implicitHeight
                        months: profile.calendar
                        weekdayNames: qsTr("M|T|W|T|F|S|S").split("|")
                        textColor: theme.foreground
                        mutedColor: win.mix(theme.background, theme.foreground, 0.8)
                        cellColor: (theme.light ? win.lighten(theme.background, 0.03) : win.darken(theme.background, 0.03))
                        captionColor: (theme.light ? win.darken(theme.background, 0.05) : win.lighten(theme.background, 0.05))
                        headerColor: (theme.light ? win.darken(theme.background, 0.1) : win.lighten(theme.background, 0.1))
                        borderColor: (theme.light ? win.darken(theme.background, 0.05) : win.lighten(theme.background, 0.05))
                        cellSize: win.rem * 1.5
                        activeColor: win.chartColor(theme.colors.blue)
                        activeTextColor: theme.foreground
                        font.pixelSize: win.rem * 0.75

                        function tip(day) {
                            if (day.day === undefined)
                                return ""
                            const date = new Date(day.year, day.month - 1, day.day).toLocaleDateString(Qt.locale(), Locale.LongFormat)
                            if (day.count === 0)
                                return qsTr("%1: no practice").arg(date)
                            return qsTr("%1: %2, %3, %4 at %5").arg(date).arg(qsTr("%Ln lessons", "", day.count)).arg(root.duration(day.time))
                                .arg(root.withUnit(day.speed)).arg(root.percent(day.accuracy, 1))
                        }
                        ToolTip {
                            visible: calendar.hovered.day !== undefined
                            x: (calendar.hovered.x ?? 0) + (calendar.hovered.width ?? 0) / 2 - width / 2
                            y: (calendar.hovered.y ?? 0) + (calendar.hovered.height ?? 0) + 4
                            text: calendar.tip(calendar.hovered)
                        }
                    }
                    // keybr's EffortLegend: 4rem cells on the calendar's cell color.
                    Row {
                        visible: profile.calendar.length > 0
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 0
                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Daily goal:") + " "
                            font.pixelSize: win.rem * 0.9
                            color: win.mix(theme.background, theme.foreground, 0.8)
                        }
                        Repeater {
                            model: [1, 0.75, 0.5, 0.25, 0]
                            delegate: Rectangle {
                                required property real modelData
                                width: win.rem * 4
                                height: win.rem * 2
                                color: (theme.light ? win.lighten(theme.background, 0.03) : win.darken(theme.background, 0.03))
                                Rectangle {
                                    anchors.fill: parent
                                    color: Qt.alpha(win.chartColor(theme.colors.blue), parent.modelData)
                                }
                                Label {
                                    anchors.centerIn: parent
                                    text: root.percent(parent.modelData, 0)
                                    font.pixelSize: win.rem * 0.9
                                    color: win.mix(theme.background, theme.foreground, 0.8)
                                }
                            }
                        }
                    }
                }

                // keybr's profile footer: download the results in keybr's
                // export format, or delete them all after asking.
                RowLayout {
                    objectName: "profileFooter"
                    Layout.fillWidth: true
                    Layout.topMargin: win.rem
                    ProfileButton {
                        objectName: "downloadData"
                        text: qsTr("Download data")
                        glyph: "\u2913"
                        enabled: !transfer.busy
                        onClicked: transfer.exportResults()
                    }
                    Item { Layout.fillWidth: true }
                    ProfileButton {
                        objectName: "resetStatistics"
                        text: qsTr("Reset statistics")
                        glyph: "\u2715"
                        enabled: store.error === ""
                        onClicked: resetStatisticsDialog.open()
                    }
                }
            }
        }
    }

    // keybr's accent button with a glyph and capitals, 2rem high.
    // keybr's RadioBox, as on the settings page: an accent ring, filled
    // while checked, beside its label.
    component ProfileRadio: Item {
        id: radio
        property bool checked
        property string text
        signal clicked
        implicitWidth: ring.width + 0.5 * win.rem + radioLabel.implicitWidth
        implicitHeight: 2 * win.rem
        Rectangle {
            id: ring
            width: 1.4 * win.rem
            height: width
            y: (parent.height - height) / 2
            radius: width / 2
            color: "transparent"
            border.color: theme.accent
            border.width: Math.max(1, Math.round(0.15 * win.rem))
            Rectangle {
                anchors.centerIn: parent
                width: 0.7 * win.rem
                height: width
                radius: width / 2
                color: theme.accent
                visible: radio.checked
            }
        }
        Label {
            id: radioLabel
            x: ring.width + 0.5 * win.rem
            anchors.verticalCenter: parent.verticalCenter
            text: radio.text
            font.pixelSize: win.rem
            color: theme.foreground
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: radio.clicked()
        }
    }

    component ProfileButton: Rectangle {
        id: button
        property string text
        property string glyph
        signal clicked
        implicitWidth: Math.max(10 * win.rem, buttonLabel.implicitWidth + 3 * win.rem)
        implicitHeight: 2 * win.rem
        radius: 0.25 * win.rem
        opacity: enabled ? 1 : 0.5
        color: buttonHover.hovered && enabled ? win.lighten(theme.accent, 0.1) : theme.accent
        Label {
            id: buttonLabel
            anchors.centerIn: parent
            text: (button.glyph !== "" ? button.glyph + "  " : "") + button.text.toUpperCase()
            color: theme.accentForeground
            font.pixelSize: Math.round(0.85 * win.rem)
        }
        HoverHandler { id: buttonHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: if (button.enabled) button.clicked() }
    }

    Dialog {
        id: resetStatisticsDialog
        objectName: "resetStatisticsDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 2 * win.rem
        // Dismissing the question, with Escape or a click outside, keeps the results.
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle { color: theme.background; border.color: win.separatorColor }
        header: Label {
            text: qsTr("Reset statistics?")
            font.pixelSize: Math.round(1.6 * win.rem)
            color: win.valueColor
            leftPadding: 2 * win.rem
            rightPadding: 2 * win.rem
            topPadding: 2 * win.rem
        }
        contentItem: Label {
            text: qsTr("Every result is deleted, and the statistics start over. This cannot be undone.")
            wrapMode: Text.WordWrap
            width: 40 * win.rem
            color: win.valueColor
        }
        footer: Item {
            implicitHeight: 4 * win.rem
            Row {
                anchors.right: parent.right
                anchors.rightMargin: 2 * win.rem
                anchors.verticalCenter: parent.verticalCenter
                spacing: win.rem
                ProfileButton {
                    text: qsTr("Cancel")
                    onClicked: resetStatisticsDialog.reject()
                }
                ProfileButton {
                    objectName: "resetStatisticsAccept"
                    text: qsTr("Delete")
                    onClicked: resetStatisticsDialog.accept()
                }
            }
        }
        onAccepted: store.clear()
    }
}
