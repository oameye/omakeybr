import QtQuick
import QtQuick.Layouts

// A list item of an article: its marker, then text indented 2rem as keybr's
// `ul` and `ol` do. `marker` is a bullet or "1.".
RowLayout {
    property string marker: "•"
    property alias text: body.text
    // Lines are 1.5rem, or taller where an inline value in another font
    // raises keybr's line box (the layouts page's monospace percentages).
    property real lineHeightRem: 1.5
    readonly property real u: win.rem

    Layout.fillWidth: true
    Layout.leftMargin: 0
    spacing: 0
    readonly property bool disc: marker === "•"
    // keybr's `ul` draws its disc outside the 2rem indent, so the text starts
    // at the indent and the disc hangs in it, centered on the first line.
    Item {
        Layout.preferredWidth: 2 * u
        Layout.alignment: Qt.AlignTop
        implicitHeight: Math.round(lineHeightRem * u)
        Rectangle {
            visible: parent.parent.disc
            width: Math.max(3, Math.round(0.36 * u))
            height: width
            radius: width / 2
            color: win.valueColor
            x: parent.width - 0.8 * u - width
            y: Math.round(parent.height * 0.56 - height / 2)
        }
    }
    Text {
        visible: !parent.disc
        Layout.alignment: Qt.AlignTop
        Layout.preferredWidth: 1.2 * u
        text: parent.marker
        color: win.valueColor
        font.pixelSize: Math.round(u)
        lineHeightMode: Text.FixedHeight
        lineHeight: Math.round(lineHeightRem * u)
    }
    Text {
        id: body
        Layout.fillWidth: true
        color: win.valueColor
        textFormat: Text.RichText
        wrapMode: Text.WordWrap
        lineHeightMode: Text.FixedHeight
        lineHeight: Math.round(lineHeightRem * u)
        font.pixelSize: Math.round(u)
    }
}
