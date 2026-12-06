#pragma once

#include <QQuickItem>

// The item that has the keyboard focus while typing. It accepts input-method
// events, so a dead key followed by a letter, a compose sequence or an input
// method's commit arrives as the character it makes ("é"), the way a browser
// hands keybr a `compositionend` or `insertText`. Plain key presses still
// reach the Keys handlers of the item around it.
class TypingSurface : public QQuickItem {
    Q_OBJECT
public:
    explicit TypingSurface(QQuickItem *parent = nullptr);
    static void registerQmlType();

    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;

signals:
    void committed(const QString &text);

protected:
    void inputMethodEvent(QInputMethodEvent *event) override;
};
