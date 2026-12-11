import QtQuick
import QtQuick.Controls

// keybr's Figure.Legend: one centered line naming what each color of a chart
// stands for, after an optional `prefix`. keybr's Marker is a 1rem square
// set in the line, so the squares are drawn rather than taken from a glyph,
// whose size and baseline vary from one font to the next. A line too long
// for the width wraps, centered.
Item {
    id: root
    // [{ color, text }]
    property var items: []
    property string prefix
    readonly property color textColor: win.mix(theme.background, theme.foreground, 0.8)
    readonly property int textSize: Math.round(win.rem * 0.9)
    readonly property int lineHeight: Math.round(textSize * 1.5)
    // The pieces in reading order: words of the prefix, then for each item a
    // square with its text, so that a narrow window can break between them.
    readonly property var pieces: {
        const out = []
        for (const w of prefix.split(" ").filter(w => w !== ""))
            out.push({ text: w })
        items.forEach((item, i) => out.push({ color: item.color, text: "– " + item.text + (i === items.length - 1 ? "." : ",") }))
        return out
    }

    visible: items.length > 0
    implicitHeight: flow.implicitHeight

    Flow {
        id: flow
        // As wide as its pieces on one line, centered, or the full width.
        readonly property real lineWidth: {
            let w = 0
            for (let i = 0; i < repeater.count; ++i) {
                const piece = repeater.itemAt(i)
                if (piece)
                    w += piece.implicitWidth + (i > 0 ? spacing : 0)
            }
            return w
        }
        width: Math.min(root.width, Math.ceil(lineWidth))
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: Math.round(root.textSize * 0.28)
        Repeater {
            id: repeater
            model: root.pieces
            delegate: Row {
                required property var modelData
                spacing: Math.round(root.textSize * 0.28)
                height: root.lineHeight
                Rectangle {
                    visible: modelData.color !== undefined
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.round(win.rem)
                    height: width
                    color: modelData.color ?? "transparent"
                }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.text
                    color: root.textColor
                    font.pixelSize: root.textSize
                }
            }
        }
    }
}
