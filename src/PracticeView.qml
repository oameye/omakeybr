import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Omakeybr

// The practice screen: the letters the lesson has unlocked, how the last
// lesson went, the text to type, and the keyboard.
FocusScope {
    id: root
    focus: true

    property bool typingEnabled: true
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

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 32
        anchors.topMargin: 16
        spacing: 20

        // Letters, in the order the lesson unlocks them.
        Flow {
            id: keyStrip
            objectName: "keyStrip"
            Layout.fillWidth: true
            visible: root.view !== "bare" && backend.letterCount > 0
            spacing: 4

            Repeater {
                model: backend.lessonKeys
                delegate: Rectangle {
                    id: keyBox
                    required property var modelData
                    readonly property real confidence: Math.max(0, Math.min(1, modelData.bestConfidence))

                    width: 30
                    height: 34
                    radius: Math.min(4, theme.radius)
                    color: modelData.focused ? theme.accent
                         : modelData.included ? theme.colors.selection : "transparent"
                    border.width: modelData.included ? 0 : 1
                    border.color: theme.colors.selection

                    // How close the letter is to the target speed.
                    Rectangle {
                        visible: keyBox.modelData.included && !keyBox.modelData.focused && keyBox.modelData.bestConfidence >= 0
                        anchors.left: parent.left
                        anchors.bottom: parent.bottom
                        height: 3
                        width: parent.width * keyBox.confidence
                        color: theme.accent
                    }

                    Label {
                        anchors.centerIn: parent
                        text: keyBox.modelData.label
                        font.family: "monospace"
                        font.pixelSize: 16
                        font.bold: keyBox.modelData.focused
                        color: keyBox.modelData.focused ? theme.accentForeground
                             : keyBox.modelData.included ? theme.foreground : Qt.alpha(theme.foreground, 0.3)
                    }

                    ToolTip.visible: hover.hovered
                    ToolTip.delay: 400
                    ToolTip.text: modelData.bestSpeed > 0
                        ? qsTr("%1: best %2, now %3").arg(modelData.label).arg(root.speedWithUnit(modelData.bestSpeed)).arg(root.speedWithUnit(modelData.speed))
                        : qsTr("%1: not yet measured").arg(modelData.label)
                    HoverHandler { id: hover }
                }
            }
        }

        // How the last lesson went, against the average before it.
        RowLayout {
            objectName: "indicators"
            Layout.fillWidth: true
            visible: root.view !== "bare"
            spacing: 36

            Metric {
                title: qsTr("Speed")
                value: backend.resultCount > 0 ? root.speedWithUnit(backend.lastSpeed) : "—"
                detail: backend.resultCount > 1 ? root.signed(backend.speedDelta, root.speedText(Math.abs(backend.speedDelta))) : ""
                trend: Math.sign(backend.speedDelta)
            }
            Metric {
                title: qsTr("Accuracy")
                value: backend.resultCount > 0 ? (backend.lastAccuracy * 100).toLocaleString(Qt.locale(), 'f', 1) + "%" : "—"
                detail: backend.resultCount > 1 ? root.signed(backend.accuracyDelta, (Math.abs(backend.accuracyDelta) * 100).toLocaleString(Qt.locale(), 'f', 1) + "%") : ""
                trend: Math.sign(backend.accuracyDelta)
            }
            Metric {
                title: qsTr("Score")
                value: backend.resultCount > 0 ? Math.round(backend.lastScore).toLocaleString(Qt.locale(), 'f', 0) : "—"
                detail: backend.resultCount > 1 ? root.signed(backend.scoreDelta, Math.round(Math.abs(backend.scoreDelta)).toLocaleString(Qt.locale(), 'f', 0)) : ""
                trend: Math.sign(backend.scoreDelta)
            }
            Metric {
                title: qsTr("Top speed")
                value: backend.resultCount > 0 ? root.speedWithUnit(backend.topSpeed) : "—"
            }
            Metric {
                title: qsTr("Lessons")
                value: backend.resultCount.toLocaleString(Qt.locale(), 'f', 0)
            }
            ColumnLayout {
                visible: backend.dailyGoal > 0
                spacing: 4
                Label {
                    text: qsTr("Daily goal")
                    color: Qt.alpha(theme.foreground, 0.55)
                    font.pixelSize: 12
                }
                Label {
                    text: qsTr("%1%").arg(Math.round(Math.min(1, backend.dailyGoalProgress) * 100))
                    font.pixelSize: 20
                }
                Rectangle {
                    Layout.preferredWidth: 80
                    Layout.preferredHeight: 3
                    color: theme.colors.selection
                    Rectangle {
                        width: parent.width * Math.min(1, backend.dailyGoalProgress)
                        height: parent.height
                        color: theme.accent
                    }
                }
            }
            Item { Layout.fillWidth: true }
            Metric {
                visible: backend.guided
                title: qsTr("Letters")
                value: qsTr("%1 of %2").arg(backend.includedCount).arg(backend.letterCount)
            }
            Metric {
                visible: backend.guided
                title: qsTr("Current letter")
                value: backend.focusedLetter !== ""
                    ? qsTr("%1 at %2%").arg(backend.focusedLetter).arg(Math.round(backend.focusedConfidence * 100))
                    : qsTr("All at target")
                detail: backend.focusedRemainingLessons >= 0
                    ? qsTr("about %Ln lessons to go", "", Math.ceil(backend.focusedRemainingLessons))
                    : qsTr("target %1").arg(root.speedWithUnit(backend.targetSpeed))
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            TextBoard {
                id: board
                objectName: "board"
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(parent.width, 960)
                height: implicitHeight
                chars: backend.chars
                font.family: "monospace"
                // The lesson text grows with the desktop's text size.
                font.pixelSize: Math.round(26 * theme.textSize / 12)
                textColor: theme.foreground
                hitColor: Qt.alpha(theme.foreground, 0.35)
                missColor: theme.colors.red
                caretColor: theme.accent
                caretTextColor: theme.accentForeground
                whitespaceColor: Qt.alpha(theme.foreground, 0.25)
                caretShape: ["block", "box", "line", "underline"].indexOf(root.prefs["textDisplay.caretShapeStyle"]) + 1
                whitespaceStyle: ["space", "bar", "bullet"].indexOf(root.prefs["textDisplay.whitespaceStyle"]) + 1
                smoothCaret: root.prefs["textDisplay.caretMovementStyle"] === "smooth"
            }

            Label {
                anchors.top: board.bottom
                anchors.topMargin: 24
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(parent.width, 720)
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                visible: backend.error !== ""
                text: backend.error
                color: theme.colors.red
            }

            Label {
                id: toast
                objectName: "toast"
                anchors.bottom: board.top
                anchors.bottomMargin: 28
                anchors.horizontalCenter: parent.horizontalCenter
                opacity: 0
                color: theme.accent
                font.pixelSize: 18
                Behavior on opacity { NumberAnimation { duration: 250 } }
                Timer { id: toastTimer; interval: 3000; onTriggered: toast.opacity = 0 }
            }
        }

        KeyboardView {
            id: keyboard
            objectName: "keyboard"
            visible: root.view === "normal"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Math.min(parent.width, 820)
            Layout.preferredHeight: implicitHeight
            layoutId: backend.layoutId
            geometryId: backend.geometryId
            zonesId: backend.zonesId
            depressedKeys: backend.depressedKeys
            nextCodePoint: root.prefs["keyboard.pointers"] ? backend.nextCodePoint : 0
            showZones: root.prefs["keyboard.colors"]
            zoneColors: [theme.colors.magenta, theme.colors.blue, theme.colors.green, theme.colors.yellow, theme.colors.orange, theme.colors.cyan].map(c => Qt.alpha(c, 0.22))
            font.pixelSize: 12
            frameColor: "transparent"
            keyColor: theme.colors.selection
            keyTextColor: theme.foreground
            deadTextColor: theme.colors.red
            ligatureTextColor: theme.colors.blue
            accentColor: theme.accent
            accentTextColor: theme.accentForeground
            depressedColor: Qt.alpha(theme.foreground, 0.5)
            depressedTextColor: theme.background
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            visible: root.view !== "bare"
            color: Qt.alpha(theme.foreground, 0.55)
            text: qsTr("Ctrl+R start over · Ctrl+N new text · F1 shortcuts")
        }
    }
}
