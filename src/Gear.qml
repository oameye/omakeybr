import QtQuick

// A cog: eight teeth around a ring, drawn rather than taken from a font,
// where the gear glyphs fall back to emoji or a sun.
Canvas {
    id: gear
    property real size: 16
    property color color: "black"
    width: size
    height: size
    onColorChanged: requestPaint()
    onSizeChanged: requestPaint()
    onPaint: {
        const c = getContext("2d")
        c.reset()
        const r = width / 2, outer = r, inner = r * 0.72, hole = r * 0.3
        c.translate(r, r)
        c.beginPath()
        for (let i = 0; i < 8; ++i) {
            const a = i * Math.PI / 4
            const w = Math.PI / 14
            c.lineTo(Math.cos(a - w * 1.6) * inner, Math.sin(a - w * 1.6) * inner)
            c.lineTo(Math.cos(a - w) * outer, Math.sin(a - w) * outer)
            c.lineTo(Math.cos(a + w) * outer, Math.sin(a + w) * outer)
            c.lineTo(Math.cos(a + w * 1.6) * inner, Math.sin(a + w * 1.6) * inner)
        }
        c.closePath()
        c.moveTo(hole, 0)
        c.arc(0, 0, hole, 0, 2 * Math.PI, true)
        c.fillStyle = gear.color
        c.fillRule = Qt.OddEvenFill
        c.fill()
    }
}
