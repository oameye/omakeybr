import QtQuick

// The practice page's small control icons, keybr's help circle, undo, redo,
// aspect ratio and cog, drawn rather than taken from a font, whose arrows and
// boxes differ from one font to the next.
Canvas {
    id: icon
    property string kind: "help"
    property real size: 16
    property color color: "black"
    width: size
    height: size
    onColorChanged: requestPaint()
    onSizeChanged: requestPaint()
    onKindChanged: requestPaint()
    onPaint: {
        const c = getContext("2d")
        c.reset()
        const s = width
        c.strokeStyle = icon.color
        c.fillStyle = icon.color
        c.lineWidth = Math.max(1, s / 12)
        c.lineCap = "round"
        c.lineJoin = "round"
        if (kind === "help") {
            c.beginPath()
            c.arc(s / 2, s / 2, s * 0.42, 0, 2 * Math.PI)
            c.stroke()
            // The question mark: a hook, a stem and a dot.
            c.beginPath()
            c.arc(s / 2, s * 0.4, s * 0.13, Math.PI * 1.05, Math.PI * 2.35)
            c.lineTo(s / 2, s * 0.6)
            c.stroke()
            c.beginPath()
            c.arc(s / 2, s * 0.73, c.lineWidth * 0.75, 0, 2 * Math.PI)
            c.fill()
        } else if (kind === "undo" || kind === "redo") {
            if (kind === "redo") {
                c.translate(s, 0)
                c.scale(-1, 1)
            }
            // An arc over the top, from the bottom right back to an arrow
            // head at the bottom left, in a 24 unit box.
            const u = s / 24
            c.lineWidth = 2.5 * u
            c.lineCap = "butt"
            c.beginPath()
            c.arc(12.5 * u, 19 * u, 8.6 * u, Math.PI * 1.23, Math.PI * 1.9)
            c.stroke()
            c.beginPath()
            c.moveTo(2 * u, 7 * u)
            c.lineTo(2 * u, 16 * u)
            c.lineTo(11 * u, 16 * u)
            c.closePath()
            c.fill()
        } else if (kind === "skipNext" || kind === "skipPrevious") {
            if (kind === "skipPrevious") {
                c.translate(s, 0)
                c.scale(-1, 1)
            }
            // A triangle pointing at a bar, in a 24 unit box.
            const u = s / 24
            c.beginPath()
            c.moveTo(6 * u, 18 * u)
            c.lineTo(14.5 * u, 12 * u)
            c.lineTo(6 * u, 6 * u)
            c.closePath()
            c.fill()
            c.fillRect(16 * u, 6 * u, 2 * u, 12 * u)
        } else if (kind === "font") {
            // A large A and a small slanted one beside it, each two legs and
            // a crossbar, in a 24 unit box.
            const u = s / 24
            c.lineCap = "butt"
            c.lineJoin = "miter"
            c.lineWidth = 2.5 * u
            c.beginPath()
            c.moveTo(2 * u, 20 * u)
            c.lineTo(7.5 * u, 4 * u)
            c.lineTo(13 * u, 20 * u)
            c.moveTo(4.3 * u, 14 * u)
            c.lineTo(10.7 * u, 14 * u)
            c.stroke()
            c.lineWidth = 1.6 * u
            c.beginPath()
            c.moveTo(13.5 * u, 21 * u)
            c.lineTo(19.5 * u, 10 * u)
            c.lineTo(21 * u, 21 * u)
            c.moveTo(16 * u, 17 * u)
            c.lineTo(20.5 * u, 17 * u)
            c.stroke()
        } else if (kind === "fullscreen" || kind === "exitFullscreen") {
            // Four arrows along the diagonals, out to the corners, or in from
            // them to the middle, in a 24 unit box.
            const u = s / 24
            c.lineWidth = 2 * u
            c.lineCap = "butt"
            for (const [dx, dy] of [[-1, -1], [1, -1], [-1, 1], [1, 1]]) {
                // The head's tip, and the end of the shaft at the other side.
                const tip = kind === "fullscreen" ? 9 : 2.5
                const tail = kind === "fullscreen" ? 2.5 : 9
                const tx = 12 + dx * tip, ty = 12 + dy * tip
                c.beginPath()
                c.moveTo((12 + dx * tail) * u, (12 + dy * tail) * u)
                c.lineTo((tx - dx * (kind === "fullscreen" ? 2 : -2)) * u, (ty - dy * (kind === "fullscreen" ? 2 : -2)) * u)
                c.stroke()
                // The head: a right triangle whose square corner is the tip.
                const back = kind === "fullscreen" ? -5 : 5
                c.beginPath()
                c.moveTo(tx * u, ty * u)
                c.lineTo((tx + dx * back) * u, ty * u)
                c.lineTo(tx * u, (ty + dy * back) * u)
                c.closePath()
                c.fill()
            }
        } else if (kind === "aspect") {
            // A frame with corner marks inside, top left and bottom right.
            const m = s * 0.12, h = s * 0.62
            c.strokeRect(m, (s - h) / 2, s - 2 * m, h)
            const t = (s - h) / 2 + s * 0.12, l = m + s * 0.12
            c.beginPath()
            c.moveTo(l, t + s * 0.14)
            c.lineTo(l, t)
            c.lineTo(l + s * 0.18, t)
            const b = (s + h) / 2 - s * 0.12, r = s - m - s * 0.12
            c.moveTo(r, b - s * 0.14)
            c.lineTo(r, b)
            c.lineTo(r - s * 0.18, b)
            c.stroke()
        }
    }
}
