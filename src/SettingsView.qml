import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Omakeybr

// keybr's settings screen as one scrollable page: lessons, typing, keyboard,
// sounds and the data the app keeps. A change applies at once, as in the
// rest of the app, so there is nothing to confirm except what cannot be undone.
FocusScope {
    id: root

    // Characters per minute to the chosen unit, and the unit's name.
    property real speedFactor: 0.2
    property string speedUnit: "wpm"

    readonly property var v: settings.values
    readonly property string lessonType: v["lesson.type"]
    readonly property bool soundsOn: v["textInput.playSounds"] !== "none"
    readonly property color secondary: Qt.alpha(theme.foreground, 0.55)

    function speedText(cpm) {
        const x = cpm * speedFactor
        return qsTr("%1 %2").arg(x.toLocaleString(Qt.locale(), 'f', x < 10 ? 1 : 0)).arg(speedUnit)
    }

    function outcomeText(o) {
        if (o.kind === "failure")
            return o.error
        if (o.kind === "import") {
            if (o.error)
                return qsTr("Import failed: %1").arg(o.error)
            if (o.added === 0 && o.skipped === 0)
                return qsTr("The file holds no results.")
            if (o.added === 0)
                return qsTr("Nothing new: %Ln results were already stored.", "", o.skipped)
            const added = qsTr("%Ln results added.", "", o.added)
            return o.skipped > 0 ? added + " " + qsTr("%Ln results were already stored.", "", o.skipped) : added
        }
        if (o.kind === "export")
            return o.error ? qsTr("Export failed: %1").arg(o.error) : qsTr("%Ln results exported to %1.", "", o.count).arg(o.path)
        return ""
    }

    // Lets the offscreen harness and the tests look further down the page.
    function scrollTo(y) { page.contentY = Math.max(0, Math.min(y, page.contentHeight - page.height)) }

    // Building blocks. They read the settings themselves, because an inline
    // component does not see the ids of the file around it.
    component Heading: ColumnLayout {
        id: heading
        property alias text: title.text
        Layout.fillWidth: true
        Layout.topMargin: 28
        spacing: 6
        Label {
            id: title
            font.pixelSize: 22
            font.bold: true
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: theme.colors.selection
        }
    }

    component Legend: Label {
        Layout.topMargin: 10
        font.bold: true
        font.pixelSize: 15
        color: root.secondary
    }

    // The explanation under a control, which "Explain settings" hides.
    component Help: Label {
        Layout.fillWidth: true
        Layout.bottomMargin: 6
        visible: root.v["prefs.settings.explain"]
        wrapMode: Text.WordWrap
        font.pixelSize: 12
        color: root.secondary
        linkColor: theme.accent
        onLinkActivated: link => Qt.openUrlExternally(link)
    }

    component FieldRow: RowLayout {
        id: fieldRow
        property string label
        default property alias content: slot.data
        Layout.fillWidth: true
        spacing: 12
        Label {
            text: fieldRow.label
            visible: fieldRow.label !== ""
            Layout.preferredWidth: 220
            Layout.alignment: Qt.AlignVCenter
            wrapMode: Text.WordWrap
        }
        RowLayout {
            id: slot
            Layout.fillWidth: true
            spacing: 8
        }
    }

    component Check: CheckBox {
        property string key
        objectName: key
        checked: root.v[key]
        onToggled: settings.set(key, checked)
        leftPadding: 0
        Material.roundedScale: theme.radius
    }

    // One radio button per entry of a {id, name} list, for the setting `key`.
    component Radios: Flow {
        id: radios
        property string key
        property var entries: []
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: radios.entries
            delegate: RadioButton {
                required property var modelData
                objectName: radios.key + ":" + modelData.id
                text: modelData.name
                checked: root.v[radios.key] === modelData.id
                onClicked: settings.set(radios.key, modelData.id)
                leftPadding: 0
                rightPadding: 12
                Material.roundedScale: theme.radius
            }
        }
    }

    // A drop-down over a {id, name} list. `picked` says what the user chose;
    // what shows follows `current`, so a refused choice shows as it was.
    component Combo: ComboBox {
        id: combo
        property var entries: []
        property string current
        signal picked(string id)
        function indexOfCurrent() {
            for (let i = 0; i < entries.length; ++i)
                if (entries[i].id === current)
                    return i
            return -1
        }
        Layout.preferredWidth: 320
        model: entries
        textRole: "name"
        currentIndex: indexOfCurrent()
        onActivated: index => picked(entries[index].id)
        Material.roundedScale: theme.radius
    }

    // A number setting on a slider. `factor` turns the stored value into the
    // slider's (0.01 stored is 1 shown, with a factor of 100).
    component SliderField: RowLayout {
        id: field
        property string key
        property real factor: 1
        property real from: 0
        property real to: 100
        property real step: 1
        property string valueText
        spacing: 8
        Slider {
            id: slider
            objectName: field.key
            Layout.preferredWidth: 220
            from: field.from
            to: field.to
            stepSize: field.step
            value: Math.round(root.v[field.key] * field.factor)
            onMoved: settings.set(field.key, value / field.factor)
        }
        Label {
            text: field.valueText
            visible: field.valueText !== ""
        }
    }

    component Confirm: Dialog {
        id: confirm
        property string message
        property string acceptText
        signal confirmed
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        // Dismissing the question, with Escape or a click outside, answers no.
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        header: Label {
            text: confirm.title
            font.bold: true
            font.pixelSize: 18
            leftPadding: 24
            rightPadding: 24
            topPadding: 24
        }
        contentItem: Label {
            text: confirm.message
            wrapMode: Text.WordWrap
            width: 400
        }
        footer: DialogButtonBox {
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
            LayoutMirroring.childrenInherit: true
            background: Item {}
            Button {
                text: qsTr("Cancel")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                Material.roundedScale: theme.radius
            }
            Button {
                objectName: "confirmAccept"
                text: confirm.acceptText
                flat: true
                Material.foreground: theme.colors.red
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
                Material.roundedScale: theme.radius
            }
        }
        onAccepted: confirmed()
    }

    // Shared lesson options, each with its explanation.
    component TargetSpeed: ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        FieldRow {
            label: qsTr("Target typing speed:")
            SliderField {
                key: "lesson.targetSpeed"
                from: 75
                to: 750
                valueText: root.speedText(root.v["lesson.targetSpeed"])
            }
            // Steps to the next multiple of five characters per minute, as keybr's buttons do.
            Button {
                objectName: "targetSpeedDown"
                text: "−"
                flat: true
                implicitWidth: 40
                enabled: root.v["lesson.targetSpeed"] > 75
                onClicked: settings.set("lesson.targetSpeed", Math.ceil(root.v["lesson.targetSpeed"] / 5) * 5 - 5)
                Material.roundedScale: theme.radius
            }
            Button {
                objectName: "targetSpeedUp"
                text: "+"
                flat: true
                implicitWidth: 40
                enabled: root.v["lesson.targetSpeed"] < 750
                onClicked: settings.set("lesson.targetSpeed", Math.floor(root.v["lesson.targetSpeed"] / 5) * 5 + 5)
                Material.roundedScale: theme.radius
            }
        }
        Help { text: qsTr("The target speed is used to measure the confidence level and the color of a letter. The closer to the target speed, the greener. In the guided mode a letter is only unlocked when you pass a target speed threshold. When you unlock all letters, you can increase the target speed to go back to the learning mode and unlock the letters again, this time with a higher speed threshold. We recommend to increase the target speed in modest steps only when you have all letters above the target speed.") }
    }

    component RepeatWords: ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        FieldRow {
            label: qsTr("Repeat each word:")
            SliderField {
                key: "lesson.repeatWords"
                from: 1
                to: 10
                valueText: Math.round(root.v["lesson.repeatWords"]).toLocaleString(Qt.locale(), 'f', 0)
            }
        }
        Help { text: qsTr("Repeat each word a number of times. Type a word for the first time to develop your muscle memory. Typing the same word consecutively should be easier.") }
    }

    component Mangling: ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        FieldRow {
            label: qsTr("Add capital letters:")
            SliderField {
                key: "lesson.capitals"
                factor: 100
                valueText: qsTr("%1%").arg(Math.round(root.v["lesson.capitals"] * 100).toLocaleString(Qt.locale(), 'f', 0))
            }
        }
        Help { text: qsTr("Adjust the amount of capital letters added to the lesson text. Use this option to practice typing the capital letters. We recommend to increase this value only if you have all letters above the target speed.") }
        FieldRow {
            label: qsTr("Add punctuation characters:")
            SliderField {
                key: "lesson.punctuators"
                factor: 100
                valueText: qsTr("%1%").arg(Math.round(root.v["lesson.punctuators"] * 100).toLocaleString(Qt.locale(), 'f', 0))
            }
        }
        Help { text: qsTr("Adjust the amount of basic punctuation characters added to the lesson text. Use this option to practice typing the punctuation characters. We recommend to increase this value only if you have all letters above the target speed.") }
    }

    component LessonLength: ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        FieldRow {
            label: qsTr("Add words to lessons:")
            SliderField {
                key: "lesson.length"
                factor: 100
                from: 1
                valueText: qsTr("%1%").arg(Math.max(1, Math.round(root.v["lesson.length"] * 100)).toLocaleString(Qt.locale(), 'f', 0))
            }
        }
        Help { text: qsTr("Adjust the number of words in the lesson text. Making lessons longer can improve your learning.") }
    }

    component TextProcessing: ColumnLayout {
        id: processing
        property string prefix
        Layout.fillWidth: true
        spacing: 0
        RowLayout {
            spacing: 16
            Check {
                key: processing.prefix + ".lettersOnly"
                text: qsTr("Remove punctuation characters")
            }
            Check {
                key: processing.prefix + ".lowercase"
                text: qsTr("Transform to lowercase")
            }
        }
        Help { text: qsTr("Remove punctuation from the text to make it simpler to type, or transform all text to lower case.") }
    }

    Flickable {
        id: page
        objectName: "settingsPage"
        anchors.fill: parent
        contentWidth: width
        contentHeight: column.implicitHeight + 64
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: column
            x: Math.max(24, (page.width - width) / 2)
            y: 16
            width: Math.min(page.width - 48, 780)
            spacing: 6

            Button {
                objectName: "explain"
                flat: true
                leftPadding: 0
                text: (root.v["prefs.settings.explain"] ? "▼ " + qsTr("Hide explanations") : "► " + qsTr("Explain settings"))
                onClicked: settings.set("prefs.settings.explain", !root.v["prefs.settings.explain"])
                Material.roundedScale: theme.radius
            }

            // Lessons.
            Heading { text: qsTr("Lessons") }

            Radios {
                key: "lesson.type"
                entries: catalog.lessonTypes
                Layout.topMargin: 6
            }
            Help {
                text: ({
                    "guided": qsTr("Generate typing lessons with random words using the phonetic rules of your language. The key set is expanded dynamically based on your performance. This mode is for the beginners."),
                    "wordlist": qsTr("Generate typing lessons from the list of the most common words of your language. All keys are included by default. This mode is for the pros."),
                    "books": qsTr("Generate typing lessons from the text of a book. All keys are included by default. This mode is for the pros."),
                    "custom": qsTr("Generate typing lessons from the words of your own custom text. All keys are included by default. This mode is for the pros."),
                    "code": qsTr("Practice punctuation characters that are specific to a programming language syntax."),
                    "numbers": qsTr("Practice numbers only.")
                })[root.lessonType]
            }

            Legend { text: qsTr("Lesson options") }

            // Common words.
            ColumnLayout {
                Layout.fillWidth: true
                visible: root.lessonType === "wordlist"
                spacing: 0
                FieldRow {
                    label: qsTr("Word list size:")
                    SliderField {
                        key: "lesson.wordList.wordListSize"
                        from: 10
                        to: 1000
                        valueText: Math.round(root.v["lesson.wordList.wordListSize"]).toLocaleString(Qt.locale(), 'f', 0)
                    }
                    Check {
                        key: "lesson.wordList.longWordsOnly"
                        text: qsTr("Long words only")
                    }
                }
            }

            // Books.
            ColumnLayout {
                Layout.fillWidth: true
                visible: root.lessonType === "books"
                spacing: 0
                FieldRow {
                    label: qsTr("Book:")
                    Combo {
                        objectName: "lesson.books.book"
                        entries: catalog.books
                        current: root.v["lesson.books.book"]
                        onPicked: id => catalog.setBook(id)
                    }
                }
                FieldRow {
                    label: qsTr("Paragraph:")
                    visible: catalog.paragraphCount > 1
                    SliderField {
                        key: "lesson.books.paragraphIndex"
                        from: 0
                        to: Math.max(1, catalog.paragraphCount - 1)
                        valueText: qsTr("%1 of %2").arg((Math.round(root.v["lesson.books.paragraphIndex"]) + 1).toLocaleString(Qt.locale(), 'f', 0)).arg(catalog.paragraphCount.toLocaleString(Qt.locale(), 'f', 0))
                    }
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    Layout.bottomMargin: 6
                    implicitHeight: paragraph.implicitHeight + 24
                    color: theme.colors.selection
                    radius: theme.radius
                    visible: catalog.paragraphPreview !== ""
                    Label {
                        id: paragraph
                        objectName: "paragraphPreview"
                        anchors.fill: parent
                        anchors.margins: 12
                        text: catalog.paragraphPreview
                        wrapMode: Text.WordWrap
                        font.pixelSize: 13
                    }
                }
                TextProcessing { prefix: "lesson.books" }
            }

            // Custom text.
            ColumnLayout {
                Layout.fillWidth: true
                visible: root.lessonType === "custom"
                spacing: 6
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Label {
                        text: qsTr("Examples:")
                        color: root.secondary
                    }
                    Repeater {
                        model: catalog.customExamples
                        delegate: Label {
                            required property var modelData
                            text: modelData.title
                            color: theme.accent
                            font.underline: exampleHover.hovered
                            HoverHandler { id: exampleHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: settings.set("lesson.customText.content", modelData.content) }
                        }
                    }
                }
                ScrollView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 160
                    TextArea {
                        id: customText
                        objectName: "lesson.customText.content"
                        placeholderText: qsTr("Custom text")
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                        text: root.v["lesson.customText.content"]
                        // A lesson is made from every committed text, so wait for a pause in typing.
                        onTextChanged: {
                            if (length > 10000)
                                remove(10000, length)
                            commit.restart()
                        }
                        onActiveFocusChanged: if (!activeFocus) commit.triggered()
                        Material.roundedScale: theme.radius
                        Timer {
                            id: commit
                            interval: 400
                            onTriggered: settings.set("lesson.customText.content", customText.text)
                        }
                        Connections {
                            target: settings
                            function onChanged(key) {
                                // An example or a reset replaces what the editor holds.
                                if (key === "lesson.customText.content" && customText.text !== settings.get(key))
                                    customText.text = settings.get(key)
                            }
                        }
                    }
                }
                Label {
                    text: qsTr("%1 of %2").arg(customText.length.toLocaleString(Qt.locale(), 'f', 0)).arg((10000).toLocaleString(Qt.locale(), 'f', 0))
                    font.pixelSize: 12
                    color: root.secondary
                }
                TextProcessing { prefix: "lesson.customText" }
                Check {
                    key: "lesson.customText.randomize"
                    text: qsTr("Shuffle words")
                }
                Help { text: qsTr("Put words from the custom text in a random order.") }
            }

            // Source code.
            ColumnLayout {
                Layout.fillWidth: true
                visible: root.lessonType === "code"
                spacing: 0
                FieldRow {
                    label: qsTr("Syntax:")
                    Combo {
                        objectName: "lesson.code.syntax"
                        entries: catalog.syntaxes
                        current: root.v["lesson.code.syntax"]
                        onPicked: id => settings.set("lesson.code.syntax", id)
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 12
                    Repeater {
                        model: catalog.syntaxFlags
                        delegate: CheckBox {
                            required property string modelData
                            objectName: "flag:" + modelData
                            // The flags are the grammar's own words, so they stay as they are.
                            text: modelData
                            checked: root.v["lesson.code.flags"].indexOf(modelData) >= 0
                            onToggled: {
                                const flags = root.v["lesson.code.flags"].filter(f => f !== modelData)
                                if (checked)
                                    flags.push(modelData)
                                settings.set("lesson.code.flags", flags)
                            }
                            leftPadding: 0
                            Material.roundedScale: theme.radius
                        }
                    }
                }
                Help { text: qsTr("Generate lessons that resemble the specified programming language syntax.") }
            }

            // Numbers.
            ColumnLayout {
                Layout.fillWidth: true
                visible: root.lessonType === "numbers"
                spacing: 0
                Check {
                    key: "lesson.numbers.benford"
                    text: qsTr("Benford’s law")
                }
                Help { text: qsTr("<a href=\"https://en.wikipedia.org/wiki/Benford's_law\">Benford’s law</a> is an observation that in many real-life numerical data sets, the leading digit is likely to be small.") }
            }

            // Options of several lesson types.
            TargetSpeed { visible: ["guided", "wordlist", "books", "custom"].indexOf(root.lessonType) >= 0 }

            ColumnLayout {
                Layout.fillWidth: true
                visible: root.lessonType === "guided"
                spacing: 0
                FieldRow {
                    label: qsTr("Unlock a next key only when:")
                    Check {
                        key: "lesson.guided.recoverKeys"
                        text: qsTr("The previous keys are also above the target speed")
                    }
                }
                Help { text: qsTr("When you focus on a new key, it is very likely that the speed of previous keys will decrease. If this option is disabled, you unlock a new key by raising only the focused key above the target speed. If this option is enabled, you will have to raise the focused key and all the previous keys above the target speed. This will make unlocking new keys harder. However, this will also make forgetting old keys harder.") }
                Check {
                    key: "lesson.guided.keyboardOrder"
                    text: qsTr("Sort letters in the order of keyboard keys")
                }
                Help { text: qsTr("Sort letters in such a way that the letters from the home row come first, then the letters from the top row, and finally all the remaining letters. Home row is the row with the CapsLock key. Top row is the row with the Tab key. It is easier and faster to type when your fingers do not need to move away from the home row. This feature works best with optimized layouts, like Dvorak or Colemak. In the Qwerty layout, the only vowel on the home row is A, so it severely limits the choice of words, and the algorithm will use more pseudo-words than usual.") }
                Check {
                    key: "lesson.guided.naturalWords"
                    text: qsTr("Prefer natural words")
                }
                Help { text: qsTr("Use the dictionary words as much as possible, and if not many such words are available, then use computer-generated pseudo-words. Natural words might be easier to type. Pseudo-words offer a much greater variety of letter combinations. If this option is enabled, you will see more pseudo-words in the beginning, when the letter list is short. However, as you unlock few more letters, there is a good chance that only the dictionary words will be used.") }
            }

            RepeatWords { visible: root.lessonType === "guided" || root.lessonType === "wordlist" }

            ColumnLayout {
                Layout.fillWidth: true
                visible: root.lessonType === "guided"
                spacing: 0
                FieldRow {
                    label: qsTr("Unlock more letters:")
                    SliderField {
                        key: "lesson.guided.alphabetSize"
                        factor: 100
                        from: 1
                        valueText: qsTr("%1%").arg(Math.max(1, Math.round(root.v["lesson.guided.alphabetSize"] * 100)).toLocaleString(Qt.locale(), 'f', 0))
                    }
                }
                Help { text: qsTr("Manually unlock the remaining letters. Use this option if want a greater variety of words. We recommend using this option sparingly and stick to the algorithm to unlock letters for you.") }
            }

            Mangling { visible: root.lessonType === "guided" || root.lessonType === "wordlist" }
            LessonLength { visible: ["guided", "wordlist", "books", "custom"].indexOf(root.lessonType) >= 0 }

            Legend { text: qsTr("Daily goal") }
            FieldRow {
                label: qsTr("Daily goal:")
                SliderField {
                    key: "lesson.dailyGoal"
                    from: 0
                    to: 120
                    step: 5
                    valueText: root.v["lesson.dailyGoal"] === 0 ? qsTr("Not set") : qsTr("%Ln minutes", "", Math.round(root.v["lesson.dailyGoal"]))
                }
            }
            Help { text: qsTr("Set the time you want to spend on the exercises daily. It is a simple reminder which does not limit you in any way. You can stop practicing whenever you want.") }

            // Typing.
            Heading { text: qsTr("Typing") }

            Legend { text: qsTr("Typing options") }
            Help { text: qsTr("These are the typing assists which help your preserve your concentration and keep the flow by automatically correcting your errors.") }
            Check {
                key: "textInput.stopOnError"
                text: qsTr("Stop cursor on error")
            }
            Help { text: qsTr("If enabled, the text cursor stops advancing until the right key is pressed at the current position. If disabled, all errors will be accumulated in the text input field and must be cleared with the delete key.") }
            Check {
                key: "textInput.forgiveErrors"
                text: qsTr("Forgive errors")
            }
            Help { text: qsTr("If enabled, the text input field will forgive some kinds of errors by automatically fixing them. These are errors such as typing a wrong character or skipping a character.") }
            Check {
                key: "textInput.spaceSkipsWords"
                text: qsTr("Space skips words")
            }
            Help { text: qsTr("If enabled, pressing the space key in the middle of a word will skip the remaining characters of the word and position cursor at the beginning of the next word.") }

            Legend { text: qsTr("Text appearance") }
            FieldRow {
                label: qsTr("Whitespace:")
                Radios { key: "textDisplay.whitespaceStyle"; entries: catalog.whitespaceStyles }
            }
            FieldRow {
                label: qsTr("Cursor shape:")
                Radios { key: "textDisplay.caretShapeStyle"; entries: catalog.caretShapes }
            }
            FieldRow {
                label: qsTr("Cursor movement:")
                Radios { key: "textDisplay.caretMovementStyle"; entries: catalog.caretMovements }
            }
            FieldRow {
                label: qsTr("Practice view:")
                Radios { key: "prefs.practice.view"; entries: catalog.practiceViews }
            }

            Legend { text: qsTr("Interface options") }
            FieldRow {
                label: qsTr("Measure typing speed in:")
                Combo {
                    objectName: "ui.speedUnit"
                    Layout.preferredWidth: 260
                    entries: catalog.speedUnits
                    current: root.v["ui.speedUnit"]
                    onPicked: id => settings.set("ui.speedUnit", id)
                }
            }
            Help { text: qsTr("For the purpose of typing measurement, each word is standardized to be five characters or keystrokes in English, including spaces and punctuation.") }

            // Keyboard.
            Heading { text: qsTr("Keyboard") }

            Legend { text: qsTr("Options") }
            FieldRow {
                label: qsTr("Language:")
                Combo {
                    objectName: "keyboard.language"
                    entries: catalog.languages
                    current: catalog.languageId
                    onPicked: id => catalog.setLanguage(id)
                }
            }
            FieldRow {
                label: qsTr("Layout:")
                Combo {
                    objectName: "keyboard.layout"
                    entries: catalog.layouts
                    current: catalog.layoutId
                    onPicked: id => catalog.setLayout(id)
                }
            }
            CheckBox {
                objectName: "emulateForward"
                text: qsTr("Emulate layout")
                enabled: catalog.layoutEmulates
                Material.roundedScale: theme.radius
                checked: root.v["keyboard.emulation"] === "forward"
                onToggled: settings.set("keyboard.emulation", checked ? "forward" : "none")
            }
            Help { text: qsTr("Keyboard emulation ignores the keyboard layout configured in your system and allows you to practice the selected keyboard regardless of how your system is configured. It is more convenient to keep the emulation option enabled. If the above option is disabled (greyed out), this means the layout cannot be emulated (mainly for layouts which use dead keys).") }
            CheckBox {
                objectName: "emulateReverse"
                text: qsTr("Keyboard hardware emulates layout")
                enabled: catalog.layoutEmulates
                Material.roundedScale: theme.radius
                checked: root.v["keyboard.emulation"] === "reverse"
                onToggled: settings.set("keyboard.emulation", checked ? "reverse" : "none")
            }
            Help { text: qsTr("Use this option if you have a hardware layout switcher on your keyboard, and you see that incorrect keys are highlighted on the virtual keyboard.") }

            Legend { text: qsTr("Preview") }
            KeyboardView {
                id: keyboardPreview
                objectName: "keyboardPreview"
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Math.min(parent.width, 780)
                Layout.preferredHeight: implicitHeight
                layoutId: catalog.layoutId
                geometryId: catalog.geometryId
                zonesId: catalog.zonesId
                // The pointer walks through the language's letters, so the colors and
                // the highlight are both on show.
                property int pointerIndex: 0
                nextCodePoint: root.v["keyboard.pointers"] && catalog.exampleLetters.length > 0
                               ? catalog.exampleLetters[pointerIndex % catalog.exampleLetters.length] : 0
                showZones: root.v["keyboard.colors"]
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
                Timer {
                    interval: 1000
                    repeat: true
                    // Only while it can be seen.
                    running: root.visible && root.v["keyboard.pointers"] && root.Window.active
                    onTriggered: keyboardPreview.pointerIndex++
                }
            }
            FieldRow {
                label: qsTr("Geometry:")
                Combo {
                    objectName: "keyboard.geometry"
                    entries: catalog.geometries
                    current: catalog.geometryId
                    onPicked: id => catalog.setGeometry(id)
                }
            }
            FieldRow {
                label: qsTr("Zones:")
                visible: catalog.zones.length > 0
                Combo {
                    objectName: "keyboard.zones"
                    Layout.preferredWidth: 260
                    entries: catalog.zones
                    current: catalog.zonesId
                    onPicked: id => catalog.setZones(id)
                }
            }
            Check {
                key: "keyboard.colors"
                text: qsTr("Colored keys")
            }
            Help { text: qsTr("Show color coding of the keyboard zones. Use this option to learn which finger to use to press a key.") }
            Check {
                key: "keyboard.pointers"
                text: qsTr("Highlight keys")
            }
            Help { text: qsTr("Highlight a key that must to be pressed next. Use this option to quickly find the position of a key if you don’t know the keyboard layout well.") }

            // Sounds.
            Heading { text: qsTr("Sounds") }

            FieldRow {
                label: qsTr("Play sounds:")
                Radios { key: "textInput.playSounds"; entries: catalog.playSoundsModes }
            }
            FieldRow {
                label: qsTr("Sound theme:")
                enabled: root.soundsOn
                Combo {
                    objectName: "textInput.soundTheme"
                    Layout.preferredWidth: 260
                    entries: catalog.soundThemes
                    current: root.v["textInput.soundTheme"]
                    onPicked: id => settings.set("textInput.soundTheme", id)
                }
                Button {
                    objectName: "soundPreview"
                    text: qsTr("Play")
                    flat: true
                    Material.foreground: theme.accent
                    onClicked: preview.click()
                    Material.roundedScale: theme.radius
                }
            }
            FieldRow {
                label: qsTr("Volume:")
                enabled: root.soundsOn
                SliderField {
                    key: "textInput.soundVolume"
                    factor: 100
                    valueText: qsTr("%1%").arg(Math.round(root.v["textInput.soundVolume"] * 100).toLocaleString(Qt.locale(), 'f', 0))
                }
            }

            // Qt Multimedia starts only while sounds are on, as in the practice view.
            Loader {
                id: preview
                active: root.soundsOn
                // Untyped, so that it needs no more than a play() to sound.
                property var player: item
                function click() { if (player) player.play(0) }
                sourceComponent: SoundPlayer {
                    soundTheme: root.v["textInput.soundTheme"]
                    volume: root.v["textInput.soundVolume"]
                    mode: "all"
                }
            }
            // A new theme needs a moment to load its samples before it can sound.
            Timer {
                id: previewDelay
                interval: 80
                onTriggered: preview.click()
            }
            Connections {
                target: settings
                function onChanged(key) {
                    if (key === "textInput.soundTheme" || key === "textInput.playSounds")
                        previewDelay.restart()
                }
            }

            // Data.
            Heading { text: qsTr("Data") }

            // A damaged results file is left alone until the user decides.
            Rectangle {
                objectName: "corruptNotice"
                Layout.fillWidth: true
                Layout.topMargin: 8
                visible: store.error !== ""
                implicitHeight: corrupt.implicitHeight + 24
                color: Qt.alpha(theme.colors.red, 0.15)
                border.color: theme.colors.red
                radius: theme.radius
                ColumnLayout {
                    id: corrupt
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        font.bold: true
                        text: qsTr("The file with your results is damaged.")
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("Nothing is written to it and nothing is deleted, so no lesson is saved for now. You can move it aside, to a file next to it that ends in .corrupt, and start with an empty history.")
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WrapAnywhere
                        font.pixelSize: 12
                        color: root.secondary
                        text: store.error
                    }
                    Button {
                        objectName: "discardCorrupt"
                        text: qsTr("Move it aside")
                        Material.roundedScale: theme.radius
                        onClicked: discardDialog.open()
                    }
                }
            }

            Label {
                objectName: "resultCount"
                Layout.topMargin: 8
                text: qsTr("%Ln results stored", "", store.count)
            }
            RowLayout {
                spacing: 8
                Button {
                    objectName: "importResults"
                    text: qsTr("Import results")
                    enabled: !transfer.busy
                    onClicked: transfer.importResults()
                    Material.roundedScale: theme.radius
                }
                Button {
                    objectName: "exportResults"
                    text: qsTr("Export results")
                    enabled: !transfer.busy && store.count > 0 && store.error === ""
                    onClicked: transfer.exportResults()
                    Material.roundedScale: theme.radius
                }
            }
            Label {
                objectName: "transferOutcome"
                Layout.fillWidth: true
                visible: text !== ""
                wrapMode: Text.WordWrap
                text: root.outcomeText(transfer.outcome)
                color: transfer.outcome.error ? theme.colors.red : theme.colors.green
            }
            Help { text: qsTr("Results are kept in the format keybr.com exports, so the file from your profile page there imports here, and the file written here imports there. Results already stored are skipped.") }

            Button {
                objectName: "resetSettings"
                Layout.topMargin: 12
                text: qsTr("Reset settings")
                Material.roundedScale: theme.radius
                onClicked: resetDialog.open()
            }
            Help { text: qsTr("Set every setting back to its default. Your results are kept.") }
        }
    }

    Confirm {
        id: resetDialog
        objectName: "resetDialog"
        title: qsTr("Reset settings?")
        message: qsTr("Every setting returns to its default. Your results are kept.")
        acceptText: qsTr("Reset")
        onConfirmed: settings.reset()
        onClosed: root.forceActiveFocus()
    }

    Confirm {
        id: discardDialog
        objectName: "discardDialog"
        title: qsTr("Move the damaged file aside?")
        message: qsTr("The file is renamed with .corrupt added to its name and an empty history starts. Nothing is deleted.")
        acceptText: qsTr("Move it aside")
        onConfirmed: transfer.discardCorrupt()
        onClosed: root.forceActiveFocus()
    }
}
