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
        speed: theme.accent, trend: theme.accent, accuracy: theme.colors.green, complexity: theme.colors.magenta,
        fit: theme.colors.orange, target: theme.colors.yellow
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
    function withUnit(value) { return qsTr("%1 %2").arg(speedText(value)).arg(speedUnit) }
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
                        implicitWidth: explainLabel.implicitWidth + win.rem * 2
                        implicitHeight: win.rem * 2
                        color: theme.accent
                        Label {
                            id: explainLabel
                            anchors.centerIn: parent
                            text: (root.explain ? "▼ " : "▶ ") + (root.explain ? qsTr("Hide explanations") : qsTr("Show explanations")).toUpperCase()
                            font.pixelSize: win.rem * 0.8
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
                            font.pixelSize: win.rem * 0.9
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
                            spacing: win.rem * 0.6

                            Label {
                                text: summary.modelData.title
                                font.pixelSize: win.rem * 1.8
                                font.weight: Font.Light
                                color: win.valueColor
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
                    title: qsTr("Accuracy streaks")
                    description: qsTr("Listed are the longest continuous sequences of lessons with accuracy above a given threshold. The longer the sequence of lessons, the better.")

                    Label {
                        visible: profile.streaks.length === 0
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        color: win.valueColor
                        font.pixelSize: win.rem
                        text: qsTr("You don’t have any accuracy streaks. Consider completing a lesson with the highest accuracy possible, regardless of typing speed.")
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

                // keybr's tabs over the two histograms.
                Item {
                    Layout.fillWidth: true
                    Layout.bottomMargin: -win.rem
                    implicitHeight: tabRow.implicitHeight + 1
                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: 1
                        color: win.separatorColor
                    }
                    Row {
                        id: tabRow
                        x: win.rem
                        Repeater {
                            model: [qsTr("Relative typing speed"), qsTr("Relative accuracy")]
                            delegate: Rectangle {
                                id: tab
                                required property int index
                                required property string modelData
                                readonly property bool current: root.histogramTab === index
                                width: tabLabel.implicitWidth + win.rem * 2.4
                                height: tabLabel.implicitHeight + win.rem * 1.2
                                color: current ? win.surfaceColor : "transparent"
                                border.width: current ? 1 : 0
                                border.color: win.separatorColor
                                Rectangle {
                                    visible: tab.current
                                    anchors.bottom: parent.bottom
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    width: parent.width - 2
                                    height: 2
                                    color: win.surfaceColor
                                }
                                Label {
                                    id: tabLabel
                                    anchors.centerIn: parent
                                    text: tab.modelData
                                    font.pixelSize: win.rem * 0.9
                                    color: tab.current ? win.valueColor : win.nameColor
                                }
                                MouseArea { anchors.fill: parent; onClicked: root.histogramTab = tab.index }
                            }
                        }
                    }
                }

                // Where the speed and the accuracy stand among all keybr users.
                Repeater {
                    model: [
                        { speed: true, title: qsTr("Relative typing speed"), description: qsTr("This is a histogram of the typing speeds of all users, and your position in relation to them.") },
                        { speed: false, title: qsTr("Relative accuracy"), description: qsTr("This is a histogram of the accuracies of all users, and your position in relation to them.") }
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
                            Layout.preferredHeight: 240
                            kind: "bar"
                            bars: histogram.stats.bars
                            markers: histogram.position >= 0 ? [{
                                position: histogram.position,
                                label: histogram.speed ? root.withUnit(histogram.value) : root.percent(histogram.value, 1),
                                color: theme.colors.red
                            }] : []
                            barRatio: 1
                            barColor: Qt.alpha(theme.accent, 0.8)
                            overlayColor: theme.colors.yellow
                            leftLabels: false
                            yMin: 0
                            yMax: 1
                            rightMin: 0
                            rightMax: 100
                            rightSuffix: "%"
                            textColor: root.muted
                            gridColor: Qt.alpha(theme.foreground, 0.12)
                            font.pixelSize: 11
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Item { Layout.fillWidth: true }
                            RadioButton {
                                font.pixelSize: win.rem * 0.9
                                focusPolicy: Qt.NoFocus
                                text: histogram.speed ? qsTr("Average speed") : qsTr("Average accuracy")
                                checked: histogram.period === "average"
                                onClicked: if (histogram.speed) root.speedPeriod = "average"; else root.accuracyPeriod = "average"
                            }
                            RadioButton {
                                font.pixelSize: win.rem * 0.9
                                focusPolicy: Qt.NoFocus
                                text: histogram.speed ? qsTr("Top speed") : qsTr("Top accuracy")
                                checked: histogram.period === "top"
                                onClicked: if (histogram.speed) root.speedPeriod = "top"; else root.accuracyPeriod = "top"
                            }
                            Item { Layout.fillWidth: true }
                        }
                        ProfileLegend {
                            Layout.fillWidth: true
                            items: [
                                { color: Qt.alpha(theme.accent, 0.8), text: qsTr("share of all users") },
                                { color: theme.colors.yellow, text: qsTr("cumulative share") },
                                { color: theme.colors.red, text: qsTr("your position") }
                            ]
                        }
                    }
                }

                ProfileSection {
                    objectName: "progressSection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Learning progress overview")
                    description: qsTr("Each letter with its best speed and how close that is to the target. Click a letter to chart it below.")

                    ProfileKeys {
                        Layout.fillWidth: true
                        keys: profile.keys
                        selectedKey: profile.selectedKey
                        decimals: root.decimals
                        speedUnit: root.speedUnit
                        onSelected: codePoint => profile.selectedKey = codePoint
                    }
                }

                ProfileSection {
                    objectName: "speedSection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Typing speed")
                    description: qsTr("This chart shows how overall typing speed changes over time.")

                    ChartItem {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 280
                        kind: "line"
                        series: root.colored(profile.speedChart.series)
                        yMin: profile.speedChart.yMin ?? 0
                        yMax: profile.speedChart.yMax ?? 0
                        rightMin: profile.speedChart.rightMin ?? 0
                        rightMax: profile.speedChart.rightMax ?? 0
                        rightSuffix: "%"
                        showXTicks: true
                        textColor: root.muted
                        gridColor: Qt.alpha(theme.foreground, 0.12)
                        font.pixelSize: 11
                        emptyText: qsTr("Not enough lessons yet")
                    }
                    ProfileSmoothness {
                        Layout.fillWidth: true
                        value: profile.speedSmoothness
                        onMoved: value => profile.speedSmoothness = value
                    }
                    ProfileLegend {
                        Layout.fillWidth: true
                        items: [
                            { color: root.tones.speed, text: qsTr("typing speed (%1)").arg(root.speedUnit) },
                            { color: root.tones.accuracy, text: qsTr("typing accuracy") },
                            { color: root.tones.complexity, text: qsTr("number of keys in the lessons") }
                        ]
                    }
                }

                ProfileSection {
                    objectName: "keySpeedSection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Key typing speed")
                    description: qsTr("This chart shows the typing speed change for each individual key. Choose a key above or with the left and right arrow keys.")

                    ProfileKeys {
                        Layout.fillWidth: true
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
                            color: root.muted
                            text: qsTr("Not calibrated, need more samples.")
                        }
                    }

                    ChartItem {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 280
                        kind: "line"
                        series: root.colored(profile.keyChart.series)
                        yMin: profile.keyChart.yMin ?? 0
                        yMax: profile.keyChart.yMax ?? 0
                        showXTicks: true
                        textColor: root.muted
                        gridColor: Qt.alpha(theme.foreground, 0.12)
                        font.pixelSize: 11
                        emptyText: qsTr("Not enough lessons with this key yet")
                    }
                    ProfileSmoothness {
                        Layout.fillWidth: true
                        value: profile.keySmoothness
                        onMoved: value => profile.keySmoothness = value
                    }
                    ProfileLegend {
                        Layout.fillWidth: true
                        items: [
                            { color: root.tones.speed, text: qsTr("typing speed of the key (%1)").arg(root.speedUnit) },
                            { color: root.tones.fit, text: qsTr("learning rate fit") },
                            { color: root.tones.target, text: qsTr("target speed") }
                        ]
                    }
                }

                ProfileSection {
                    objectName: "keySpeedHistogramSection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Key typing speed histogram")
                    description: qsTr("This chart shows the average typing speed for each individual key.")

                    ChartItem {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 220
                        kind: "bar"
                        bars: profile.keySpeedHistogram.bars.map(b => Object.assign({}, b, { color: root.tones.speed }))
                        yMin: 0
                        yMax: profile.keySpeedHistogram.yMax
                        barColor: root.tones.speed
                        textColor: root.muted
                        gridColor: Qt.alpha(theme.foreground, 0.12)
                        font.pixelSize: 11
                        emptyText: qsTr("Not enough lessons yet")
                    }
                }

                ProfileSection {
                    objectName: "frequencySection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Key frequency histogram")
                    description: qsTr("This chart shows relative key frequencies.")

                    Repeater {
                        model: [
                            { data: profile.keyHits, color: theme.colors.green, decimals: 0 },
                            { data: profile.keyMisses, color: theme.colors.red, decimals: 0 },
                            { data: profile.keyRatios, color: theme.colors.yellow, decimals: 2 }
                        ]
                        delegate: Item {
                            id: frequency
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredHeight: 150

                            ChartItem {
                                anchors.fill: parent
                                kind: "bar"
                                bars: frequency.modelData.data.bars
                                barColor: frequency.modelData.color
                                yDecimals: frequency.modelData.decimals
                                textColor: root.muted
                                gridColor: Qt.alpha(theme.foreground, 0.12)
                                font.pixelSize: 11
                                emptyText: qsTr("Not enough lessons yet")
                            }
                        }
                    }
                    ProfileLegend {
                        Layout.fillWidth: true
                        items: [
                            { color: theme.colors.green, text: qsTr("hit count") },
                            { color: theme.colors.red, text: qsTr("miss count") },
                            { color: theme.colors.yellow, text: qsTr("miss/hit ratio (relative miss frequency)") }
                        ]
                    }
                }


                ProfileSection {
                    objectName: "heatmapSection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Key frequency heatmap")
                    description: qsTr("This chart shows relative key frequencies as a heatmap.")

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
                        heatmapColor: Qt.alpha(theme.colors.green, 0.8)
                        missColor: Qt.alpha(theme.colors.red, 0.8)
                        font.pixelSize: 12
                        frameColor: "transparent"
                        keyColor: theme.colors.selection
                        keyTextColor: theme.foreground
                        deadTextColor: theme.colors.red
                        ligatureTextColor: theme.colors.blue
                    }
                    ProfileLegend {
                        Layout.alignment: Qt.AlignHCenter
                        items: [
                            { color: theme.colors.green, text: qsTr("hit count") },
                            { color: theme.colors.red, text: qsTr("miss count") }
                        ]
                    }
                }

                ProfileSection {
                    objectName: "calendarSection"
                    Layout.fillWidth: true
                    explain: root.explain
                    title: qsTr("Practice calendar")
                    description: qsTr("This calendar shows the dates of active learning over the last year.")

                    CalendarItem {
                        id: calendar
                        objectName: "calendar"
                        Layout.fillWidth: true
                        Layout.preferredHeight: implicitHeight
                        months: profile.calendar
                        weekdayNames: qsTr("M|T|W|T|F|S|S").split("|")
                        textColor: theme.foreground
                        mutedColor: root.muted
                        cellColor: Qt.alpha(theme.foreground, 0.05)
                        captionColor: theme.colors.selection
                        activeColor: theme.accent
                        activeTextColor: theme.accentForeground
                        font.pixelSize: 11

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
                    Row {
                        visible: profile.calendar.length > 0
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 6
                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Daily goal:")
                            color: root.muted
                            font.pixelSize: 12
                        }
                        Repeater {
                            model: [1, 0.75, 0.5, 0.25, 0]
                            delegate: Rectangle {
                                required property real modelData
                                width: 48
                                height: 20
                                radius: Math.min(2, theme.radius)
                                color: theme.colors.selection
                                Rectangle {
                                    anchors.fill: parent
                                    radius: parent.radius
                                    color: Qt.alpha(theme.accent, Math.max(0.15, parent.modelData))
                                }
                                Label {
                                    anchors.centerIn: parent
                                    text: root.percent(parent.modelData, 0)
                                    font.pixelSize: 11
                                    color: parent.modelData > 0.6 ? theme.accentForeground : theme.foreground
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
