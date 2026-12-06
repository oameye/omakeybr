import QtQuick
import QtQuick.Layouts

// One block of an article, with keybr's typography (keybr-themes
// typography.less): "h1", "h2" and "h3" headings at 2, 1.6 and 1.2 rem, and
// "p" paragraphs, justified at line height 1.5. Only the margin below is set,
// which is what the collapsing margins of the style sheet come to: a heading
// is followed by a larger neighbor margin of 1rem, except h3, whose 0.6rem
// is not collapsed against a paragraph.
Text {
    property string kind: "p"
    readonly property real u: win.rem

    Layout.fillWidth: true
    Layout.bottomMargin: (kind === "h3" ? 0.6 : 1) * u
    color: win.valueColor
    textFormat: Text.RichText
    wrapMode: Text.WordWrap
    // Fixed, because a proportional line height multiplies Qt's taller font
    // line box instead of the font size as CSS does.
    lineHeightMode: Text.FixedHeight
    lineHeight: Math.round(1.5 * font.pixelSize)
    linkColor: theme.accent
    font.pixelSize: Math.round((kind === "h1" ? 2 : kind === "h2" ? 1.6 : kind === "h3" ? 1.2 : 1) * u)
    horizontalAlignment: kind === "p" ? Text.AlignJustify : Text.AlignLeft
    onLinkActivated: link => Qt.openUrlExternally(link)
}
