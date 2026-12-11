import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// keybr's typing test settings screen (SettingsScreen.tsx) as the gear's
// page: a Text tab for the text source and a Typing tab for the typing
// assists, the text's look and the sounds, with a Done button.
ColumnLayout {
    id: root

    // The test whose text source is previewed.
    required property var test
    signal done

    readonly property var prefs: settings.values
    readonly property string source: prefs["typingTest.textSource.type"]
    readonly property bool wordSource: source === "commonwords" || source === "pseudowords"
    readonly property var info: {
        // Follows every setting that changes the preview.
        void prefs["typingTest.textSource.type"]
        void prefs["typingTest.textSource.language"]
        void prefs["typingTest.wordList.wordListSize"]
        void prefs["typingTest.book"]
        void prefs["typingTest.book.paragraphIndex"]
        return test.sourceInfo()
    }
    readonly property var sources: [
        { id: "commonwords", name: qsTr("Common words") },
        { id: "pseudowords", name: qsTr("Pseudo words") },
        { id: "book", name: qsTr("Book paragraphs") },
        { id: "quotes", name: qsTr("Quotes") }
    ]
    readonly property var languages: settings.choices("typingTest.textSource.language").map(code => {
        const name = Qt.locale(code).nativeLanguageName
        return { id: code, name: name !== "" ? name.charAt(0).toUpperCase() + name.slice(1) : code }
    })
    readonly property var books: test.books.map(b => ({ id: b.id, name: b.title }))

    function indexOf(list, id) {
        for (let i = 0; i < list.length; ++i)
            if (list[i].id === id)
                return i
        return -1
    }
    function number(value, digits) {
        return value.toLocaleString(Qt.locale(), 'f', digits)
    }

    spacing: win.rem

    readonly property color faint: win.mix(theme.foreground, theme.background, 0.2)
    readonly property color accentL1: Qt.lighter(theme.accent, 1.12)
    readonly property color accentL2: Qt.lighter(theme.accent, 1.25)
    readonly property color accentD1: Qt.darker(theme.accent, 1.2)

    component Name: Label {
        color: win.nameColor
        font.pixelSize: Math.round(win.rem)
        wrapMode: Text.WordWrap
    }
    // keybr's Explainer: smaller, muted.
    component Help: Label {
        Layout.fillWidth: true
        color: root.faint
        font.pixelSize: Math.round(1.1 * win.rem)
        wrapMode: Text.WordWrap
    }
    // keybr's FieldSet: a hairline box with its legend set into the top edge.
    component FieldSet: Item {
        id: fieldSet
        property string legend
        default property alias content: fieldBody.data
        readonly property real legendHeight: legendText.implicitHeight
        Layout.fillWidth: true
        implicitHeight: legendHeight + fieldBody.implicitHeight + 2 * win.rem
        Rectangle {
            y: fieldSet.legendHeight / 2
            width: parent.width
            height: parent.height - y
            color: "transparent"
            border.color: win.separatorColor
        }
        Rectangle {
            x: 0.6 * win.rem
            width: legendText.implicitWidth + 0.8 * win.rem
            height: fieldSet.legendHeight
            color: theme.background
        }
        Label {
            id: legendText
            x: win.rem
            text: fieldSet.legend
            color: root.faint
            font.pixelSize: Math.round(1.2 * win.rem)
        }
        ColumnLayout {
            id: fieldBody
            x: win.rem
            y: fieldSet.legendHeight + 0.5 * win.rem
            width: parent.width - 2 * win.rem
            spacing: 1.1 * win.rem
        }
    }
    // keybr's RadioBox: a ring that holds an accent dot.
    component KRadio: Item {
        id: radio
        property bool checked
        property string text
        signal clicked
        implicitWidth: ring.width + 0.5 * win.rem + label.implicitWidth
        implicitHeight: 2 * win.rem
        Rectangle {
            id: ring
            width: 1.4 * win.rem
            height: width
            y: (parent.height - height) / 2
            radius: width / 2
            color: "transparent"
            border.color: theme.accent
            border.width: Math.max(1, Math.round(0.15 * win.rem))
            Rectangle {
                anchors.centerIn: parent
                width: 0.7 * win.rem
                height: width
                radius: width / 2
                color: theme.accent
                visible: radio.checked
            }
        }
        Label {
            id: label
            x: ring.width + 0.5 * win.rem
            anchors.verticalCenter: parent.verticalCenter
            text: radio.text
            color: win.valueColor
            font.pixelSize: Math.round(1.1 * win.rem)
        }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: radio.clicked() }
    }
    // keybr's CheckBox: a square that fills with the accent.
    component Check: Item {
        id: check
        required property string key
        property string text
        // Prefixed, so that it does not shadow the settings page's check box of the same key.
        objectName: "typingTest." + key
        implicitWidth: box.width + 0.5 * win.rem + label.implicitWidth
        implicitHeight: 2 * win.rem
        readonly property bool checked: root.prefs[key]
        Rectangle {
            id: box
            width: 1.4 * win.rem
            height: width
            y: (parent.height - height) / 2
            color: check.checked ? theme.accent : "transparent"
            border.color: theme.accent
            border.width: Math.max(1, Math.round(0.15 * win.rem))
            Label {
                anchors.centerIn: parent
                text: "\u2713"
                visible: check.checked
                color: theme.accentForeground
                font.pixelSize: Math.round(win.rem)
            }
        }
        Label {
            id: label
            x: box.width + 0.5 * win.rem
            anchors.verticalCenter: parent.verticalCenter
            text: check.text
            color: win.valueColor
            font.pixelSize: Math.round(1.1 * win.rem)
        }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: settings.set(check.key, !check.checked) }
    }
    // keybr's Button: an accent box with small capitals.
    component KButton: Item {
        id: button
        property string text
        signal clicked
        implicitWidth: Math.max(10 * win.rem, label.implicitWidth + 3 * win.rem)
        implicitHeight: 2 * win.rem
        Rectangle {
            anchors.fill: parent
            radius: 0.25 * win.rem
            color: hover.hovered ? root.accentL2 : theme.accent
        }
        Label {
            id: label
            anchors.centerIn: parent
            text: button.text.toUpperCase()
            color: theme.accentForeground
            font.pixelSize: Math.round(0.85 * win.rem)
        }
        HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
        MouseArea { anchors.fill: parent; onClicked: button.clicked() }
    }
    // keybr's OptionList: an accent box that opens a list of 2rem rows.
    component Combo: Item {
        id: combo
        property var entries: []
        property string current
        readonly property int currentIndex: root.indexOf(entries, current)
        signal picked(string id)
        implicitWidth: 20 * win.rem
        implicitHeight: 2 * win.rem
        opacity: enabled ? 1 : 0.7
        Rectangle { anchors.fill: parent; color: popup.opened ? root.accentL2 : theme.accent }
        Label {
            anchors.left: parent.left
            anchors.right: arrow.left
            anchors.leftMargin: 1.5 * win.rem
            anchors.verticalCenter: parent.verticalCenter
            text: combo.currentIndex >= 0 ? combo.entries[combo.currentIndex].name : ""
            elide: Text.ElideRight
            color: theme.accentForeground
            font.pixelSize: Math.round(win.rem)
        }
        Label {
            id: arrow
            anchors.right: parent.right
            anchors.rightMargin: 1.5 * win.rem
            anchors.verticalCenter: parent.verticalCenter
            text: "\u25B8"
            color: theme.accentForeground
            font.pixelSize: Math.round(win.rem)
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: popup.opened ? popup.close() : popup.open()
        }
        Popup {
            id: popup
            y: combo.height
            width: combo.width
            height: Math.min(20 * win.rem, list.contentHeight)
            padding: 0
            margins: 0
            background: Rectangle { color: root.accentL1 }
            contentItem: ListView {
                id: list
                clip: true
                model: combo.entries
                boundsBehavior: Flickable.StopAtBounds
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    height: 2 * win.rem
                    color: index === combo.currentIndex ? root.accentD1 : rowHover.hovered ? root.accentL2 : root.accentL1
                    Label {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.leftMargin: 1.5 * win.rem
                        anchors.rightMargin: 1.5 * win.rem
                        anchors.verticalCenter: parent.verticalCenter
                        text: parent.modelData.name
                        elide: Text.ElideRight
                        color: theme.accentForeground
                        font.pixelSize: Math.round(win.rem)
                    }
                    HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
                    MouseArea { anchors.fill: parent; onClicked: { combo.picked(parent.modelData.id); popup.close() } }
                }
            }
        }
    }
    // keybr's Range: a hairline track with a round accent thumb.
    component KSlider: Slider {
        id: slider
        Layout.preferredWidth: 16 * win.rem
        Layout.preferredHeight: 2 * win.rem
        padding: 0
        focusPolicy: Qt.NoFocus
        background: Item {
            Rectangle { y: (parent.height - height) / 2; width: parent.width; height: 1; color: theme.accent }
        }
        handle: Rectangle {
            x: slider.visualPosition * (slider.availableWidth - width)
            y: (slider.height - height) / 2
            width: 1.8 * win.rem
            height: width
            radius: width / 2
            color: slider.pressed ? root.accentL2 : theme.accent
        }
    }
    // keybr's Tab: a box with hairline edges, the active one open below.
    component KTab: Item {
        id: tab
        property string text
        property bool active
        signal clicked
        implicitWidth: 10 * win.rem
        implicitHeight: 3 * win.rem
        Rectangle { width: 1; height: parent.height; color: win.separatorColor }
        Rectangle { x: parent.width - 1; width: 1; height: parent.height; color: win.separatorColor }
        Rectangle { width: parent.width; height: 1; color: win.separatorColor }
        Rectangle { y: parent.height - 1; width: parent.width; height: 1; color: win.separatorColor; visible: !tab.active }
        Label {
            anchors.centerIn: parent
            text: tab.text
            color: tab.active ? theme.foreground : win.mix(theme.foreground, theme.background, 0.4)
            font.pixelSize: Math.round(1.1 * win.rem)
        }
        MouseArea { anchors.fill: parent; onClicked: tab.clicked() }
    }

    // The tabs sit 1rem in from the left, the rest of the row a hairline.
    Item {
        Layout.fillWidth: true
        implicitHeight: 3 * win.rem
        Row {
            id: tabRow
            x: win.rem
            spacing: win.rem
            KTab { objectName: "settingsTab.text"; text: qsTr("Text"); active: tabs.currentIndex === 0; onClicked: tabs.currentIndex = 0 }
            KTab { objectName: "settingsTab.typing"; text: qsTr("Typing"); active: tabs.currentIndex === 1; onClicked: tabs.currentIndex = 1 }
        }
        Rectangle { y: parent.height - 1; width: tabRow.x; height: 1; color: win.separatorColor }
        Rectangle { x: tabRow.x + tabRow.width; y: parent.height - 1; width: parent.width - x; height: 1; color: win.separatorColor }
        // The row's own hairline between the two tabs.
        Rectangle { x: tabRow.x + 10 * win.rem; y: parent.height - 1; width: win.rem; height: 1; color: win.separatorColor }
    }
    QtObject { id: tabs; property int currentIndex: 0 }

    StackLayout {
        Layout.fillWidth: true
        // The tab shown sets the height, not the taller of the two.
        Layout.preferredHeight: children[currentIndex].implicitHeight
        currentIndex: tabs.currentIndex

        // TextGeneratorSettings.tsx and its common words, pseudo words and book panels.
        ColumnLayout {
            spacing: win.rem

            FieldSet {
                legend: qsTr("Text Settings")
                Help { text: qsTr("Choose what text to type in the test.") }
                Flow {
                    Layout.fillWidth: true
                    spacing: 2 * win.rem
                    Repeater {
                        model: root.sources
                        delegate: KRadio {
                            required property var modelData
                            objectName: "source." + modelData.id
                            text: modelData.name
                            checked: root.source === modelData.id
                            onClicked: settings.set("typingTest.textSource.type", modelData.id)
                        }
                    }
                }
            }

            FieldSet {
                legend: root.source === "commonwords" ? qsTr("Common words")
                    : root.source === "pseudowords" ? qsTr("Pseudo words")
                    : root.source === "book" ? qsTr("Book paragraphs") : qsTr("Quotes")
                Help {
                    text: root.source === "commonwords" ? qsTr("Type the common words.")
                        : root.source === "pseudowords" ? qsTr("Type pseudo words generated by an algorithm according to the phonetic rules of your language.")
                        : root.source === "book" ? qsTr("Type the content of a book.") : qsTr("Type quotes.")
                }

                RowLayout {
                    visible: root.wordSource
                    spacing: win.rem
                    Name { text: qsTr("Language:") }
                    Combo {
                        objectName: "languageBox"
                        entries: root.languages
                        current: root.prefs["typingTest.textSource.language"]
                        onPicked: id => settings.set("typingTest.textSource.language", id)
                    }
                }

                RowLayout {
                    visible: root.source === "commonwords"
                    spacing: win.rem
                    Name { text: qsTr("Word list size:") }
                    KSlider {
                        objectName: "wordListSize"
                        from: 10
                        to: 1000
                        stepSize: 1
                        value: root.prefs["typingTest.wordList.wordListSize"]
                        onMoved: settings.set("typingTest.wordList.wordListSize", Math.round(value))
                    }
                }

                RowLayout {
                    visible: root.source === "book"
                    spacing: win.rem
                    Name { text: qsTr("Book") }
                    Combo {
                        objectName: "bookBox"
                        Layout.preferredWidth: 28 * win.rem
                        entries: root.books
                        current: root.prefs["typingTest.book"]
                        onPicked: id => {
                            settings.set("typingTest.book", id)
                            settings.set("typingTest.book.paragraphIndex", 0)
                        }
                    }
                }
                Name {
                    visible: root.source === "book"
                    text: qsTr("%1, %2").arg(root.info.title ?? "").arg(root.info.author ?? "")
                }
                RowLayout {
                    visible: root.source === "book"
                    spacing: win.rem
                    Name { text: qsTr("Paragraph:") }
                    KSlider {
                        objectName: "paragraphIndex"
                        from: 0
                        to: Math.max(0, (root.info.paragraphCount ?? 1) - 1)
                        stepSize: 1
                        value: root.prefs["typingTest.book.paragraphIndex"]
                        onMoved: settings.set("typingTest.book.paragraphIndex", Math.round(value))
                    }
                    Name { text: qsTr("%1 of %2").arg(root.number(root.prefs["typingTest.book.paragraphIndex"] + 1, 0)).arg(root.number(root.info.paragraphCount ?? 0, 0)) }
                }

                RowLayout {
                    visible: root.source === "pseudowords" && (root.info.alphabet ?? "") !== ""
                    spacing: win.rem
                    Name { text: qsTr("Alphabet:") }
                    Label {
                        Layout.fillWidth: true
                        text: root.info.alphabet ?? ""
                        color: win.valueColor
                        font.family: win.monoFamily
                        font.pixelSize: Math.round(win.rem)
                        wrapMode: Text.WrapAnywhere
                    }
                }

                // The word list, an example or the paragraph, as upstream's preview.
                Rectangle {
                    objectName: "preview"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 7.5 * win.rem
                    visible: (root.info.text ?? "") !== ""
                    color: "transparent"
                    border.color: win.separatorColor
                    ScrollView {
                        anchors.fill: parent
                        anchors.margins: 1
                        TextArea {
                            readOnly: true
                            focusPolicy: Qt.NoFocus
                            text: root.info.text ?? ""
                            wrapMode: Text.WordWrap
                            color: win.valueColor
                            font.pixelSize: Math.round(0.9 * win.rem)
                            leftPadding: win.rem
                            topPadding: 0.5 * win.rem
                            background: null
                        }
                    }
                }

                Row {
                    visible: root.source === "commonwords"
                    spacing: win.rem
                    Row {
                        spacing: 0.2 * win.rem
                        Name { id: uniqueName; text: qsTr("Unique words:") }
                        Label {
                            anchors.baseline: uniqueName.baseline
                            text: root.number(root.info.wordCount ?? 0, 0)
                            color: win.valueColor
                            font.family: win.monoFamily
                            font.pixelSize: Math.round(win.rem)
                        }
                    }
                    Row {
                        spacing: 0.2 * win.rem
                        Name { id: averageName; text: qsTr("Average word length:") }
                        Label {
                            anchors.baseline: averageName.baseline
                            text: root.number(root.info.avgWordLength ?? 0, 2)
                            color: win.valueColor
                            font.family: win.monoFamily
                            font.pixelSize: Math.round(win.rem)
                        }
                    }
                }
            }
        }

        // TypingSettings.tsx.
        ColumnLayout {
            spacing: win.rem

            FieldSet {
                legend: qsTr("Typing options")
                Help { text: qsTr("These are the typing assists which help your preserve your concentration and keep the flow by automatically correcting your errors.") }
                Check { key: "textInput.stopOnError"; text: qsTr("Stop cursor on error") }
                Help { text: qsTr("If enabled, the text cursor stops advancing until the right key is pressed at the current position. If disabled, all errors will be accumulated in the text input field and must be cleared with the delete key.") }
                Check { key: "textInput.forgiveErrors"; text: qsTr("Forgive errors") }
                Help { text: qsTr("If enabled, the text input field will forgive some kinds of errors by automatically fixing them. These are errors such as typing a wrong character or skipping a character.") }
                Check { key: "textInput.spaceSkipsWords"; text: qsTr("Space skips words") }
                Help { text: qsTr("If enabled, pressing the space key in the middle of a word will skip the remaining characters of the word and position cursor at the beginning of the next word.") }
            }

            FieldSet {
                legend: qsTr("Text appearance")
                GridLayout {
                    columns: 2
                    rowSpacing: 0.6 * win.rem
                    columnSpacing: win.rem
                    Name { text: qsTr("Whitespace:") }
                    Combo {
                        entries: catalog.whitespaceStyles
                        current: root.prefs["textDisplay.whitespaceStyle"]
                        onPicked: id => settings.set("textDisplay.whitespaceStyle", id)
                    }
                    Name { text: qsTr("Cursor shape:") }
                    Combo {
                        entries: catalog.caretShapes
                        current: root.prefs["textDisplay.caretShapeStyle"]
                        onPicked: id => settings.set("textDisplay.caretShapeStyle", id)
                    }
                    Name { text: qsTr("Cursor movement:") }
                    Combo {
                        entries: catalog.caretMovements
                        current: root.prefs["textDisplay.caretMovementStyle"]
                        onPicked: id => settings.set("textDisplay.caretMovementStyle", id)
                    }
                    Name { text: qsTr("Play sounds:") }
                    Combo {
                        entries: catalog.playSoundsModes
                        current: root.prefs["textInput.playSounds"]
                        onPicked: id => settings.set("textInput.playSounds", id)
                    }
                    Name { text: qsTr("Sound theme:"); enabled: root.prefs["textInput.playSounds"] !== "none" }
                    Combo {
                        enabled: root.prefs["textInput.playSounds"] !== "none"
                        entries: catalog.soundThemes
                        current: root.prefs["textInput.soundTheme"]
                        onPicked: id => settings.set("textInput.soundTheme", id)
                    }
                }
            }
        }
    }

    KButton {
        objectName: "doneButton"
        Layout.alignment: Qt.AlignRight
        text: qsTr("Done")
        onClicked: root.done()
    }
}
