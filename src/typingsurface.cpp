#include "typingsurface.h"

#include <QInputMethodEvent>

TypingSurface::TypingSurface(QQuickItem *parent) : QQuickItem(parent) {
    setFlag(ItemAcceptsInputMethod, true);
    setActiveFocusOnTab(false);
}

void TypingSurface::registerQmlType() { qmlRegisterType<TypingSurface>("Omakeybr", 1, 0, "TypingSurface"); }

QVariant TypingSurface::inputMethodQuery(Qt::InputMethodQuery query) const {
    switch (query) {
    case Qt::ImEnabled:
        return true;
    case Qt::ImHints:
        // A lesson is typed as it is shown: no suggestions, no capitals
        // the user did not type.
        return int(Qt::ImhNoPredictiveText | Qt::ImhNoAutoUppercase | Qt::ImhSensitiveData);
    case Qt::ImCursorRectangle:
        return QRectF(0, 0, 1, height());
    case Qt::ImSurroundingText:
    case Qt::ImCurrentSelection:
        return QString();
    case Qt::ImCursorPosition:
    case Qt::ImAnchorPosition:
        return 0;
    default:
        return QQuickItem::inputMethodQuery(query);
    }
}

void TypingSurface::inputMethodEvent(QInputMethodEvent *event) {
    if (!event->commitString().isEmpty())
        emit committed(event->commitString());
    event->accept();
}
