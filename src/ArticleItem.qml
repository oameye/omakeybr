import QtQuick
import QtQuick.Layouts

// A list item of an article: its marker, then text indented 2rem as keybr's
// `ul` and `ol` do. `marker` is a bullet or "1.".
RowLayout {
    property string marker: "•"
    property alias text: body.text
    readonly property real u: 1.2 * win.rem

    Layout.fillWidth: true
    Layout.leftMargin: 0
    spacing: 0
    Item { Layout.preferredWidth: 2 * u }
    Text {
        Layout.alignment: Qt.AlignTop
        Layout.preferredWidth: 1.2 * u
        text: parent.marker
        color: win.valueColor
        font.pixelSize: Math.round(u)
        lineHeightMode: Text.FixedHeight
        lineHeight: Math.round(1.5 * u)
    }
    Text {
        id: body
        Layout.fillWidth: true
        color: win.valueColor
        textFormat: Text.RichText
        wrapMode: Text.WordWrap
        lineHeightMode: Text.FixedHeight
        lineHeight: Math.round(1.5 * u)
        font.pixelSize: Math.round(u)
    }
}
