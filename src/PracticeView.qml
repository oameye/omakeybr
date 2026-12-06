import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Omakeybr

// The practice screen: the letters the lesson has unlocked, how the last
// lesson went, and the text to type.
FocusScope {
    id: root
    focus: true

    property bool typingEnabled: true

    readonly property real wpmFactor: 0.2 // keybr measures in characters per minute.

    function speedText(cpm) { return Math.round(cpm * wpmFactor).toLocaleString(Qt.locale(), 'f', 0) }
    function signed(value, text) { return (value > 0 ? "+" : value < 0 ? "−" : "±") + text }

    Keys.onPressed: event => {
        if (root.typingEnabled)
            event.accepted = backend.keyPressed(event.key, event.text, event.modifiers)
    }
    Keys.onReleased: event => backend.keyReleased(event.key)

    Component.onCompleted: forceActiveFocus()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 32
        spacing: 24

        // Letters, in the order the lesson unlocks them.
        Flow {
            id: keyStrip
            objectName: "keyStrip"
            Layout.fillWidth: true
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
                             : keyBox.modelData.included ? theme.foreground : Qt.alpha(theme.foreground, 0.55)
                    }
                }
            }
        }

        // How the last lesson went, against the average before it.
        RowLayout {
            objectName: "indicators"
            Layout.fillWidth: true
            spacing: 40

            Metric {
                title: qsTr("Speed")
                value: backend.resultCount > 0 ? qsTr("%1 wpm").arg(root.speedText(backend.lastSpeed)) : "—"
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
                value: backend.resultCount > 0 ? qsTr("%1 wpm").arg(root.speedText(backend.topSpeed)) : "—"
            }
            Metric {
                title: qsTr("Lessons")
                value: backend.resultCount.toLocaleString(Qt.locale(), 'f', 0)
            }
            Item { Layout.fillWidth: true }
            Metric {
                title: qsTr("Letters")
                value: qsTr("%1 of %2").arg(backend.includedCount).arg(backend.letterCount)
            }
            Metric {
                title: qsTr("Current letter")
                value: backend.focusedLetter !== ""
                    ? qsTr("%1 at %2%").arg(backend.focusedLetter).arg(Math.round(backend.focusedConfidence * 100))
                    : qsTr("All at target")
                detail: qsTr("target %1 wpm").arg(root.speedText(backend.targetSpeed))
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
                anchors.verticalCenterOffset: -parent.height * 0.1
                width: Math.min(parent.width, 960)
                height: implicitHeight
                chars: backend.chars
                font.family: "monospace"
                font.pixelSize: 26
                textColor: theme.foreground
                hitColor: Qt.alpha(theme.foreground, 0.35)
                missColor: theme.colors.red
                caretColor: theme.accent
                caretTextColor: theme.accentForeground
                whitespaceColor: Qt.alpha(theme.foreground, 0.25)
            }

            Label {
                anchors.top: board.bottom
                anchors.topMargin: 24
                anchors.horizontalCenter: parent.horizontalCenter
                visible: backend.error !== ""
                text: backend.error
                color: theme.colors.red
            }

            Label {
                id: toast
                objectName: "toast"
                anchors.bottom: board.top
                anchors.bottomMargin: 32
                anchors.horizontalCenter: parent.horizontalCenter
                opacity: 0
                color: theme.accent
                font.pixelSize: 18
                Behavior on opacity { NumberAnimation { duration: 250 } }
                Timer { id: toastTimer; interval: 3000; onTriggered: toast.opacity = 0 }
                Connections {
                    target: backend
                    function onNewLetter(label) {
                        toast.text = qsTr("New letter: %1").arg(label)
                        toast.opacity = 1
                        toastTimer.restart()
                    }
                }
            }
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            color: Qt.alpha(theme.foreground, 0.55)
            text: qsTr("Ctrl+R start over · Ctrl+N new text · F1 shortcuts")
        }
    }
}
