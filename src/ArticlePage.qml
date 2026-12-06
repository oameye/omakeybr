import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// keybr's Article (keybr-widget/lib/components/text/Article.tsx): a scrolling
// page with a centered 50rem column. The pages built on it put their content
// in as children of a column, and size everything in `u`, keybr's 1rem.
FocusScope {
    id: root
    focus: true

    default property alias content: column.data
    readonly property real u: 1.2 * win.rem
    readonly property Flickable page: flick

    function scrollBy(delta) {
        flick.contentY = Math.max(0, Math.min(Math.max(0, flick.contentHeight - flick.height), flick.contentY + delta))
    }

    // Bare keys are free here: nothing on these pages is typed into.
    Keys.onPressed: event => {
        if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
            return
        event.accepted = true
        switch (event.key) {
        case Qt.Key_PageDown: scrollBy(flick.height * 0.9); break
        case Qt.Key_PageUp: scrollBy(-flick.height * 0.9); break
        case Qt.Key_Down: scrollBy(80); break
        case Qt.Key_Up: scrollBy(-80); break
        case Qt.Key_Home: scrollBy(-flick.contentHeight); break
        case Qt.Key_End: scrollBy(flick.contentHeight); break
        default: event.accepted = false
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: column.implicitHeight + 4 * root.u
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {
            contentItem: Rectangle {
                implicitWidth: 0.6 * win.rem
                radius: width / 2
                color: win.specialColor
                opacity: parent.active ? 0.8 : 0.3
            }
        }

        ColumnLayout {
            id: column
            x: Math.max(root.u, (flick.width - width) / 2)
            y: 2 * root.u
            width: Math.min(flick.width - 2 * root.u, 50 * root.u)
            spacing: 0
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true
        }
    }
}
