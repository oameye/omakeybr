#pragma once

#include <QColor>
#include <QFont>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QVariantAnimation>

// Draws the lesson text: typed letters dimmed, mistakes marked, the caret in
// one of keybr's four shapes, and spaces shown as keybr's whitespace style.
// Lines wrap between words.
class TextBoard : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QList<int> chars READ chars WRITE setChars NOTIFY charsChanged)
    Q_PROPERTY(QFont font READ font WRITE setFont NOTIFY appearanceChanged)
    Q_PROPERTY(QColor textColor MEMBER m_textColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor hitColor MEMBER m_hitColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor missColor MEMBER m_missColor NOTIFY appearanceChanged)
    // The colors of code lessons' classes, keybr's --syntax-keyword, -string,
    // -number and -comment. They color characters not typed yet.
    Q_PROPERTY(QColor keywordColor MEMBER m_keywordColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor stringColor MEMBER m_stringColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor numberColor MEMBER m_numberColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor commentColor MEMBER m_commentColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor caretColor MEMBER m_caretColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor caretTextColor MEMBER m_caretTextColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor whitespaceColor MEMBER m_whitespaceColor NOTIFY appearanceChanged)
    // 1 block, 2 box, 3 line, 4 underline, as keybr's CaretShapeStyle.
    Q_PROPERTY(int caretShape MEMBER m_caretShape NOTIFY appearanceChanged)
    // 1 space, 2 bar, 3 bullet, as keybr's WhitespaceStyle.
    Q_PROPERTY(int whitespaceStyle MEMBER m_whitespaceStyle NOTIFY appearanceChanged)
    // The line height as a multiple of the font's height.
    Q_PROPERTY(qreal lineHeight MEMBER m_lineHeight NOTIFY appearanceChanged)
    Q_PROPERTY(bool smoothCaret MEMBER m_smoothCaret NOTIFY appearanceChanged)

public:
    explicit TextBoard(QQuickItem *parent = nullptr);
    // Makes `import Omakeybr` offer TextBoard; the app and the tests call it.
    static void registerQmlType();

    QList<int> chars() const { return m_chars; }
    void setChars(const QList<int> &chars);
    QFont font() const { return m_font; }
    void setFont(const QFont &font);

    void paint(QPainter *painter) override;

signals:
    void charsChanged();
    void appearanceChanged();

protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private:
    struct Glyph {
        QString text;
        int attr;
        int cls; // A `code::Cls`.
        bool space;
        QRectF rect;
    };
    void relayout();
    // The color of a class, or the text color when it has none.
    QColor classColor(int cls) const;

    QList<int> m_chars;
    QFont m_font;
    QColor m_keywordColor, m_stringColor, m_numberColor, m_commentColor; // Invalid: the text color.
    QColor m_textColor = Qt::white, m_hitColor = Qt::gray, m_missColor = Qt::red, m_caretColor = Qt::yellow,
           m_caretTextColor = Qt::black, m_whitespaceColor = Qt::darkGray;
    int m_caretShape = 4;
    int m_whitespaceStyle = 3;
    qreal m_lineHeight = 1.6;
    bool m_smoothCaret = true;
    std::vector<Glyph> m_glyphs;
    QRectF m_caretTarget;
    QRectF m_caret;
    QVariantAnimation m_caretAnimation;
};
