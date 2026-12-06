import QtQuick
import Omakeybr

// The virtual keyboard in the theme's colors, as the settings preview and
// the pages draw it. The width decides the size; the height follows.
KeyboardView {
    height: implicitHeight
    zoneColors: win.zoneColors
    font.pixelSize: 12
    frameColor: win.darken(theme.background, 0.05)
    keyColor: theme.background
    keyTextColor: theme.foreground
    deadTextColor: theme.colors.red || "#cc0000"
    ligatureTextColor: theme.colors.blue || "#6666ff"
    depressedColor: theme.foreground
    depressedTextColor: theme.background
}
