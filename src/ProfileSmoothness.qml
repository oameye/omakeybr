import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// keybr's SmoothnessRange: how much of the noise a line chart averages away,
// as a 16rem Range in keybr's style (a hairline track and a round thumb).
RowLayout {
    id: root
    property real value: 0.5
    signal moved(real value)
    spacing: win.rem

    Item { Layout.fillWidth: true }
    Label {
        text: qsTr("Smoothness:")
        color: theme.foreground
        font.pixelSize: win.rem
    }
    Slider {
        id: slider
        // Page keys and arrows scroll the profile, so the slider takes the pointer only.
        focusPolicy: Qt.NoFocus
        Layout.preferredWidth: 16 * win.rem
        Layout.preferredHeight: 2.4 * win.rem
        padding: 0
        from: 0
        to: 1
        stepSize: 0.1
        snapMode: Slider.SnapAlways
        value: root.value
        onMoved: root.moved(value)
        ToolTip.visible: hovered
        ToolTip.delay: 400
        ToolTip.text: qsTr("Eliminate noise to see the long-term trend.")
        background: Item {
            Rectangle {
                y: (parent.height - height) / 2
                width: parent.width
                height: 1
                color: theme.accent
            }
        }
        handle: Rectangle {
            x: slider.visualPosition * (slider.availableWidth - width)
            y: (slider.height - height) / 2
            width: 1.8 * win.rem
            height: width
            radius: width / 2
            color: slider.pressed ? win.lighten(theme.accent, 0.1) : theme.accent
        }
    }
    Item { Layout.fillWidth: true }
}
