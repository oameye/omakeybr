import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// keybr's SmoothnessRange: how much of the noise a line chart averages away.
RowLayout {
    id: root
    property real value: 0.5
    signal moved(real value)
    spacing: 12

    Item { Layout.fillWidth: true }
    Label {
        text: qsTr("Smoothness:")
        color: Qt.alpha(theme.foreground, 0.55)
        font.pixelSize: 12
    }
    Slider {
        // Page keys and arrows scroll the profile, so the slider takes the pointer only.
        focusPolicy: Qt.NoFocus
        Layout.preferredWidth: 180
        from: 0
        to: 1
        stepSize: 0.1
        snapMode: Slider.SnapAlways
        value: root.value
        onMoved: root.moved(value)
        ToolTip.visible: hovered
        ToolTip.delay: 400
        ToolTip.text: qsTr("Eliminate noise to see the long-term trend.")
    }
    Item { Layout.fillWidth: true }
}
