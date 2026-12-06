import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// keybr's typing test settings screen (SettingsScreen.tsx) as the gear's
// popup: a Text tab for the text source and a Typing tab for the typing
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

    component Name: Text {
        color: win.nameColor
        font.pixelSize: Math.round(1.2 * win.rem)
        wrapMode: Text.WordWrap
    }
    component Help: Text {
        Layout.fillWidth: true
        color: win.nameColor
        font.pixelSize: Math.round(win.rem)
        wrapMode: Text.WordWrap
    }
    component Legend: Text {
        color: win.valueColor
        font.pixelSize: Math.round(1.4 * win.rem)
        font.bold: true
    }
    component Combo: ComboBox {
        id: combo
        property var entries: []
        property string current
        signal picked(string id)
        focusPolicy: Qt.NoFocus
        Material.roundedScale: theme.radius
        Layout.preferredWidth: 18 * win.rem
        font.pixelSize: Math.round(1.1 * win.rem)
        implicitHeight: 2.8 * win.rem
        topPadding: 0
        bottomPadding: 0
        model: entries
        textRole: "name"
        currentIndex: root.indexOf(entries, current)
        onActivated: index => picked(entries[index].id)
    }
    component Check: CheckBox {
        id: check
        required property string key
        focusPolicy: Qt.NoFocus
        checked: root.prefs[key]
        font.pixelSize: Math.round(1.2 * win.rem)
        onToggled: settings.set(key, checked)
    }

    TabBar {
        id: tabs
        objectName: "settingsTabs"
        Layout.fillWidth: true
        focusPolicy: Qt.NoFocus
        Material.roundedScale: theme.radius
        TabButton { text: qsTr("Text"); focusPolicy: Qt.NoFocus; font.pixelSize: Math.round(1.2 * win.rem) }
        TabButton { text: qsTr("Typing"); focusPolicy: Qt.NoFocus; font.pixelSize: Math.round(1.2 * win.rem) }
    }

    StackLayout {
        Layout.fillWidth: true
        currentIndex: tabs.currentIndex

        // TextGeneratorSettings.tsx and its common words, pseudo words and book panels.
        ColumnLayout {
            spacing: 0.8 * win.rem

            Legend { text: qsTr("Text Settings") }
            Help { text: qsTr("Choose what text to type in the test.") }
            Flow {
                Layout.fillWidth: true
                spacing: win.rem
                Repeater {
                    model: root.sources
                    delegate: RadioButton {
                        required property var modelData
                        objectName: "source." + modelData.id
                        text: modelData.name
                        focusPolicy: Qt.NoFocus
                        font.pixelSize: Math.round(1.2 * win.rem)
                        checked: root.source === modelData.id
                        onToggled: settings.set("typingTest.textSource.type", modelData.id)
                    }
                }
            }

            Legend {
                text: root.source === "commonwords" ? qsTr("Common words")
                    : root.source === "pseudowords" ? qsTr("Pseudo words")
                    : root.source === "book" ? qsTr("Book paragraphs") : qsTr("Quotes")
            }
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
                Slider {
                    objectName: "wordListSize"
                    Layout.preferredWidth: 16 * win.rem
                    focusPolicy: Qt.NoFocus
                    from: 10
                    to: 1000
                    stepSize: 1
                    value: root.prefs["typingTest.wordList.wordListSize"]
                    onMoved: settings.set("typingTest.wordList.wordListSize", Math.round(value))
                }
                Name { text: root.number(root.prefs["typingTest.wordList.wordListSize"], 0) }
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
                Slider {
                    objectName: "paragraphIndex"
                    Layout.preferredWidth: 16 * win.rem
                    focusPolicy: Qt.NoFocus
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
                Text {
                    Layout.fillWidth: true
                    text: root.info.alphabet ?? ""
                    color: win.valueColor
                    font.family: win.monoFamily
                    font.pixelSize: Math.round(1.2 * win.rem)
                    wrapMode: Text.WrapAnywhere
                }
            }

            // The word list, an example or the paragraph, as upstream's preview.
            ScrollView {
                objectName: "preview"
                Layout.fillWidth: true
                Layout.preferredHeight: 8 * win.rem
                visible: (root.info.text ?? "") !== ""
                TextArea {
                    readOnly: true
                    focusPolicy: Qt.NoFocus
                    text: root.info.text ?? ""
                    wrapMode: Text.WordWrap
                    color: win.valueColor
                    font.pixelSize: Math.round(win.rem)
                    background: Rectangle { color: "transparent"; border.color: win.separatorColor; radius: theme.radius }
                }
            }

            RowLayout {
                visible: root.source === "commonwords"
                spacing: 2 * win.rem
                Name { text: qsTr("Unique words:") }
                Text {
                    text: root.number(root.info.wordCount ?? 0, 0)
                    color: win.valueColor
                    font.pixelSize: Math.round(1.2 * win.rem)
                }
                Name { text: qsTr("Average word length:") }
                Text {
                    text: root.number(root.info.avgWordLength ?? 0, 2)
                    color: win.valueColor
                    font.pixelSize: Math.round(1.2 * win.rem)
                }
            }
        }

        // TypingSettings.tsx.
        ColumnLayout {
            spacing: 0.4 * win.rem

            Legend { text: qsTr("Typing options") }
            Help { text: qsTr("These are the typing assists which help your preserve your concentration and keep the flow by automatically correcting your errors.") }
            Check { objectName: "textInput.stopOnError"; key: "textInput.stopOnError"; text: qsTr("Stop cursor on error") }
            Help { text: qsTr("If enabled, the text cursor stops advancing until the right key is pressed at the current position. If disabled, all errors will be accumulated in the text input field and must be cleared with the delete key.") }
            Check { objectName: "textInput.forgiveErrors"; key: "textInput.forgiveErrors"; text: qsTr("Forgive errors") }
            Help { text: qsTr("If enabled, the text input field will forgive some kinds of errors by automatically fixing them. These are errors such as typing a wrong character or skipping a character.") }
            Check { objectName: "textInput.spaceSkipsWords"; key: "textInput.spaceSkipsWords"; text: qsTr("Space skips words") }
            Help { text: qsTr("If enabled, pressing the space key in the middle of a word will skip the remaining characters of the word and position cursor at the beginning of the next word.") }

            Legend { Layout.topMargin: win.rem; text: qsTr("Text appearance") }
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

    Button {
        objectName: "doneButton"
        Layout.alignment: Qt.AlignRight
        text: qsTr("Done")
        highlighted: true
        focusPolicy: Qt.NoFocus
        Material.roundedScale: theme.radius
        onClicked: root.done()
        contentItem: Label {
            text: parent.text.toUpperCase()
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: theme.accentForeground
            font.pixelSize: Math.round(1.1 * win.rem)
        }
        // keybr's accent button, drawn here because a highlighted Material
        // button takes its fill from the style, not the theme.
        background: Rectangle {
            implicitWidth: 8 * win.rem
            implicitHeight: 2.2 * win.rem
            color: parent.down ? Qt.darker(theme.accent, 1.2) : parent.hovered ? Qt.lighter(theme.accent, 1.12) : theme.accent
            radius: Math.min(4, theme.radius)
        }
    }
}
