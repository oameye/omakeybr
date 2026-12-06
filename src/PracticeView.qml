import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import Omakeybr

// The practice screen: the letters the lesson has unlocked, how the last
// lesson went, the text to type, and the keyboard.
FocusScope {
    id: root
    focus: true

    property bool typingEnabled: true
    signal helpRequested()
    // Characters per minute to the chosen unit, and the unit's name.
    property real speedFactor: 0.2
    property string speedUnit: "wpm"

    readonly property var prefs: settings.values
    readonly property string view: prefs["prefs.practice.view"]

    function speedText(cpm) {
        const v = cpm * speedFactor
        return v.toLocaleString(Qt.locale(), 'f', v < 10 ? 1 : 0)
    }
    function speedWithUnit(cpm) { return qsTr("%1 %2").arg(speedText(cpm)).arg(speedUnit) }
    function signed(value, text) { return (value > 0 ? "+" : value < 0 ? "−" : "±") + text }
    function percent(v) { return Math.round(v * 100).toLocaleString(Qt.locale(), 'f', 0) + "%" }
    function notice(text) {
        toast.text = text
        toast.opacity = 1
        toastTimer.restart()
    }

    Keys.onPressed: event => {
        if (root.typingEnabled)
            event.accepted = backend.keyPressed(event.key, event.text, event.modifiers, event.nativeScanCode, event.isAutoRepeat)
    }
    Keys.onReleased: event => backend.keyReleased(event.key, event.nativeScanCode, event.isAutoRepeat)
    onActiveFocusChanged: if (!activeFocus) backend.releaseAllKeys()

    Component.onCompleted: forceActiveFocus()

    Connections {
        target: backend
        function onNewLetter(label) { root.notice(qsTr("New letter: %1").arg(label)) }
        function onTopSpeed(speed, previous) { root.notice(qsTr("New top speed: %1").arg(root.speedWithUnit(speed))) }
        function onTopScore(score, previous) { root.notice(qsTr("New top score: %1").arg(Math.round(score).toLocaleString(Qt.locale(), 'f', 0))) }
        function onDailyGoalReached() { root.notice(qsTr("Daily goal reached")) }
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

    readonly property real rem: win.rem
    readonly property real smallText: Math.round(1.2 * rem)
    readonly property var focusedKey: {
        const keys = backend.lessonKeys
        for (let i = 0; i < keys.length; ++i)
            if (keys[i].focused)
                return keys[i]
        return null
    }

    // keybr's key box (keybr-lesson-ui Key.tsx): a 1.5rem square tinted by
    // confidence, crossed out while the key is locked.
    component KeyBox: Rectangle {
        id: box
        property var key
        property bool current: false
        readonly property bool calibrated: key.included && key.confidence >= 0

        width: Math.round(1.5 * root.rem)
        height: width
        color: calibrated ? win.mix(theme.colors.red || "#cc0000", theme.colors.green || "#60d788", Math.max(0, Math.min(1, key.confidence)))
             : key.included && !current ? "transparent" : win.separatorColor
        border.width: current ? Math.max(2, Math.round(root.rem * 0.2)) : key.focused || key.forced ? 1 : 0
        border.color: current || key.focused ? win.valueColor : win.nameColor
        z: current ? 1 : 0
        clip: true

        Rectangle {
            visible: !box.key.included
            anchors.centerIn: parent
            width: parent.width * 1.42
            height: 1
            rotation: -45
            color: win.nameColor
        }
        Text {
            anchors.centerIn: parent
            text: box.key.label
            font.family: win.monoFamily
            font.pixelSize: root.smallText
            font.underline: box.key.forced && box.key.included
            color: box.calibrated ? theme.background : win.nameColor
        }
    }

    // One indicator row: a right-aligned name column and the value.
    component Row2: Row {
        id: row
        property string name
        default property alias content: valueRow.data
        spacing: root.rem
        Text {
            width: 10 * root.rem - root.rem
            horizontalAlignment: Text.AlignRight
            text: qsTr("%1:").arg(row.name)
            color: win.nameColor
            font.pixelSize: root.smallText
            elide: Text.ElideRight
        }
        Row {
            id: valueRow
            spacing: root.rem
        }
    }

    component Fig: Row {
        id: fig
        property string name
        property string value
        property string delta
        property int trend: 0
        spacing: 0.4 * root.rem
        Text { text: qsTr("%1:").arg(fig.name); color: win.nameColor; font.pixelSize: root.smallText }
        Text { text: fig.value; color: win.valueColor; font.family: win.monoFamily; font.pixelSize: root.smallText - 1 }
        Text {
            visible: fig.delta !== ""
            text: "(" + fig.delta + ")"
            font.family: win.monoFamily
            font.pixelSize: root.smallText - 1
            color: fig.trend > 0 ? win.moreColor : fig.trend < 0 ? win.lessColor : win.valueColor
        }
    }

    Item {
        id: column
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: root.rem
        width: Math.min(70 * root.rem, parent.width - 2 * root.rem)
        height: parent.height - root.rem

        // keybr's small controls, top right.
        Row {
            id: controls
            objectName: "controls"
            anchors.right: parent.right
            z: 2
            spacing: 0.5 * root.rem
            Repeater {
                model: [
                    { glyph: "?", tip: qsTr("Shortcuts"), act: 0 },
                    { glyph: "↺", tip: qsTr("Start over"), act: 1 },
                    { glyph: "↻", tip: qsTr("Skip to a new text"), act: 2 },
                    { glyph: "\u26ED", tip: qsTr("Settings"), act: 3 }
                ]
                delegate: Text {
                    id: ctl
                    required property var modelData
                    width: Math.round(1.6 * root.rem)
                    height: width
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: modelData.glyph
                    font.pixelSize: Math.round(1.6 * root.rem)
                    color: ctlHover.hovered ? win.valueColor : win.nameColor
                    ToolTip.visible: ctlHover.hovered
                    ToolTip.delay: 400
                    ToolTip.text: modelData.tip
                    HoverHandler { id: ctlHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        onTapped: {
                            switch (ctl.modelData.act) {
                            case 0: root.helpRequested(); break
                            case 1: backend.resetLesson(); break
                            case 2: backend.skipLesson(); break
                            default: win.showView(3)
                            }
                        }
                    }
                }
            }
        }

        Column {
            id: indicators
            objectName: "indicators"
            visible: root.view !== "bare"
            spacing: 0.4 * root.rem
            anchors.top: parent.top
            anchors.topMargin: root.rem
            width: parent.width

            Row2 {
                name: qsTr("Metrics")
                Row {
                    spacing: 1.5 * root.rem
                    Fig {
                        name: qsTr("Speed")
                        value: (backend.resultCount > 0 ? root.speedText(backend.lastSpeed) : "0.0") + root.speedUnit
                        delta: backend.resultCount > 1 ? "" + root.signed(backend.speedDelta, root.speedText(Math.abs(backend.speedDelta))) : root.speedText(0) + root.speedUnit
                        trend: backend.resultCount > 1 ? Math.sign(backend.speedDelta) : 0
                    }
                    Fig {
                        name: qsTr("Accuracy")
                        value: backend.resultCount > 0 ? (backend.lastAccuracy * 100).toLocaleString(Qt.locale(), 'f', 1) + "%" : "0%"
                        delta: backend.resultCount > 1 ? root.signed(backend.accuracyDelta, (Math.abs(backend.accuracyDelta) * 100).toLocaleString(Qt.locale(), 'f', 1) + "%") : "0%"
                        trend: backend.resultCount > 1 ? Math.sign(backend.accuracyDelta) : 0
                    }
                    Fig {
                        name: qsTr("Score")
                        value: backend.resultCount > 0 ? Math.round(backend.lastScore).toLocaleString(Qt.locale(), 'f', 0) : "0"
                        delta: backend.resultCount > 1 ? root.signed(backend.scoreDelta, Math.round(Math.abs(backend.scoreDelta)).toLocaleString(Qt.locale(), 'f', 0)) : "0"
                        trend: backend.resultCount > 1 ? Math.sign(backend.scoreDelta) : 0
                    }
                }
            }

            Row2 {
                name: qsTr("All keys")
                visible: backend.letterCount > 0
                Row {
                    id: keyStrip
                    objectName: "keyStrip"
                    spacing: 1
                    Repeater {
                        model: backend.lessonKeys
                        delegate: KeyBox {
                            required property var modelData
                            key: modelData
                            ToolTip.visible: tipHover.hovered
                            ToolTip.delay: 400
                            ToolTip.text: modelData.bestSpeed > 0
                                ? qsTr("%1: best %2, now %3").arg(modelData.label).arg(root.speedWithUnit(modelData.bestSpeed)).arg(root.speedWithUnit(modelData.speed))
                                : qsTr("%1: not yet measured").arg(modelData.label)
                            HoverHandler { id: tipHover }
                        }
                    }
                }
            }

            Row2 {
                name: qsTr("Current key")
                visible: backend.letterCount > 0
                Row {
                    spacing: 0.5 * root.rem
                    KeyBox {
                        visible: root.focusedKey !== null
                        key: root.focusedKey || ({ label: "", included: true, focused: false, forced: false, confidence: -1 })
                        current: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        color: win.valueColor
                        font.pixelSize: root.smallText
                        text: {
                            const k = root.focusedKey
                            if (!k)
                                return qsTr("All keys are unlocked.")
                            if (k.speed > 0 && k.bestSpeed > 0 && k.confidence >= 0)
                                return qsTr("Last speed: %1 (%2)  Top speed: %3 (%4)")
                                    .arg(root.speedWithUnit(k.speed)).arg(root.percent(k.confidence))
                                    .arg(root.speedWithUnit(k.bestSpeed)).arg(root.percent(k.bestConfidence))
                            return qsTr("Not calibrated, need more samples.")
                        }
                    }
                }
            }

            Row2 {
                name: qsTr("Accuracy")
                Text {
                    color: win.valueColor
                    font.pixelSize: root.smallText
                    text: backend.lastAccuracy >= 1 && backend.resultCount > 0
                        ? qsTr("Last lesson without a mistake.") : qsTr("No accuracy streaks.")
                }
            }

            Row2 {
                name: qsTr("Daily goal")
                visible: backend.dailyGoal > 0
                Row {
                    spacing: root.rem
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("%1/%2 minutes").arg(root.percent(backend.dailyGoalProgress)).arg(Math.round(backend.dailyGoal))
                        color: win.valueColor
                        font.family: win.monoFamily
                        font.pixelSize: root.smallText - 1
                    }
                    Item {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 32 * root.rem
                        height: 8
                        Rectangle {
                            width: parent.width * Math.min(1, Math.max(0, backend.dailyGoalProgress))
                            height: parent.height
                            color: win.mix(win.nameColor, theme.background, 0.2)
                        }
                        Rectangle {
                            anchors.fill: parent
                            color: "transparent"
                            border.width: 1
                            border.color: win.separatorColor
                        }
                    }
                }
            }
        }

        // The text, 3rem below the indicators.
        TextBoard {
            id: board
            objectName: "board"
            anchors.top: indicators.visible ? indicators.bottom : parent.top
            anchors.topMargin: indicators.visible ? 3 * root.rem : 10 * root.rem
            width: parent.width
            height: implicitHeight
            chars: backend.chars
            font.family: win.monoFamily
            font.pixelSize: Math.round(2 * root.rem)
            lineHeight: 1.2
            textColor: win.valueColor
            hitColor: win.hitColor
            missColor: win.errorColor
            caretColor: win.valueColor
            caretTextColor: theme.background
            whitespaceColor: win.specialColor
            caretShape: ["block", "box", "line", "underline"].indexOf(root.prefs["textDisplay.caretShapeStyle"]) + 1
            whitespaceStyle: ["space", "bar", "bullet"].indexOf(root.prefs["textDisplay.whitespaceStyle"]) + 1
            smoothCaret: root.prefs["textDisplay.caretMovementStyle"] === "smooth"
        }

        Text {
            id: toast
            objectName: "toast"
            anchors.top: board.bottom
            anchors.topMargin: root.rem
            anchors.horizontalCenter: parent.horizontalCenter
            opacity: 0
            color: win.valueColor
            font.pixelSize: root.smallText
            Behavior on opacity { NumberAnimation { duration: 250 } }
            Timer { id: toastTimer; interval: 3000; onTriggered: toast.opacity = 0 }
        }

        Text {
            anchors.top: board.bottom
            anchors.topMargin: 3 * root.rem
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            visible: backend.error !== ""
            text: backend.error
            color: win.errorColor
            font.pixelSize: root.smallText
        }

        KeyboardView {
            id: keyboard
            objectName: "keyboard"
            visible: root.view === "normal"
            anchors.top: board.bottom
            anchors.topMargin: 3 * root.rem
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(parent.width, 44 * root.rem)
            height: implicitHeight
            layoutId: backend.layoutId
            geometryId: backend.geometryId
            zonesId: backend.zonesId
            depressedKeys: backend.depressedKeys
            nextCodePoint: root.prefs["keyboard.pointers"] ? backend.nextCodePoint : 0
            showZones: root.prefs["keyboard.colors"]
            // keybr's zone palette, mixed into the background.
            zoneColors: [theme.colors.green, theme.colors.yellow, theme.colors.orange, theme.colors.cyan, theme.colors.magenta, theme.colors.red]
                .map(c => win.mix(theme.background, c || theme.accent, 0.4))
            font.pixelSize: Math.round(0.9 * root.rem)
            frameColor: win.surfaceColor
            keyColor: win.mix(theme.background, theme.foreground, 0.12)
            keyTextColor: theme.foreground
            deadTextColor: theme.colors.red
            ligatureTextColor: theme.colors.blue
            accentColor: win.mix(theme.background, theme.foreground, 0.75)
            accentTextColor: theme.background
            depressedColor: win.mix(theme.background, theme.foreground, 0.5)
            depressedTextColor: theme.background
        }
    }
}
