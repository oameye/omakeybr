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
        const parts = items.map(i => "<font color=\"" + i.color + "\">&#9632;</font> – " + i.text.replace(/&/g, "&amp;").replace(/</g, "&lt;"))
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
