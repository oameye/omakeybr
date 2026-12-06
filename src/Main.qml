import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1100
    height: 720
    minimumWidth: 720
    minimumHeight: 480
    visible: true
    title: "Omakeybr"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    // Bare keys are typing, so every action sits on Ctrl or a function key.
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "Ctrl+R"; onActivated: backend.resetLesson() }
    Shortcut { sequence: "Ctrl+N"; onActivated: backend.skipLesson() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        PracticeView {
            id: practice
            objectName: "practice"
            anchors.fill: parent
            typingEnabled: !help.opened
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        onClosed: practice.forceActiveFocus()
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                text: qsTr("Shortcuts")
                font.bold: true
                font.pixelSize: 18
                Layout.bottomMargin: 8
            }

            Repeater {
                model: [
                    { keys: "Ctrl+R", action: qsTr("Start this text over") },
                    { keys: "Ctrl+N", action: qsTr("Skip to a new text") },
                    { keys: "Ctrl+Backspace", action: qsTr("Delete the word") },
                    { keys: "F1", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Ctrl+Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 130
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }

            Label {
                Layout.topMargin: 12
                Layout.maximumWidth: 420
                wrapMode: Text.WordWrap
                color: Qt.alpha(theme.foreground, 0.55)
                text: qsTr("Omakeybr is an offline port of keybr.com, licensed under the GNU AGPL.")
            }
        }
    }
}
