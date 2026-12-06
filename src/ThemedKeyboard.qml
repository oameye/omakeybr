import QtQuick
import Omakeybr

// The virtual keyboard in the theme's colors, as the settings preview and
// the pages draw it. The width decides the size; the height follows.
KeyboardView {
    height: implicitHeight
    zoneColors: [theme.colors.magenta, theme.colors.blue, theme.colors.green, theme.colors.yellow, theme.colors.orange, theme.colors.cyan].map(c => Qt.alpha(c, 0.22))
    font.pixelSize: 12
    frameColor: "transparent"
    keyColor: theme.colors.selection
    keyTextColor: theme.foreground
    deadTextColor: theme.colors.red
    ligatureTextColor: theme.colors.blue
    accentColor: theme.accent
    accentTextColor: theme.accentForeground
    depressedColor: Qt.alpha(theme.foreground, 0.5)
    depressedTextColor: theme.background
}
