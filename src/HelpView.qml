import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Omakeybr

// keybr's help page (page-help): what touch typing is, how the lessons are
// built, and what the key indicators mean, followed by the shortcuts of this
// app. The links to example profiles are left out; they need keybr's server.
ArticlePage {
    id: root

    // [{ keys, action }], as Main.qml lists them for the shortcuts popup.
    property var shortcuts: []

    readonly property color okColor: theme.colors.green || "#60d788"
    readonly property color badColor: theme.colors.red || "#cc0000"

    // The letters of English by falling frequency, the order in which the
    // algorithm unlocks them (examples.ts); the first few are in use.
    readonly property string letterOrder: "enitrlsauodychgmpbkvwfzxqj"

    // One key indicator (keybr-lesson-ui Key.tsx and styles.module.less):
    // red to green by confidence once measured, otherwise the background
    // darkened by 5%, crossed out by a hairline while not yet included, and
    // the focused key outlined by 1px outside the square.
    component KeyBox: Rectangle {
        id: box
        property string label: "?"
        property bool included: true
        property real confidence: -1
        property bool focused: false
        property bool forced: false
        readonly property bool calibrated: included && confidence >= 0
        width: Math.round(1.5 * root.u)
        height: width
        color: calibrated ? win.mix(root.badColor, root.okColor, Math.max(0, Math.min(1, confidence)))
             : win.darken(theme.background, 0.05)
        z: focused ? 1 : 0
        Rectangle {
            visible: box.focused && box.included && !box.forced
            anchors.fill: parent
            anchors.margins: -1
            color: "transparent"
            border.width: 1
            border.color: win.nameColor
        }
        Canvas {
            visible: !box.included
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
            text: box.label
            font.family: win.monoFamily
            font.pixelSize: Math.round(root.u)
            font.underline: box.forced && box.included
            color: win.valueColor
        }
    }

    // keybr's KeySet of an example lesson (examples.ts): the first
    // `confidences.length` letters are included, the least confident of them
    // below 1 is the focused one, and the rest are not yet included. A
    // confidence of -1 is a key not measured yet.
    component KeySet: Row {
        id: set
        property var confidences: []
        readonly property int focusedIndex: {
            let best = -1
            for (let i = 0; i < confidences.length; ++i)
                if ((confidences[i] < 0 ? 0 : confidences[i]) < 1
                        && (best < 0 || (confidences[i] < 0 ? 0 : confidences[i]) < (confidences[best] < 0 ? 0 : confidences[best])))
                    best = i
            return best
        }
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: root.u
        Layout.bottomMargin: root.u
        spacing: 1
        Repeater {
            model: root.letterOrder.length
            delegate: KeyBox {
                required property int index
                label: root.letterOrder[index].toUpperCase()
                included: index < set.confidences.length
                confidence: included ? set.confidences[index] : -1
                focused: included && index === set.focusedIndex
            }
        }
    }

    // keybr's StaticText of an example.
    component Sample: Label {
        Layout.fillWidth: true
        Layout.topMargin: root.u
        Layout.bottomMargin: root.u
        wrapMode: Text.WordWrap
        color: win.valueColor
        // keybr shows the spaces of a sample as dots, at its 2rem text size. The
        // zero-width space after each dot gives the line a place to break.
        font.family: win.monoFamily
        lineHeightMode: Text.FixedHeight
        lineHeight: Math.round(2.4 * root.u)
        font.pixelSize: Math.round(2 * root.u)
    }

    // keybr's lesson rule: a numbered disc on a hairline running down the
    // left, the title, an indicator row, a sample text and the explanation.
    component Rule: Item {
        id: rule
        property int number
        property string title
        property var confidences: []
        property string sample
        property string body
        Layout.fillWidth: true
        Layout.leftMargin: root.u
        // HelpApp.module.less: 1.6rem above the heading and 1rem below the
        // text; inside, margins collapse to 1rem between the parts.
        // Two pixels more for the last lines' leading, as in ArticleText.
        implicitHeight: ruleColumn.implicitHeight + 2.6 * root.u + 2

        Rectangle {
            width: 1
            height: parent.height
            color: win.separatorColor
        }
        Rectangle {
            x: -root.u
            y: 0.6 * root.u + root.u
            width: 2 * root.u
            height: width
            radius: width / 2
            color: win.valueColor
            Label {
                anchors.centerIn: parent
                text: rule.number
                color: theme.background
                font.pixelSize: Math.round(1.2 * root.u)
            }
        }
        ColumnLayout {
            id: ruleColumn
            x: 2 * root.u + 1
            // Pixel offsets measured against keybr's own rendering.
            y: 1.6 * root.u + 1
            width: parent.width - 2 * root.u - 1
            spacing: 0
            ArticleText { kind: "h3"; text: rule.title; Layout.topMargin: 1; Layout.bottomMargin: 0 }
            KeySet { confidences: rule.confidences }
            Sample { text: rule.sample.replace(/ /g, "\u00b7\u200b"); Layout.topMargin: -1 }
            ArticleText { text: rule.body; Layout.topMargin: -1; Layout.bottomMargin: 0 }
        }
    }

    // One row of the legend: the indicator and what it says.
    component Legend: RowLayout {
        property alias text: legendText.text
        property real confidence: -1
        property bool included: true
        property bool focused: false
        property bool forced: false
        Layout.fillWidth: true
        Layout.bottomMargin: 0.3 * root.u
        spacing: 0.5 * root.u
        KeyBox {
            Layout.alignment: Qt.AlignTop
            confidence: parent.confidence
            included: parent.included
            focused: parent.focused
            forced: parent.forced
        }
        Label {
            id: legendText
            Layout.fillWidth: true
            color: win.valueColor
            wrapMode: Text.WordWrap
            lineHeightMode: Text.FixedHeight
            lineHeight: Math.round(1.5 * root.u)
            font.pixelSize: Math.round(root.u)
        }
    }

    // keybr's Figure: a hairline box around a caption and its content.
    component Figure: Item {
        id: figure
        property string caption
        default property alias content: figureBody.data
        Layout.fillWidth: true
        Layout.bottomMargin: root.u
        implicitHeight: figureBody.implicitHeight + 2 * root.u
        Rectangle {
            anchors.fill: parent
            color: "transparent"
            border.color: win.separatorColor
        }
        ColumnLayout {
            id: figureBody
            x: root.u
            y: root.u
            width: parent.width - 2 * root.u
            spacing: root.u
        }
    }

    ArticleText { kind: "h1"; text: qsTr("Learn to type faster") }
    ArticleText { kind: "h2"; text: qsTr("Touch typing") }
    ArticleText {
        text: qsTr("This web application will help you to learn <em>touch typing</em>, which means typing through muscle memory without using your eyesight to find the keys on the keyboard. It can improve your typing speed and accuracy dramatically. The opposite is <em>hunt-and-peck typing</em>, a method of typing in which you look at the keyboard instead of the screen, and use only the index fingers.")
    }

    ArticleText { kind: "h2"; text: qsTr("The teaching method") }
    ArticleText {
        text: qsTr("This application uses a unique approach. It employs statistics and smart algorithms to automatically create typing lessons that match your current skill level. It works by repeating the following cycle:")
    }
    ArticleItem {
        marker: "1."
        text: qsTr("The algorithm generates a list of random words for you, based on your typing skills. Your skill level is measured using the typing statistics collected so far. The words consist of a set of letters selected by the algorithm.")
    }
    ArticleItem {
        marker: "2."
        text: qsTr("You type the given words. You try to make as few mistakes as possible.")
    }
    ArticleItem {
        marker: "3."
        text: qsTr("As you type, the algorithm collects your typing statistics, such as the time-to-type metric for each individual key. At the end, these statistics are used to generate the next list of words for step one.")
        Layout.bottomMargin: root.u
    }
    ArticleText { text: qsTr("At each stage you just type the provided lists of words, and the computer does the rest.") }

    ArticleText { kind: "h2"; text: qsTr("The word generating algorithm") }
    ArticleText {
        text: qsTr("This application generates random but readable and pronounceable words, using the phonetic rules of your native language. These words look almost natural, and often are. Typing sensible text is much easier than repeating random letters, and it helps you remember frequent key combinations. The latest point is crucial. For example, it’s almost impossible for the letter ‘<em>W</em>’ to follow the ‘<em>Z</em>’ in English, and you will never type such a combination in this application. Instead, you will type more common words, such as ‘<em>the</em>’, ‘<em>that</em>’, ‘<em>with</em>’, and so on. Soon you will learn how to type the ‘<em>th</em>’ combo really fast.")
    }
    ArticleText { text: qsTr("The words are generated from the letters which are selected using the following rules.") }

    Rule {
        number: 1
        title: qsTr("The algorithm starts with the initial letters")
        confidences: [-1, -1, -1, -1, -1, -1]
        sample: "teen nien neer nient relier ine neerine elerine neer"
        body: qsTr("When you start practicing for the first time the computer knows nothing about your typing skills, so it uses a small set of the most common letters to generate words such as ‘<em>E</em>’, ‘<em>N</em>’, ‘<em>I</em>’, ‘<em>T</em>’, ‘<em>R</em>’ and ‘<em>L</em>’. All generated words will consist of this small letter set, with the remaining letters being unused. As the statistics for the letters are unknown, the corresponding indicators are gray.")
    }
    Rule {
        number: 2
        title: qsTr("You learn the initial letters")
        confidences: [0.9, 0.6, 0.7, 0.4, 0.5, 0.5]
        sample: "entin entle intell letter rittle ritin tete titient"
        body: qsTr("As you begin to type the generated words, the computer collects your typing statistics. The indicators start to change their colors from red to green. The color red means the typing speed for that individual key is slow, and the color green indicates the opposite. At this stage your goal is to make all the letters green by improving your typing speed. Please note that in this example, letter ‘<em>T</em>’ is highlighted as it has the worst typing speed metric, so it becomes the target letter. The target letter is included in every generated word and this is a crucial piece of information to know. It means that at any given time you are practicing the exact key that gives you the most trouble.")
    }
    Rule {
        number: 3
        title: qsTr("The algorithm adds more letters")
        confidences: [1, 1, 1, 1, 1, 1, -1]
        sample: "less les list res rise ins test tes listree listree"
        body: qsTr("When your typing speed improves, and all the letters finally become green, a new letter ‘<em>S</em>’ is added to the set. The random words will be generated from this new expanded set of letters. Letter ‘<em>S</em>’ is the target letter and appears in every generated word. Again, the indicator color of this letter is gray because its typing statistics are unknown.")
    }
    Rule {
        number: 4
        title: qsTr("You learn additional letters")
        confidences: [1, 0.8, 0.9, 0.7, 0.6, 0.7, 0.3]
        sample: "res ress risin its seen rise ensiste liste its estine"
        body: qsTr("At this step your goal is to make this new letter green, and when this happens, yet another letter is added to the set, and the cycle continues. Realistically speaking, it is very likely that the typing speed of the previous letters will degrade, and you will see that they become red again, as in the example. This is expected, your goal is still the same, to make the new target letter green to unlock the next one.")
    }
    Rule {
        number: 5
        title: qsTr("The cycle repeats")
        confidences: Array.from({ length: root.letterOrder.length }, () => 1)
        sample: qsTr("a list of words with all the letters")
        body: qsTr("If you are persistent enough, sooner or later all the letters will become green. Congratulations, you have achieved your main goal! However, this does not mean that you should stop learning, you can keep going for as long as you wish.")
    }

    ArticleText {
        Layout.topMargin: root.u
        text: qsTr("The precise meaning of each indicator color is given in the following legend.")
    }
    Figure {
        ArticleText {
            Layout.bottomMargin: 0
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("Indicator color coding.")
        }
        Legend {
            text: qsTr("A non-calibrated key with an unknown confidence level. You still have not pressed this key yet.")
        }
        Legend {
            text: qsTr("A calibrated key with the lowest confidence level. The more times you press this key, the more accurate this metric becomes.")
            confidence: 0
        }
        Legend {
            text: qsTr("A calibrated key with the highest confidence level. The more times you press this key, the more accurate this metric becomes.")
            confidence: 1
        }
        Legend {
            text: qsTr("A key with increased frequency. It takes you the most time to find this key so the algorithm chose it to be included in every generated word.")
            confidence: 0.3
            focused: true
        }
        Legend {
            text: qsTr("A key which was manually included in the lessons.")
            forced: true
        }
        Legend {
            text: qsTr("A key which was not yet included in the lessons.")
            included: false
        }
    }

    ArticleText { kind: "h2"; text: qsTr("The right way to use keyboard") }
    ArticleText {
        text: qsTr("Put all your fingers on the home row, the one containing the <em>Caps Lock</em> key. There are small bumps on the keys ‘<em>F</em>’ and ‘<em>J</em>’, put your index fingers on the bumps. Each finger is responsible for its own set of keys, as explained in the next illustration.")
    }
    Figure {
        ArticleText {
            Layout.bottomMargin: 0
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("Keyboard zones and the proper finger placement.")
        }
        ThemedKeyboard {
            Layout.fillWidth: true
            Layout.preferredHeight: implicitHeight
            layoutId: "en-us"
            showZones: true
        }
    }

    ArticleText { kind: "h2"; text: qsTr("The effectiveness of this application") }
    ArticleText {
        text: qsTr("We selected a few example profiles to show you how people progress in learning touch typing when using this application. These are real, anonymized user profiles. Hopefully they will inspire you to keep learning!")
        Layout.bottomMargin: 0
    }
    ArticleItem { text: qsTr("Example 1, from 30 to 70 WPM after 4 hours 20 minutes of practicing in the course of 15 days.") }
    ArticleItem { text: qsTr("Example 2, from 35 to 70 WPM after 2 hours and 20 minutes of practicing in the course of 12 days.") }
    ArticleItem { text: qsTr("Example 3, a decent jump from less than 20 to 40 WPM after 5 hours and 30 minutes of practicing in the course of 11 days.") }
    ArticleItem { text: qsTr("Example 4, after 2 hours and 10 minutes of practicing in the course of 11 days, typing speed stayed at ~70 WPM (which is already pretty high), but accuracy improved.") }
    ArticleItem {
        text: qsTr("Example 5, from 20 to 45 WPM after about 10 hours of practicing in the course of 22 day (yes, sometimes it takes longer).")
        Layout.bottomMargin: root.u
    }

    ArticleText { kind: "h2"; text: qsTr("Shortcuts of this application") }
    ArticleText {
        Layout.bottomMargin: 0.5 * root.u
        text: qsTr("Bare keys are typing, so every action sits on Ctrl or a function key. F1 shows the same list anywhere.")
    }
    Repeater {
        model: root.shortcuts
        delegate: RowLayout {
            required property var modelData
            Layout.fillWidth: true
            Layout.leftMargin: 2 * root.u
            spacing: root.u
            Label {
                Layout.preferredWidth: 12 * root.u
                text: parent.modelData.keys
                color: theme.accent
                font.family: win.monoFamily
                font.pixelSize: Math.round(root.u)
                lineHeightMode: Text.FixedHeight
                lineHeight: Math.round(1.5 * root.u)
            }
            Label {
                Layout.fillWidth: true
                text: parent.modelData.action
                color: win.valueColor
                wrapMode: Text.WordWrap
                lineHeightMode: Text.FixedHeight
                lineHeight: Math.round(1.5 * root.u)
                font.pixelSize: Math.round(root.u)
            }
        }
    }
}
