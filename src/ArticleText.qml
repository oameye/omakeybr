import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One block of an article, with keybr's typography (keybr-themes
// typography.less): "h1", "h2" and "h3" headings at 2, 1.6 and 1.2 rem, and
// "p" paragraphs, justified at line height 1.5. Only the margin below is set,
// which is what the collapsing margins of the style sheet come to: a heading
// is followed by a larger neighbor margin of 1rem, except h3, whose 0.6rem
// is not collapsed against a paragraph.
Label {
    property string kind: "p"
    readonly property real u: win.rem

    // CSS puts half of a line's extra height above the text and Qt puts it
    // all below, so the half above becomes padding and leaves the margin
    // below. 1.362 is Open Sans's content height per em.
    readonly property real halfLeading: Math.max(0, Math.round((lineHeight - 1.362 * font.pixelSize) / 2))

    Layout.fillWidth: true
    // Qt gives the last line only the font's height rather than the line
    // height, so the difference is added back below.
    readonly property real lastLineShortfall: Math.max(0, lineHeight - Math.round(1.362 * font.pixelSize))
    Layout.bottomMargin: (kind === "h3" ? 0.6 : 1) * u - halfLeading + lastLineShortfall
    // An h1 sits 0.2rem higher in Chromium than the half leading puts it,
    // with what follows where it was.
    readonly property real h1Shift: kind === "h1" ? Math.round(0.2 * u) : 0
    topPadding: halfLeading - h1Shift
    // Chromium wraps a word that overflows its line by any fraction of a
    // pixel, where Qt's rounded advances let it fit, so a line keybr breaks
    // at a hair over the width breaks here too.
    rightPadding: 1
    color: win.valueColor
    textFormat: Text.RichText
    wrapMode: Text.WordWrap
    // Qt's proportional line height scales the font's own leading, which is
    // taller than CSS's, so the 1.5 is applied to the pixel size instead.
    lineHeightMode: Text.FixedHeight
    lineHeight: Math.round(1.5 * font.pixelSize)
    linkColor: theme.accent
    font.pixelSize: Math.round((kind === "h1" ? 2 : kind === "h2" ? 1.6 : kind === "h3" ? 1.2 : 1) * u)
    horizontalAlignment: kind === "p" ? Text.AlignJustify : Text.AlignLeft
    onLinkActivated: link => Qt.openUrlExternally(link)
}
