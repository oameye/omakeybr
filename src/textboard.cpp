#include "textboard.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QQmlEngine>

namespace {
// Matches CharAttr in textinput.h.
enum { Normal, Hit, Miss, Garbage, Cursor };
} // namespace

TextBoard::TextBoard(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    m_caretAnimation.setDuration(90);
    m_caretAnimation.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_caretAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_caret = v.toRectF();
        update();
    });
    connect(this, &TextBoard::appearanceChanged, this, [this] {
        relayout();
        update();
    });
}

void TextBoard::setChars(const QList<int> &chars) {
    if (chars == m_chars)
        return;
    m_chars = chars;
    relayout();
    emit charsChanged();
}

void TextBoard::setFont(const QFont &font) {
    if (font == m_font)
        return;
    m_font = font;
    emit appearanceChanged();
}

void TextBoard::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.width() != oldGeometry.width())
        relayout();
}

void TextBoard::relayout() {
    const QFontMetricsF metrics(m_font);
    const qreal lineHeight = metrics.height() * m_lineHeight;
    const qreal maxWidth = width() > 0 ? width() : 1e9;
    const qreal spaceWidth = metrics.horizontalAdvance(QLatin1Char(' '));

    // Split into words, each with the space after it, so a line breaks only
    // between words.
    m_glyphs.clear();
    std::vector<std::pair<size_t, size_t>> words; // [begin, end) into m_glyphs.
    size_t begin = 0;
    for (int packed : m_chars) {
        const char32_t codePoint = static_cast<char32_t>(packed >> 6);
        const bool space = codePoint == U' ';
        m_glyphs.push_back({QString::fromUcs4(&codePoint, 1), packed & 7, (packed >> 3) & 7, space, {}});
        if (space) {
            words.emplace_back(begin, m_glyphs.size());
            begin = m_glyphs.size();
        }
    }
    if (begin < m_glyphs.size())
        words.emplace_back(begin, m_glyphs.size());

    qreal x = 0, y = 0;
    for (const auto &[from, to] : words) {
        qreal wordWidth = 0;
        for (size_t i = from; i < to; ++i)
            if (!m_glyphs[i].space)
                wordWidth += metrics.horizontalAdvance(m_glyphs[i].text);
        if (x > 0 && x + wordWidth > maxWidth) {
            x = 0;
            y += lineHeight;
        }
        for (size_t i = from; i < to; ++i) {
            const qreal w = m_glyphs[i].space ? spaceWidth : metrics.horizontalAdvance(m_glyphs[i].text);
            m_glyphs[i].rect = QRectF(x, y, w, lineHeight);
            x += w;
        }
    }
    setImplicitHeight(m_glyphs.empty() ? lineHeight : y + lineHeight);

    QRectF caret;
    for (const Glyph &g : m_glyphs)
        if (g.attr == Cursor)
            caret = g.rect;
    if (caret.isNull() && !m_glyphs.empty())
        caret = m_glyphs.back().rect.translated(m_glyphs.back().rect.width(), 0);
    if (caret != m_caretTarget) {
        m_caretTarget = caret;
        // A jump to a new line, or the start of a lesson, doesn't slide.
        if (m_smoothCaret && !m_caret.isNull() && qFuzzyCompare(m_caret.y() + 1, caret.y() + 1)) {
            m_caretAnimation.stop();
            m_caretAnimation.setStartValue(m_caret);
            m_caretAnimation.setEndValue(caret);
            m_caretAnimation.start();
        } else {
            m_caretAnimation.stop();
            m_caret = caret;
        }
    }
    update();
}

QColor TextBoard::classColor(int cls) const {
    // The values of code::Cls: None, Other, Keyword, String, Number, Comment.
    const QColor color = cls == 2   ? m_keywordColor
                         : cls == 3 ? m_stringColor
                         : cls == 4 ? m_numberColor
                         : cls == 5 ? m_commentColor
                                    : QColor();
    return color.isValid() ? color : m_textColor;
}

void TextBoard::paint(QPainter *painter) {
    const QFontMetricsF metrics(m_font);
    painter->setFont(m_font);
    const qreal ascent = metrics.ascent();
    const qreal textTop = (metrics.height() * m_lineHeight - metrics.height()) / 2;
    const qreal stroke = qMax<qreal>(2, m_font.pixelSize() / 12.0);

    // The caret glyph box, at the animated position.
    const QRectF box(m_caret.x(), m_caret.y() + textTop, m_caret.width(), metrics.height());
    if (m_caretShape == 1)
        painter->fillRect(box, m_caretColor);

    for (const Glyph &g : m_glyphs) {
        const QPointF base(g.rect.x(), g.rect.y() + textTop + ascent);
        // As keybr's getTextStyle: a class colors only what is not typed yet.
        const bool untyped = g.attr == Normal || g.attr == Cursor;
        QColor color = untyped ? classColor(g.cls) : m_textColor;
        if (g.attr == Hit)
            color = m_hitColor;
        else if (g.attr == Miss || g.attr == Garbage)
            color = m_missColor;
        if (m_caretShape == 1 && g.attr == Cursor && !m_caretAnimation.state())
            color = m_caretTextColor;
        if (g.attr == Garbage) {
            QColor fill = m_missColor;
            fill.setAlphaF(0.2);
            painter->fillRect(QRectF(g.rect.x(), g.rect.y() + textTop, g.rect.width(), metrics.height()), fill);
        }
        if (g.space) {
            if (g.attr == Miss || g.attr == Garbage) {
                QColor fill = m_missColor;
                fill.setAlphaF(0.35);
                painter->fillRect(QRectF(g.rect.x(), g.rect.y() + textTop, g.rect.width(), metrics.height()), fill);
            } else if (m_whitespaceStyle == 3) {
                painter->setPen(g.attr == Hit ? m_hitColor : g.cls > 1 && untyped ? color : m_whitespaceColor);
                painter->drawText(QRectF(g.rect.x(), g.rect.y() + textTop, g.rect.width(), metrics.height()),
                                  Qt::AlignCenter, QStringLiteral("·"));
            } else if (m_whitespaceStyle == 2) {
                const qreal h = metrics.height() * 0.25;
                const QRectF bar(g.rect.x() + g.rect.width() * 0.2, base.y() - h, g.rect.width() * 0.6, h);
                painter->setPen(QPen(g.attr == Hit ? m_hitColor : g.cls > 1 && untyped ? color : m_whitespaceColor, 1));
                painter->drawLine(bar.bottomLeft(), bar.bottomRight());
                painter->drawLine(bar.bottomLeft(), bar.topLeft());
                painter->drawLine(bar.bottomRight(), bar.topRight());
            }
            continue;
        }
        painter->setPen(color);
        painter->drawText(base, g.text);
        if (g.attr == Miss) {
            painter->fillRect(QRectF(g.rect.x(), base.y() + metrics.descent() * 0.6, g.rect.width(), 1.5), m_missColor);
        }
    }

    switch (m_caretShape) {
    case 2:
        painter->setPen(QPen(m_caretColor, stroke / 1.5));
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(box.adjusted(0.5, 0.5, -0.5, -0.5));
        break;
    case 3:
        painter->fillRect(QRectF(box.x() - stroke / 2, box.y(), stroke, box.height()), m_caretColor);
        break;
    case 4:
        painter->fillRect(QRectF(box.x(), box.bottom() - stroke, box.width(), stroke), m_caretColor);
        break;
    default:
        break;
    }
}

void TextBoard::registerQmlType() { qmlRegisterType<TextBoard>("Omakeybr", 1, 0, "TextBoard"); }
