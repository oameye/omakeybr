import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: win
    width: 1100
    height: 720
    minimumWidth: 720
    minimumHeight: 480
    visible: true
    title: "Omakeybr"
    color: theme.background
    // keybr's interface font, from its font menu; the bundled files load in
    // AppContext.
    font.family: currentFont.family

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    // keybr's speed units (keybr-result/lib/speedunit.ts), from characters per minute.
    readonly property string speedUnit: settings.values["ui.speedUnit"]
    readonly property real speedFactor: ({ "wpm": 0.2, "wps": 1 / 300, "cpm": 1, "cps": 1 / 60 })[speedUnit]
    readonly property string speedUnitLabel: ({ "wpm": qsTr("wpm"), "wps": qsTr("wps"), "cpm": qsTr("cpm"), "cps": qsTr("cps") })[speedUnit]
    property int currentView: 0
    // The shortcuts popup and the help page list the same keys.
    readonly property var shortcuts: [
        { keys: "Ctrl+1 … 6", action: qsTr("Practice, typing test, profile, settings, help, layouts") },
        { keys: "Ctrl+R", action: qsTr("Start this text over") },
        { keys: "Ctrl+N", action: qsTr("Skip to a new text") },
        { keys: "Enter", action: qsTr("Start the next typing test, after a report") },
        { keys: "Ctrl+Backspace", action: qsTr("Delete the word") },
        { keys: "Ctrl+= / Ctrl+- / Ctrl+0", action: qsTr("Make everything bigger, smaller, or the default size") },
        { keys: "F1", action: qsTr("Show or hide the shortcuts") },
        { keys: "Ctrl+Q", action: qsTr("Quit") }
    ]

    function showView(index) {
        currentView = index
        views.children[index].forceActiveFocus()
    }

    // Bare keys are typing, so every action sits on Ctrl or a function key.
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }
    Shortcut { sequences: ["Ctrl+=", "Ctrl++"]; onActivated: win.zoomBy(0.1) }
    Shortcut { sequence: "Ctrl+-"; onActivated: win.zoomBy(-0.1) }
    Shortcut { sequence: "Ctrl+0"; onActivated: settings.set("ui.zoom", 1) }
    Shortcut { sequence: "Ctrl+R"; enabled: win.currentView === 0; onActivated: backend.resetLesson() }
    Shortcut { sequence: "Ctrl+N"; enabled: win.currentView === 0; onActivated: backend.skipLesson() }
    Shortcut { sequence: "Ctrl+R"; enabled: win.currentView === 1; onActivated: typingTest.restart() }
    Shortcut { sequence: "Ctrl+N"; enabled: win.currentView === 1; onActivated: typingTest.newTest() }
    Shortcut { sequence: "Ctrl+1"; onActivated: win.showView(0) }
    Shortcut { sequence: "Ctrl+2"; onActivated: win.showView(1) }
    Shortcut { sequence: "Ctrl+3"; onActivated: win.showView(2) }
    Shortcut { sequence: "Ctrl+4"; onActivated: win.showView(3) }
    Shortcut { sequence: "Ctrl+5"; onActivated: win.showView(4) }
    Shortcut { sequence: "Ctrl+6"; onActivated: win.showView(5) }
    Shortcut { sequence: "Ctrl+,"; onActivated: win.showView(3) }

    // keybr's type scale: its rem is about 10 px on a laptop screen, which is
    // Omarchy's 12 px base size scaled the same way, so the page follows
    // `omarchy display text size`.
    // keybr's root font size follows the viewport width
    // (keybr-themes/lib/fonts/index.less), and Omarchy's text size scales it
    // from its 12 px default.
    function keybrRootSize(w) {
        return w >= 3840 ? 24 : w >= 2560 ? 18 : w >= 1920 ? 15 : w >= 1600 ? 12 : w >= 1440 ? 11 : w >= 1280 ? 10 : 8
    }
    // keybr leaves a full screen window mostly empty, so the page scales up
    // to fill it: 100rem across fits the 12rem gutter, the 70rem page and
    // the nav, and 48rem down fits the practice page. keybr's own size is
    // the floor, for small windows.
    // Whole pixels keep text and borders on the pixel grid, so they stay sharp.
    // ui.zoom is the user's own scale on top, like a browser's zoom.
    readonly property real rem: Math.round(Math.max(keybrRootSize(width), Math.min(width / 100, height / 48)) * theme.textSize / 12 * settings.values["ui.zoom"])
    function zoomBy(step) { settings.set("ui.zoom", Math.max(0.5, Math.min(2, Math.round((settings.values["ui.zoom"] + step) * 10) / 10))) }
    // keybr's color roles (keybr-themes/lib/themes/palettes.less), with
    // primary as the Omarchy background, secondary as its foreground, and
    // accent and error from its palette.
    function mix(a, b, t) { return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1) }
    // keybr's zone palette (palettes.less) in KeyboardView's finger order:
    // pinky, ring, middle, left index, right index, thumb. keybr mixes it
    // into the background not at all in light themes and halfway in dark.
    readonly property var zoneColors: [theme.colors.green, theme.colors.yellow, theme.colors.orange, theme.colors.cyan, theme.colors.magenta, theme.colors.red]
        .map(c => mix(c || theme.accent, theme.background, theme.light ? 0 : 0.5))
    // Less's lighten() and darken(): a step in HSL lightness.
    function lighten(c, amount) { return Qt.hsla(c.hslHue, c.hslSaturation, Math.min(1, c.hslLightness + amount), 1) }
    function darken(c, amount) { return Qt.hsla(c.hslHue, c.hslSaturation, Math.max(0, c.hslLightness - amount), 1) }
    // keybr's palettes.less: --Name-color, --Value-color and the text input's
    // hit color, from the theme's foreground ("secondary") and background
    // ("primary"). Less's mix() weighs its first color.
    // palettes.less `.use-chart-colors`: chart colors are mixed into the
    // background not at all in light themes and halfway in dark ones.
    function chartColor(c) { return mix(c || theme.accent, theme.background, theme.light ? 0 : 0.5) }
    readonly property color nameColor: lighten(theme.foreground, 0.2)
    readonly property color valueColor: darken(theme.foreground, 0.1)
    readonly property color hitColor: mix(theme.background, theme.foreground, 0.6)
    readonly property color specialColor: mix(theme.background, theme.foreground, 0.5)
    // keybr's .use-syntax-colors() are fixed hex values, so each takes the
    // theme role of the nearest hue. They color the code lessons' text and
    // stay readable because the roles are the palette's own ANSI colors.
    // --syntax-keyword, #56a1f4 (hue 210): blue.
    readonly property color keywordColor: theme.colors.blue || "#56a1f4"
    // --syntax-string, #72b172 (hue 120): green.
    readonly property color stringColor: theme.colors.green || "#72b172"
    // --syntax-number, #763a9e (hue 282): magenta.
    readonly property color numberColor: theme.colors.magenta || "#763a9e"
    // --syntax-comment, #9f8484 (hue 0, nearly gray): the foreground pulled a
    // quarter of the way to red, which keeps it apart from the dimmer typed text.
    readonly property color commentColor: mix(theme.foreground, theme.colors.red || "#9f8484", 0.25)
    readonly property color errorColor: theme.colors.red || "#ff3333"
    readonly property color moreColor: theme.colors.green || "#2a7e21"
    readonly property color lessColor: theme.colors.red || "#a1464e"
    readonly property color surfaceColor: theme.light ? Qt.lighter(theme.background, 1.03) : Qt.lighter(theme.background, 1.35)
    readonly property color separatorColor: mix(theme.background, theme.foreground, 0.12)
    // keybr's --value-font-family, for numbers and labels; the practice text
    // follows `catalog.textFont` instead.
    readonly property string monoFamily: currentFont.value

    // keybr's font menu (keybr-themes/lib/themes/themes.ts): each choice sets
    // the interface font and the font of values (keybr-themes/lib/fonts/index.less).
    readonly property var fonts: [
        { id: "open-sans", name: "Open Sans", family: "Open Sans", value: "Ubuntu Mono" },
        { id: "roboto", name: "Roboto", family: "Roboto", value: "Roboto Mono" },
        { id: "rubik", name: "Rubik", family: "Rubik", value: "Rubik" },
        { id: "shantell-sans", name: "Shantell Sans", family: "Shantell Sans", value: "Shantell Sans" },
        { id: "spectral", name: "Spectral", family: "Spectral", value: "Spectral" },
        { id: "nunito", name: "Nunito", family: "Nunito", value: "Nunito" },
        { id: "ubuntu", name: "Ubuntu", family: "Ubuntu", value: "Ubuntu Mono" },
        { id: "cormorant", name: "Cormorant", family: "Cormorant", value: "Cormorant" },
        { id: "sans-serif", name: "sans-serif", family: "sans-serif", value: "sans-serif" },
        { id: "serif", name: "serif", family: "serif", value: "serif" },
        { id: "monospace", name: "monospace", family: "monospace", value: "monospace" },
        { id: "cursive", name: "cursive", family: "cursive", value: "cursive" }
    ]
    readonly property var currentFont: fonts.find(f => f.id === themePrefs.font) ?? fonts[0]
    // keybr keeps its theme apart from the settings, so a settings reset
    // leaves the font as it is.
    Settings {
        id: themePrefs
        location: StandardPaths.writableLocation(StandardPaths.ConfigLocation) + "/omakeybr/theme.conf"
        property string font: "open-sans"
    }

    // keybr's IconButton: a 2rem square around a 1.8rem icon in the accent.
    component NavIconButton: Item {
        id: navButton
        property alias kind: navIcon.kind
        signal clicked
        width: 2 * win.rem
        height: width
        ControlIcon {
            id: navIcon
            anchors.centerIn: parent
            size: Math.round(1.8 * win.rem)
            color: navButtonHover.hovered ? win.lighten(theme.accent, 0.1) : theme.accent
        }
        HoverHandler { id: navButtonHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: navButton.clicked() }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        // keybr's page grid (keybr-pages-browser/lib/Template.module.less,
        // the ad-free layout): an empty 12rem column, the page, and the
        // navigation menu, with 1rem around it.
        StackLayout {
            id: views
            anchors.left: parent.left
            // The nav's own 1rem padding is outside the page.
            anchors.right: nav.left
            anchors.rightMargin: win.rem
            anchors.leftMargin: 12 * win.rem
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            currentIndex: win.currentView

            PracticeView {
                id: practice
                objectName: "practice"
                typingEnabled: !help.opened && win.currentView === 0
                onHelpRequested: help.open()
                speedFactor: win.speedFactor
                speedUnit: win.speedUnitLabel
            }
            TypingTestView {
                objectName: "typingTest"
                typingEnabled: !help.opened && win.currentView === 1
                speedFactor: win.speedFactor
                speedUnit: win.speedUnitLabel
            }
            ProfileView {
                objectName: "profile"
                speedFactor: win.speedFactor
                speedUnit: win.speedUnitLabel
            }
            SettingsView {
                objectName: "settings"
                speedFactor: win.speedFactor
                speedUnit: win.speedUnitLabel
            }
            HelpView {
                objectName: "helpPage"
                shortcuts: win.shortcuts
            }
            LayoutsView {
                objectName: "layoutsPage"
            }
        }

        // keybr's NavMenu: 2rem rows with a 1rem icon and a separator line,
        // the active page on a lighter background. Its online pages (high
        // scores, multiplayer, sign-in) have no offline counterpart.
        Column {
            id: nav
            objectName: "nav"
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: win.rem
            width: 10 * win.rem

            // keybr's ThemeSwitcher, a 3rem row above the pages. Its color
            // menu is left out: the colors are the Omarchy theme's.
            Item {
                width: nav.width
                height: 3 * win.rem
                Row {
                    anchors.centerIn: parent
                    NavIconButton {
                        id: fontButton
                        objectName: "fontButton"
                        kind: "font"
                        onClicked: fontMenu.opened ? fontMenu.close() : fontMenu.open()

                        // keybr's theme Menu: 2rem rows with 1.5rem inside, at
                        // most 20rem tall, 1rem below its button.
                        Popup {
                            id: fontMenu
                            objectName: "fontMenu"
                            x: Math.round((fontButton.width - width) / 2)
                            y: fontButton.height + win.rem
                            width: win.fonts.reduce((w, f) => Math.max(w, fontMetrics.advanceWidth(f.name)), 0) + 3 * win.rem
                            height: Math.min(20 * win.rem, fontList.contentHeight)
                            padding: 0
                            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
                            FontMetrics { id: fontMetrics; font.family: win.font.family; font.pixelSize: Math.round(win.rem) }
                            background: Rectangle { color: win.lighten(theme.accent, 0.12) }
                            contentItem: ListView {
                                id: fontList
                                clip: true
                                model: win.fonts
                                boundsBehavior: Flickable.StopAtBounds
                                onVisibleChanged: if (visible) positionViewAtIndex(win.fonts.indexOf(win.currentFont), ListView.Contain)
                                delegate: Rectangle {
                                    id: fontRow
                                    required property var modelData
                                    readonly property bool selected: modelData.id === win.currentFont.id
                                    width: ListView.view.width
                                    height: 2 * win.rem
                                    color: selected ? Qt.darker(theme.accent, 1.2) : fontRowHover.hovered ? win.lighten(theme.accent, 0.25) : "transparent"
                                    Label {
                                        anchors.left: parent.left
                                        anchors.leftMargin: 1.5 * win.rem
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: fontRow.modelData.name
                                        color: theme.accentForeground
                                        font.pixelSize: Math.round(win.rem)
                                    }
                                    HoverHandler { id: fontRowHover; cursorShape: Qt.PointingHandCursor }
                                    TapHandler {
                                        onTapped: {
                                            themePrefs.font = fontRow.modelData.id
                                            fontMenu.close()
                                        }
                                    }
                                }
                            }
                        }
                    }
                    NavIconButton {
                        objectName: "fullscreenButton"
                        kind: win.visibility === Window.FullScreen ? "exitFullscreen" : "fullscreen"
                        onClicked: win.visibility === Window.FullScreen ? win.showNormal() : win.showFullScreen()
                    }
                }
            }

            Repeater {
                model: [
                    { label: qsTr("Practice"), icon: "\u2328", view: 0 },
                    { label: qsTr("Profile"), icon: "\u2261", view: 2 },
                    { label: qsTr("Help"), icon: "?", view: 4 },
                    { label: qsTr("Typing test"), icon: "\u25F7", view: 1 },
                    { label: qsTr("Layouts"), icon: "\u25A6", view: 5 }
                ]
                delegate: Rectangle {
                    id: navItem
                    required property var modelData
                    required property int index
                    readonly property bool active: modelData.view === win.currentView
                    width: nav.width
                    height: 2 * win.rem
                    color: active ? win.surfaceColor : "transparent"

                    Rectangle {
                        width: parent.width
                        height: 1
                        color: win.separatorColor
                    }
                    Row {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: win.rem
                        spacing: 0.5 * win.rem
                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            width: win.rem
                            horizontalAlignment: Text.AlignHCenter
                            text: navItem.modelData.icon
                            color: win.nameColor
                            font.pixelSize: Math.round(win.rem)
                        }
                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            text: navItem.modelData.label
                            color: win.valueColor
                            font.pixelSize: Math.round(1.1 * win.rem)
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: win.showView(navItem.modelData.view)
                    }
                }
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        onClosed: views.children[win.currentView].forceActiveFocus()
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                text: qsTr("Shortcuts")
                font.bold: true
                font.pixelSize: 18
                Layout.bottomMargin: 8
            }

            Repeater {
                model: win.shortcuts
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 130
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }

            Label {
                Layout.topMargin: 12
                Layout.maximumWidth: 420
                wrapMode: Text.WordWrap
                color: Qt.alpha(theme.foreground, 0.55)
                text: qsTr("Omakeybr is an offline port of keybr.com, licensed under the GNU AGPL.")
            }
        }
    }
}
