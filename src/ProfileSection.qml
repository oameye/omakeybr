import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One bordered panel of the profile, as keybr's boxes: a centered title, the
// content, and what it shows in small print below the title.
Rectangle {
    id: root
    property string title
    property string description
    // Explanation shown straight under the title (keybr's Figure.Description).
    property string lead
    // Whether the explanations are shown.
    property bool explain: true
    default property alias content: body.data

    // keybr's 1rem of padding, inside the 1px border.
    implicitHeight: column.implicitHeight + win.rem * 2 + 2
    color: "transparent"
    border.width: 1
    border.color: (theme.light ? win.darken(theme.background, 0.05) : win.lighten(theme.background, 0.05))

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: win.rem + 1
        spacing: 0

        Label {
            text: root.title
            Layout.bottomMargin: win.rem
            Layout.preferredHeight: win.rem * 1.5
            verticalAlignment: Text.AlignVCenter
            visible: text !== ""
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: win.rem
            color: win.valueColor
            elide: Text.ElideRight
        }
        Label {
            text: root.lead
            visible: root.explain && root.lead !== ""
            Layout.fillWidth: true
            Layout.bottomMargin: win.rem
            lineHeightMode: Text.FixedHeight
            lineHeight: Math.round(win.rem * 0.9 * 1.5)
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            font.pixelSize: win.rem * 0.9
            color: win.mix(theme.background, theme.foreground, 0.8)
        }
        ColumnLayout {
            id: body
            Layout.fillWidth: true
            spacing: win.rem
        }
        Label {
            text: root.description
            visible: root.explain && root.description !== ""
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            // keybr's Figure.Description: 0.9rem text in 1.5 lines, 1rem
            // below the content.
            Layout.topMargin: win.rem
            Layout.bottomMargin: win.rem * 0.3
            lineHeightMode: Text.FixedHeight
            lineHeight: Math.round(win.rem * 0.9 * 1.5)
            font.pixelSize: win.rem * 0.9
            color: win.mix(theme.background, theme.foreground, 0.8)
        }
    }
}
