import QtQuick
import QtQuick.Controls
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
    // Qt gives the last line only the font's height, so the rest of the line
    // height is added back below, as ArticleText does.
    Layout.bottomMargin: Math.max(0, Math.round(lineHeightRem * u) - Math.round(1.362 * u))
    spacing: 0
    readonly property bool disc: marker === "•"
    // keybr's `ul` and `ol` draw their markers outside the 2rem indent, so
    // the text starts at the indent and the marker hangs in it, a disc
    // centered on the first line or a number ending 0.5em before the text.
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
        Label {
            visible: !parent.parent.disc
            anchors.right: parent.right
            anchors.rightMargin: Math.round(0.25 * u)
            // On the body's first line, whose fixed height puts the extra
            // leading above the glyphs: a lone line of fixed height would get
            // only the font's height, so the number sets its own.
            height: parent.height
            verticalAlignment: Text.AlignBottom
            text: parent.parent.marker
            color: win.valueColor
            font.pixelSize: Math.round(u)
        }
    }
    Label {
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
