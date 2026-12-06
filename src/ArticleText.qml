import QtQuick
import QtQuick.Layouts

// One block of an article, with keybr's typography (keybr-themes
// typography.less): "h1", "h2" and "h3" headings at 2, 1.6 and 1.2 rem, and
// "p" paragraphs, justified at line height 1.5. Only the margin below is set,
// which is what the collapsing margins of the style sheet come to.
Text {
    property string kind: "p"
    readonly property real u: 1.2 * win.rem

    Layout.fillWidth: true
    Layout.bottomMargin: (kind === "h2" ? 0.8 : kind === "h3" ? 0.6 : 1) * u
    color: win.valueColor
    textFormat: Text.RichText
    wrapMode: Text.WordWrap
    lineHeight: 1.5
    linkColor: theme.accent
    font.pixelSize: Math.round((kind === "h1" ? 2 : kind === "h2" ? 1.6 : kind === "h3" ? 1.2 : 1) * u)
    horizontalAlignment: kind === "p" ? Text.AlignJustify : Text.AlignLeft
    onLinkActivated: link => Qt.openUrlExternally(link)
}
