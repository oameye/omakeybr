import QtQuick
import QtQuick.Controls

// keybr's Figure.Legend: one centered line naming what each color of a chart
// stands for, after an optional `prefix`.
Label {
    id: root
    // [{ color, text }]
    property var items: []
    property string prefix
    readonly property string rich: {
        // keybr's Marker is a 1rem square; the square glyph is drawn larger
        // than the text around it to come out that size.
        const square = "<span style=\"font-size:" + Math.round(win.rem * 1.4) + "px\"><font color=\"%1\">&#9632;</font></span>"
        const parts = items.map(i => square.arg(i.color) + " – " + i.text.replace(/&/g, "&amp;").replace(/</g, "&lt;"))
        return prefix.replace(/&/g, "&amp;").replace(/</g, "&lt;") + " " + parts.join(", ") + "."
    }

    visible: items.length > 0
    horizontalAlignment: Text.AlignHCenter
    wrapMode: Text.WordWrap
    textFormat: Text.RichText
    text: rich
    font.pixelSize: win.rem * 0.9
    color: win.mix(theme.background, theme.foreground, 0.8)
}
