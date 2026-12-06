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
    // keybr's speed units (keybr-result/lib/speedunit.ts), from characters per minute.
    readonly property string speedUnit: settings.values["ui.speedUnit"]
    readonly property real speedFactor: ({ "wpm": 0.2, "wps": 1 / 300, "cpm": 1, "cps": 1 / 60 })[speedUnit]
    readonly property string speedUnitLabel: ({ "wpm": qsTr("wpm"), "wps": qsTr("wps"), "cpm": qsTr("cpm"), "cps": qsTr("cps") })[speedUnit]
    property int currentView: 0

    function showView(index) {
        currentView = index
        views.children[index].forceActiveFocus()
    }

    // Bare keys are typing, so every action sits on Ctrl or a function key.
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "Ctrl+R"; enabled: win.currentView === 0; onActivated: backend.resetLesson() }
    Shortcut { sequence: "Ctrl+N"; enabled: win.currentView === 0; onActivated: backend.skipLesson() }
    Shortcut { sequence: "Ctrl+R"; enabled: win.currentView === 1; onActivated: typingTest.restart() }
    Shortcut { sequence: "Ctrl+N"; enabled: win.currentView === 1; onActivated: typingTest.newTest() }
    Shortcut { sequence: "Ctrl+1"; onActivated: win.showView(0) }
    Shortcut { sequence: "Ctrl+2"; onActivated: win.showView(1) }
    Shortcut { sequence: "Ctrl+3"; onActivated: win.showView(2) }
    Shortcut { sequence: "Ctrl+4"; onActivated: win.showView(3) }
    Shortcut { sequence: "Ctrl+,"; onActivated: win.showView(3) }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // The views, keybr's pages.
            RowLayout {
                objectName: "tabs"
                Layout.fillWidth: true
                Layout.leftMargin: 24
                Layout.rightMargin: 24
                Layout.topMargin: 12
                spacing: 4

                Repeater {
                    model: [qsTr("Practice"), qsTr("Typing test"), qsTr("Profile"), qsTr("Settings")]
                    delegate: ItemDelegate {
                        id: tab
                        required property string modelData
                        required property int index
                        focusPolicy: Qt.NoFocus
                        padding: 8
                        Material.roundedScale: theme.radius
                        onClicked: win.showView(index)
                        contentItem: Label {
                            text: tab.modelData
                            font.pixelSize: 14
                            font.bold: win.currentView === tab.index
                            color: win.currentView === tab.index ? theme.foreground : Qt.alpha(theme.foreground, 0.55)
                        }
                        Rectangle {
                            anchors.bottom: parent.bottom
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: parent.width - 12
                            height: 2
                            color: theme.accent
                            visible: win.currentView === tab.index
                        }
                    }
                }
                Item { Layout.fillWidth: true }
            }

            StackLayout {
                id: views
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: win.currentView

                PracticeView {
                    id: practice
                    objectName: "practice"
                    typingEnabled: !help.opened && win.currentView === 0
                    speedFactor: win.speedFactor
                    speedUnit: win.speedUnitLabel
                }
                TypingTestView {
                    objectName: "typingTest"
                    typingEnabled: !help.opened && win.currentView === 1
                    speedFactor: win.speedFactor
                    speedUnit: win.speedUnitLabel
                }
                ProfileView {
                    objectName: "profile"
                    speedFactor: win.speedFactor
                    speedUnit: win.speedUnitLabel
                }
                SettingsView {
                    objectName: "settings"
                    speedFactor: win.speedFactor
                    speedUnit: win.speedUnitLabel
                }
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        onClosed: views.children[win.currentView].forceActiveFocus()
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
                    { keys: "Ctrl+1 … 4", action: qsTr("Practice, typing test, profile, settings") },
                    { keys: "Ctrl+R", action: qsTr("Start this text over") },
                    { keys: "Ctrl+N", action: qsTr("Skip to a new text") },
                    { keys: "Enter", action: qsTr("Start the next typing test, after a report") },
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
