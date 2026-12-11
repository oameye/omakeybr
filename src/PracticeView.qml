import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import Omakeybr

// The practice screen: the letters the lesson has unlocked, how the last
// lesson went, the text to type, and the keyboard.
FocusScope {
    id: root
    focus: true

    property bool typingEnabled: true
    signal helpRequested()
    // Characters per minute to the chosen unit, and the unit's name.
    property real speedFactor: 0.2
    property string speedUnit: "wpm"

    readonly property var prefs: settings.values
    readonly property string view: prefs["prefs.practice.view"]

    function speedText(cpm) {
        const v = cpm * speedFactor
        return v.toLocaleString(Qt.locale(), 'f', v < 10 ? 1 : 0)
    }
    function speedWithUnit(cpm) { return qsTr("%1%2").arg(speedText(cpm)).arg(speedUnit) }
    function percent(v) { return backend.percentText(v, 0) }
    // keybr's gauge delta: an arrow and a plus sign for a gain.
    function signed(text, delta) { return delta > 0 ? "\u2191+" + text : delta < 0 ? "\u2193" + text : text }
    function fmtSpeed(cpm) { return backend.speedText(cpm, speedFactor, speedUnit) }
    // normal, compact, bare, as Presenter.tsx cycles them.
    function nextView() {
        settings.set("prefs.practice.view", view === "normal" ? "compact" : view === "compact" ? "bare" : "normal")
        backend.resetLesson()
    }
    function notice(text) {
        toast.text = text
        toast.opacity = 1
        toastTimer.restart()
    }

    // Holds the focus while typing, so composed characters arrive too.
    TypingSurface {
        id: surface
        objectName: "typingSurface"
        anchors.fill: parent
        focus: true
        onCommitted: text => { if (root.typingEnabled) backend.inputText(text) }
    }

    Keys.onPressed: event => {
        if (root.typingEnabled)
            event.accepted = backend.keyPressed(event.key, event.text, event.modifiers, event.nativeScanCode, event.isAutoRepeat)
    }
    Keys.onReleased: event => backend.keyReleased(event.key, event.nativeScanCode, event.isAutoRepeat)
    onActiveFocusChanged: if (!activeFocus) backend.releaseAllKeys()

    Component.onCompleted: forceActiveFocus()

    Connections {
        target: backend
        function onNewLetter(label) { root.notice(qsTr("New letter: %1").arg(label)) }
        function onTopSpeed(speed, previous) { root.notice(qsTr("New top speed: %1").arg(root.speedWithUnit(speed))) }
        function onTopScore(score, previous) { root.notice(qsTr("New top score: %1").arg(Math.round(score).toLocaleString(Qt.locale(), 'f', 0))) }
        function onDailyGoalReached() { root.notice(qsTr("Daily goal reached")) }
        function onFeedback(kind) { if (sounds.item) sounds.item.play(kind) }
    }

    Loader {
        id: sounds
        active: root.prefs["textInput.playSounds"] !== "none"
        sourceComponent: SoundPlayer {
            soundTheme: root.prefs["textInput.soundTheme"]
            volume: root.prefs["textInput.soundVolume"]
            mode: root.prefs["textInput.playSounds"]
        }
    }

    readonly property real rem: win.rem
    // keybr's body text is 1rem.
    // keybr's `settings.isNew`: nothing changed from the defaults yet.
    readonly property bool settingsNew: {
        const values = settings.values
        return settings.keys().every(k => JSON.stringify(values[k]) === JSON.stringify(settings.defaultValue(k)))
    }
    readonly property real smallText: Math.round(rem)
    readonly property var focusedKey: {
        const keys = backend.lessonKeys
        for (let i = 0; i < keys.length; ++i)
            if (keys[i].focused)
                return keys[i]
        return null
    }

    readonly property var focusedDetails: {
        return focusedKey ? backend.keyDetails(focusedKey.codePoint, speedFactor, speedUnit) : ({})
    }

    // KeyExtendedDetails' popup, shown after a pause over a key as in
    // Indicators.tsx: hidden, visible-in, visible, visible-out.
    property string popupState: "hidden"
    property var popupKey: null
    property Item popupAnchor: null
    function popupHoverIn(key, anchor) {
        popupKey = key
        popupAnchor = anchor
        popupState = "visible-in"
        popupTimer.restart()
    }
    function popupHoverOut() {
        if (popupState === "visible-in") {
            popupState = "hidden"
            popupTimer.stop()
        } else if (popupState === "visible") {
            popupState = "visible-out"
            popupTimer.restart()
        }
    }
    function popupHold(held) {
        if (popupState !== "visible" && popupState !== "visible-out")
            return
        popupState = held ? "visible" : "visible-out"
        if (held)
            popupTimer.stop()
        else
            popupTimer.restart()
    }
    Timer {
        id: popupTimer
        interval: 300
        onTriggered: root.popupState = root.popupState === "visible-in" ? "visible" : "hidden"
    }
    readonly property bool popupShown: popupState === "visible" || popupState === "visible-out"

    // keybr's key box (keybr-lesson-ui Key.tsx and styles.module.less): a
    // 1.5rem square tinted by confidence once calibrated, otherwise the
    // background darkened by 5%, crossed out by a hairline while locked.
    // The focused key has a 1px outline and the current one a 3px outline,
    // both outside the square in --secondary-l2.
    component KeyBox: Rectangle {
        id: box
        property var key
        property bool current: false
        // 1.5rem as in the strip, 3rem for the large key of the popup.
        property real size: 1
        readonly property bool calibrated: key.included && key.confidence >= 0
        readonly property real outline: current ? 3 : key.included && key.focused && !key.forced ? 1 : 0

        width: Math.round(1.5 * root.rem * size)
        height: width
        color: calibrated ? win.mix(theme.colors.red || "#cc0000", theme.colors.green || "#60d788", Math.max(0, Math.min(1, key.confidence)))
             : win.darken(theme.background, 0.05)
        z: current ? 1 : 0

        Rectangle {
            visible: box.outline > 0
            anchors.fill: parent
            anchors.margins: -box.outline
            color: "transparent"
            border.width: box.outline
            border.color: win.nameColor
        }
        Canvas {
            visible: !box.key.included
            anchors.fill: parent
            property color stroke: win.valueColor
            onStrokeChanged: requestPaint()
            onPaint: {
                const c = getContext("2d")
                c.reset()
                c.strokeStyle = stroke
                // A 2px stroke in the cross's 100-unit viewBox.
                c.lineWidth = Math.max(0.5, width / 50)
                c.beginPath()
                c.moveTo(0, height)
                c.lineTo(width, 0)
                c.stroke()
            }
        }
        Label {
            anchors.centerIn: parent
            text: box.key.label
            font.family: win.monoFamily
            font.pixelSize: box.size > 1 ? Math.round(2 * root.rem) : root.smallText
            font.underline: box.key.forced && box.key.included
            color: win.valueColor
        }
    }

    // KeyDetails.tsx: the last and top speed and the learning rate, or why not.
    component KeyDetails: Row {
        id: kd
        property var details
        spacing: 0.4 * root.rem
        Label {
            visible: kd.details && !kd.details.calibrated
            text: kd.details && kd.details.uncalibrated || ""
            color: win.valueColor
            font.pixelSize: root.smallText
        }
        Repeater {
            model: kd.details && kd.details.calibrated ? [
                { name: qsTr("Last speed"), value: kd.details.lastSpeed, sign: 0 },
                { name: qsTr("Top speed"), value: kd.details.topSpeed, sign: 0 },
                { name: qsTr("Learning rate"), value: kd.details.learningRate, sign: kd.details.rateSign }
            ] : []
            delegate: Row {
                id: nv
                required property var modelData
                spacing: 0.2 * root.rem
                Label { text: qsTr("%1:").arg(nv.modelData.name); color: win.nameColor; font.pixelSize: root.smallText }
                Label {
                    text: nv.modelData.value
                    color: nv.modelData.sign > 0 ? win.moreColor : nv.modelData.sign < 0 ? win.lessColor : win.valueColor
                    font.family: win.monoFamily
                    font.pixelSize: root.smallText
                }
                Label {
                    visible: nv.modelData.sign !== 0
                    text: (nv.modelData.sign > 0 ? "\u263A" : "\u2639").repeat(Math.min(3, 1 + (Math.abs(kd.details.rateValue) >= 5 ? 1 : 0) + (Math.abs(kd.details.rateValue) >= 10 ? 1 : 0)))
                    color: nv.modelData.sign > 0 ? win.moreColor : win.lessColor
                    font.pixelSize: root.smallText
                }
            }
        }
    }

    // One indicator row: a right-aligned name column and the value. keybr's
    // line box is Open Sans's normal line height around a 1.5rem key, about
    // 1.65rem.
    component Row2: Row {
        id: row
        property string name
        default property alias content: valueRow.data
        spacing: root.rem
        height: Math.max(valueRow.implicitHeight, Math.round(1.65 * root.rem))
        Label {
            anchors.verticalCenter: parent.verticalCenter
            width: 10 * root.rem - root.rem
            horizontalAlignment: Text.AlignRight
            text: qsTr("%1:").arg(row.name)
            color: win.nameColor
            font.pixelSize: root.smallText
            elide: Text.ElideRight
        }
        Row {
            id: valueRow
            anchors.verticalCenter: parent.verticalCenter
            spacing: root.rem
        }
    }

    // One gauge of the metrics row: "Name: value (delta)".
    component Fig: Row {
        id: fig
        property string name
        property string value
        property string delta
        property int trend: 0
        property string tip
        property string deltaTip: qsTr("The difference from the average value.")
        // gauges.tsx: "{name} {value} ({delta})", the spaces and brackets in
        // the interface font and only the values in the monospace one.
        // A space, and NameValue's 0.2rem before a value.
        spacing: 0
        width: Math.max(5 * root.rem, implicitWidth)
        FontMetrics { id: spaceMetrics; font.pixelSize: root.smallText }
        Label { id: figName; text: qsTr("%1:").arg(fig.name); color: win.nameColor; font.pixelSize: root.smallText }
        Label { anchors.baseline: figName.baseline; leftPadding: spaceMetrics.advanceWidth(" ") + 0.2 * root.rem; text: fig.value; color: win.valueColor; font.family: win.monoFamily; font.pixelSize: root.smallText }
        Row {
            leftPadding: spaceMetrics.advanceWidth(" ")
            Label { id: openParen; text: "("; font.pixelSize: root.smallText; color: deltaText.color }
            Label {
                id: deltaText
                anchors.baseline: openParen.baseline
                text: fig.delta
                font.family: win.monoFamily
                font.pixelSize: root.smallText
                color: fig.trend > 0 ? win.moreColor : fig.trend < 0 ? win.lessColor : win.valueColor
            }
            Label { anchors.baseline: openParen.baseline; text: ")"; font.pixelSize: root.smallText; color: deltaText.color }
        }
        HoverHandler { id: figHover }
        ToolTip.visible: figHover.hovered
        ToolTip.delay: 400
        ToolTip.text: fig.tip
    }

    Item {
        id: column
        anchors.horizontalCenter: parent.horizontalCenter
        // Screen.module.less: 60rem to 70rem wide, centered, 2rem from the top.
        anchors.top: parent.top
        anchors.topMargin: 2 * root.rem
        width: Math.min(70 * root.rem, parent.width - 2 * root.rem)
        height: parent.height - root.rem

        // keybr's small controls, top right.
        Row {
            id: controls
            objectName: "controls"
            anchors.right: parent.right
            z: 2
            spacing: 0
            Repeater {
                model: [
                    { icon: "help", tip: qsTr("Shortcuts"), act: 0 },
                    { icon: "undo", tip: qsTr("Start over"), act: 1 },
                    { icon: "redo", tip: qsTr("Skip to a new text"), act: 2 },
                    { icon: "aspect", tip: qsTr("Switch the current interface layout."), act: 4 },
                    { icon: "gear", tip: qsTr("Settings"), act: 3 }
                ].filter(c => c.act !== 3 || !root.settingsNew)
                delegate: Item {
                    id: ctl
                    required property var modelData
                    // keybr's IconButton: a 1.8rem icon in the button
                    // color, in a 2rem square.
                    readonly property color tint: ctlHover.hovered ? win.lighten(theme.accent, 0.1) : theme.accent
                    width: Math.round(2 * root.rem)
                    height: width
                    ControlIcon {
                        visible: ctl.modelData.icon !== "gear"
                        anchors.centerIn: parent
                        kind: ctl.modelData.icon
                        size: Math.round(1.8 * root.rem)
                        color: ctl.tint
                    }
                    Gear {
                        visible: ctl.modelData.icon === "gear"
                        anchors.centerIn: parent
                        size: Math.round(1.5 * root.rem)
                        color: ctl.tint
                    }
                    ToolTip.visible: ctlHover.hovered
                    ToolTip.delay: 400
                    ToolTip.text: modelData.tip
                    HoverHandler { id: ctlHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        onTapped: {
                            switch (ctl.modelData.act) {
                            case 0: root.helpRequested(); break
                            case 1: backend.resetLesson(); break
                            case 2: backend.skipLesson(); break
                            case 4: root.nextView(); break
                            default: win.showView(3)
                            }
                        }
                    }
                }
            }
            // Controls.tsx: until the settings are first changed, the gear is
            // a labeled button, in keybr's Button style on the accent.
            Rectangle {
                id: settingsButton
                visible: root.settingsNew
                anchors.verticalCenter: parent.verticalCenter
                // keybr's Button: at least 10rem, 1.5rem of padding.
                width: Math.max(10 * root.rem, settingsLabel.implicitWidth + 3 * root.rem)
                height: Math.round(2 * root.rem)
                radius: Math.min(4, theme.radius)
                color: settingsHover.hovered ? win.lighten(theme.accent, 0.1) : theme.accent
                Row {
                    anchors.centerIn: parent
                    spacing: 0.5 * root.rem
                    Gear {
                        anchors.verticalCenter: parent.verticalCenter
                        size: Math.round(1.4 * root.rem)
                        color: theme.accentForeground
                    }
                    Label {
                        id: settingsLabel
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Settings")
                        font.capitalization: Font.AllUppercase
                        font.pixelSize: Math.round(0.85 * root.rem)
                        color: theme.accentForeground
                    }
                }
                ToolTip.visible: settingsHover.hovered
                ToolTip.delay: 400
                ToolTip.text: qsTr("Change lesson settings, configure language, keyboard layout, etc.")
                HoverHandler { id: settingsHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: win.showView(3) }
            }
        }

        Column {
            id: indicators
            objectName: "indicators"
            visible: root.view !== "bare"
            spacing: 0.4 * root.rem
            anchors.top: parent.top
            anchors.topMargin: 1.2 * root.rem
            // keybr floats its controls over the top-right corner; the rows
            // keep clear of them, which matters once a translation is long
            // or the page is mirrored.
            anchors.left: parent.left
            width: parent.width - controls.width - root.rem

            Row2 {
                name: qsTr("Metrics")
                Row {
                    spacing: root.rem
                    Fig {
                        name: qsTr("Speed")
                        value: root.fmtSpeed(backend.lastSpeed)
                        delta: root.signed(root.fmtSpeed(backend.speedDelta), backend.speedDelta)
                        trend: Math.sign(backend.speedDelta)
                        tip: qsTr("Typing speed in the last lesson.")
                    }
                    Fig {
                        name: qsTr("Accuracy")
                        value: backend.percentText(backend.lastAccuracy)
                        delta: root.signed(backend.percentText(backend.accuracyDelta), backend.accuracyDelta)
                        trend: Math.sign(backend.accuracyDelta)
                        tip: qsTr("The percentage of characters typed without errors in the last lesson.")
                    }
                    Fig {
                        name: qsTr("Score")
                        value: Math.round(backend.lastScore).toLocaleString(Qt.locale(), 'f', 0)
                        delta: root.signed(Math.round(backend.scoreDelta).toLocaleString(Qt.locale(), 'f', 0), backend.scoreDelta)
                        trend: Math.sign(backend.scoreDelta)
                        tip: qsTr("Score of the last lesson in abstract points. Scores are greater when you type faster and with fewer errors.")
                    }
                }
            }

            Row2 {
                name: qsTr("All keys")
                visible: backend.letterCount > 0
                Row {
                    id: keyStrip
                    objectName: "keyStrip"
                    spacing: 1
                    Repeater {
                        model: backend.lessonKeys
                        delegate: KeyBox {
                            id: stripKey
                            required property var modelData
                            key: modelData
                            HoverHandler {
                                onHoveredChanged: if (hovered) root.popupHoverIn(stripKey.modelData, stripKey); else root.popupHoverOut()
                            }
                        }
                    }
                }
            }

            Row2 {
                name: qsTr("Current key")
                visible: backend.letterCount > 0
                Row {
                    spacing: 0.5 * root.rem
                    KeyBox {
                        visible: root.focusedKey !== null
                        key: root.focusedKey || ({ label: "", included: true, focused: false, forced: false, confidence: -1 })
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Label {
                        visible: !root.focusedKey
                        anchors.verticalCenter: parent.verticalCenter
                        color: win.valueColor
                        font.pixelSize: root.smallText
                        text: qsTr("All keys are unlocked.")
                    }
                    KeyDetails {
                        visible: root.focusedKey !== null
                        anchors.verticalCenter: parent.verticalCenter
                        details: root.focusedDetails
                    }
                }
            }

            Row2 {
                name: qsTr("Accuracy")
                Label {
                    color: win.valueColor
                    font.pixelSize: root.smallText
                    text: backend.streakText
                }
            }

            Row2 {
                name: qsTr("Daily goal")
                visible: backend.dailyGoal > 0
                Row {
                    spacing: root.rem
                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        text: root.percent(backend.dailyGoalProgress) + "/" + qsTr("%Ln minutes", "", Math.round(backend.dailyGoal))
                        color: win.valueColor
                        font.family: win.monoFamily
                        font.pixelSize: root.smallText
                    }
                    Item {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 32 * root.rem
                        height: 8
                        Rectangle {
                            width: parent.width * Math.min(1, Math.max(0, backend.dailyGoalProgress))
                            height: parent.height
                            color: win.mix(win.nameColor, theme.background, 0.2)
                        }
                        Rectangle {
                            width: parent.width * (backend.dailyGoalProgress > 1 ? 1 / backend.dailyGoalProgress : 1)
                            height: parent.height
                            color: "transparent"
                            border.width: 1
                            border.color: win.separatorColor
                        }
                    }
                }
            }
        }

        // The text, 3rem below the indicators.
        TextBoard {
            id: board
            objectName: "board"
            anchors.top: indicators.visible ? indicators.bottom : parent.top
            anchors.topMargin: indicators.visible ? 3 * root.rem : 10 * root.rem
            anchors.horizontalCenter: parent.horizontalCenter
            // margin-inline of -4rem and -8rem in the compact and bare layouts.
            width: parent.width + (root.view === "compact" ? 8 : root.view === "bare" ? 16 : 0) * root.rem
            height: implicitHeight
            chars: backend.chars
            font.family: catalog.textFont.family
            font.weight: catalog.textFont.weight
            font.italic: catalog.textFont.italic
            font.pixelSize: Math.round((root.view === "compact" ? 3 : root.view === "bare" ? 4 : 2) * root.rem)
            lineHeight: 1.2
            textColor: theme.foreground // --textinput__color, keybr's --secondary.
            hitColor: win.hitColor
            missColor: win.errorColor
            keywordColor: win.keywordColor
            stringColor: win.stringColor
            numberColor: win.numberColor
            commentColor: win.commentColor
            caretColor: theme.foreground
            caretTextColor: theme.background
            whitespaceColor: win.specialColor
            caretShape: ["block", "box", "line", "underline"].indexOf(root.prefs["textDisplay.caretShapeStyle"]) + 1
            whitespaceStyle: ["space", "bar", "bullet"].indexOf(root.prefs["textDisplay.whitespaceStyle"]) + 1
            smoothCaret: root.prefs["textDisplay.caretMovementStyle"] === "smooth"
        }

        Label {
            id: toast
            objectName: "toast"
            anchors.top: board.bottom
            anchors.topMargin: root.rem
            anchors.horizontalCenter: parent.horizontalCenter
            opacity: 0
            color: win.valueColor
            font.pixelSize: root.smallText
            Behavior on opacity { NumberAnimation { duration: 250 } }
            Timer { id: toastTimer; interval: 3000; onTriggered: toast.opacity = 0 }
        }

        Label {
            anchors.top: board.bottom
            anchors.topMargin: 3 * root.rem
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            visible: backend.error !== ""
            text: backend.error
            color: win.errorColor
            font.pixelSize: root.smallText
        }

        KeyboardView {
            id: keyboard
            objectName: "keyboard"
            visible: root.view === "normal"
            anchors.top: board.bottom
            // TextArea.module.less pads the text by 1rem, and the keyboard
            // sits 3rem below that box.
            anchors.topMargin: 4 * root.rem
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(parent.width, 44 * root.rem)
            height: implicitHeight
            layoutId: backend.layoutId
            geometryId: backend.geometryId
            zonesId: backend.zonesId
            depressedKeys: backend.depressedKeys
            // As keybr, only while the lesson has the keyboard.
            nextCodePoint: root.activeFocus && root.prefs["keyboard.pointers"] ? backend.nextCodePoint : 0
            showZones: root.prefs["keyboard.colors"]
            zoneColors: win.zoneColors
            font.pixelSize: Math.round(0.9 * root.rem)
            // theme.less: the frame is --primary-d1, the keys --primary with
            // --secondary symbols, and a depressed key the two swapped.
            frameColor: win.darken(theme.background, 0.05)
            keyColor: theme.background
            keyTextColor: theme.foreground
            deadTextColor: theme.colors.red || "#cc0000"
            ligatureTextColor: theme.colors.blue || "#6666ff"
            depressedColor: theme.foreground
            depressedTextColor: theme.background
        }
    }

    // KeyExtendedDetails.tsx: the key, its details, the learning rate and a chart.
    Popup {
        id: keyPopup
        objectName: "keyPopup"
        parent: Overlay.overlay
        visible: root.popupShown && root.popupAnchor !== null
        focus: false
        modal: false
        closePolicy: Popup.NoAutoClose
        padding: root.rem
        readonly property var details: {
            return backend.lessonKeys.length > 0 && root.popupKey ? backend.keyDetails(root.popupKey.codePoint, root.speedFactor, root.speedUnit) : ({})
        }
        readonly property point anchorPoint: root.popupAnchor ? root.popupAnchor.mapToItem(Overlay.overlay, root.popupAnchor.width / 2, root.popupAnchor.height) : Qt.point(0, 0)
        x: Math.max(root.rem, Math.min(win.width - width - root.rem, anchorPoint.x - width / 2))
        y: anchorPoint.y + 4
        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 100 } }
        exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 100 } }
        background: Rectangle {
            color: win.surfaceColor
            border.width: 1
            border.color: win.separatorColor
        }
        contentItem: Column {
            id: popupColumn
            spacing: root.rem
            HoverHandler { onHoveredChanged: root.popupHold(hovered) }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 0.5 * root.rem
                KeyBox {
                    anchors.verticalCenter: parent.verticalCenter
                    key: keyPopup.details.label !== undefined ? keyPopup.details : ({ label: "", included: true, focused: false, forced: false, confidence: -1 })
                    size: 2
                }
                KeyDetails {
                    anchors.verticalCenter: parent.verticalCenter
                    details: keyPopup.details
                }
            }
            Label {
                width: chart.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: keyPopup.details.description || ""
                color: win.nameColor
                font.pixelSize: root.smallText
            }
            ChartItem {
                id: chart
                width: Math.min(50 * root.rem, win.width - 4 * root.rem)
                height: 15 * root.rem
                kind: "line"
                series: (keyPopup.details.series || []).map(s => Object.assign({}, s, {
                    color: s.role === "dots" || s.role === "curve" ? theme.accent
                        : Qt.alpha(theme.foreground, 0.5)
                }))
                yMin: keyPopup.details.yMin || 0
                yMax: keyPopup.details.yMax || 0
                showXTicks: true
                textColor: win.nameColor
                gridColor: Qt.alpha(theme.foreground, 0.12)
                font.pixelSize: 11
                emptyText: qsTr("No data")
            }
        }
    }
}
