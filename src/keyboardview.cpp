// keybr-keyboard-ui: VirtualKeyboard.tsx, KeyLayer.tsx, Key.tsx, shapes.tsx,
// ZonesLayer.tsx's finger colors, PointersLayer.tsx and HeatmapLayer.tsx.
#include "keyboardview.h"

#include "keyboardoptions.h"
#include "layoutdesigner.h"

#include <QCursor>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QQmlEngine>
#include <QRegularExpression>

#include <algorithm>
#include <array>
#include <cmath>

namespace {

// shapes.tsx
constexpr double margin = 15;
constexpr double keySize = 40;
constexpr double keyGap = 2;

QPointF keyCenter(const KeyShape &shape) {
    return {shape.x * keySize + shape.w * (keySize - keyGap) / 2, shape.y * keySize + shape.h * (keySize - keyGap) / 2};
}

int fingerIndex(Zone zone) {
    switch (zone) {
    case Zone::Pinky:
        return 0;
    case Zone::Ring:
        return 1;
    case Zone::Middle:
        return 2;
    case Zone::LeftIndex:
        return 3;
    case Zone::RightIndex:
        return 4;
    case Zone::Thumb:
        return 5;
    default:
        return -1;
    }
}

bool isSpace(CodePoint c) { return c == 0x0020 || c == 0x00a0 || c == 0x202f; }

QColor withAlpha(QColor color, double factor) {
    color.setAlphaF(color.alphaF() * factor);
    return color;
}

} // namespace

KeyboardView::KeyboardView(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    rebuild();
    connect(this, &KeyboardView::appearanceChanged, this, [this] { update(); });
    connect(this, &KeyboardView::keyboardChanged, this, [this] {
        rebuild();
        update();
    });
    connect(this, &KeyboardView::depressedKeysChanged, this, [this] { update(); });
    m_pointerDelay.setSingleShot(true);
    m_pointerGrowth.setStartValue(0.0);
    m_pointerGrowth.setEndValue(1.0);
    m_pointerGrowth.setDuration(500);
    connect(&m_pointerDelay, &QTimer::timeout, this, [this] { m_pointerGrowth.start(); });
    connect(&m_pointerGrowth, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        m_pointerProgress = value.toDouble();
        update();
    });
    connect(this, &KeyboardView::nextCodePointChanged, this, [this] {
        m_pointerGrowth.stop();
        m_pointerProgress = 0;
        if (m_nextCodePoint != 0)
            m_pointerDelay.start(m_pointerDelayMs);
        else
            m_pointerDelay.stop();
        update();
    });
    connect(this, &KeyboardView::heatmapChanged, this, [this] { update(); });
}

void KeyboardView::setLayoutId(const QString &id) {
    if (id == m_layoutId)
        return;
    m_layoutId = id;
    emit keyboardChanged();
}

void KeyboardView::setGeometryId(const QString &id) {
    if (id == m_geometryId)
        return;
    m_geometryId = id;
    emit keyboardChanged();
}

void KeyboardView::setZonesId(const QString &id) {
    if (id == m_zonesId)
        return;
    m_zonesId = id;
    emit keyboardChanged();
}

void KeyboardView::setDesigner(LayoutDesigner *designer) {
    if (designer == m_designer)
        return;
    disconnect(m_designerConnection);
    m_designer = designer;
    if (m_designer != nullptr)
        m_designerConnection = connect(m_designer, &LayoutDesigner::layoutChanged, this, &KeyboardView::keyboardChanged);
    emit keyboardChanged();
}

void KeyboardView::setInteractive(bool interactive) {
    if (interactive == m_interactive)
        return;
    m_interactive = interactive;
    setAcceptedMouseButtons(interactive ? Qt::LeftButton : Qt::NoButton);
    setCursor(QCursor(interactive ? Qt::PointingHandCursor : Qt::ArrowCursor));
    emit interactiveChanged();
}

QString KeyboardView::keyAt(const QPointF &position) const {
    if (m_frameSize.width() <= 0 || width() <= 0)
        return {};
    const double scale = width() / m_frameSize.width();
    const QPointF frame = position / scale - QPointF(margin, margin);
    // Later keys are drawn on top, so the last one that holds the point wins.
    for (auto it = m_keys.rbegin(); it != m_keys.rend(); ++it) {
        const bool inside = it->path.isEmpty() ? it->rect.contains(frame) : it->path.contains(frame - it->rect.topLeft());
        if (inside)
            return it->id;
    }
    return {};
}

void KeyboardView::mousePressEvent(QMouseEvent *event) {
    m_pressedKey = m_interactive ? keyAt(event->position()) : QString();
    event->setAccepted(!m_pressedKey.isEmpty());
}

void KeyboardView::mouseReleaseEvent(QMouseEvent *event) {
    // A click is a press and a release on the same key.
    const QString key = m_pressedKey;
    m_pressedKey.clear();
    if (!key.isEmpty() && keyAt(event->position()) == key)
        emit keyClicked(key);
}

void KeyboardView::setDepressedKeys(const QStringList &codes) {
    if (codes == m_depressedKeys)
        return;
    m_depressedKeys = codes;
    m_depressed = QSet<QString>(codes.begin(), codes.end());
    emit depressedKeysChanged();
}

void KeyboardView::setNextCodePoint(int codePoint) {
    if (codePoint == m_nextCodePoint)
        return;
    m_nextCodePoint = codePoint;
    updateHighlight();
    emit nextCodePointChanged();
}

void KeyboardView::setShowZones(bool show) {
    if (show == m_showZones)
        return;
    m_showZones = show;
    emit appearanceChanged();
}

void KeyboardView::setMissHeatmap(const QVariantMap &heatmap) {
    if (heatmap == m_missSource)
        return;
    m_missSource = heatmap;
    updateHeat();
    emit heatmapChanged();
}

void KeyboardView::setNormalizeHeatmap(bool normalize) {
    if (normalize == m_normalizeHeatmap)
        return;
    m_normalizeHeatmap = normalize;
    updateHeat();
    emit heatmapChanged();
}

void KeyboardView::setHeatmap(const QVariantMap &heatmap) {
    if (heatmap == m_heatmapSource)
        return;
    m_heatmapSource = heatmap;
    updateHeat();
    emit heatmapChanged();
}

void KeyboardView::setZoneColors(const QVariantList &colors) {
    if (colors == m_zoneColors)
        return;
    m_zoneColors = colors;
    emit appearanceChanged();
}

void KeyboardView::setFont(const QFont &font) {
    if (font == m_font)
        return;
    m_font = font;
    emit appearanceChanged();
}

void KeyboardView::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.width() != oldGeometry.width())
        updateImplicitSize();
    update();
}

void KeyboardView::updateImplicitSize() {
    if (m_frameSize.width() <= 0)
        return;
    setImplicitWidth(m_frameSize.width());
    const qreal w = width() > 0 ? width() : m_frameSize.width();
    setImplicitHeight(std::round(w * m_frameSize.height() / m_frameSize.width()));
}

QPainterPath KeyboardView::parseSvgPath(const QString &d) {
    // Upstream's shapes only use relative m, l and z, but the common
    // absolute and axis commands cost little to accept.
    static const QRegularExpression token(QStringLiteral("([a-zA-Z])|(-?[0-9]*\\.?[0-9]+)"));
    QPainterPath path;
    QChar command;
    std::vector<double> args;
    QPointF current, start;
    const auto flush = [&] {
        const bool relative = command.isLower();
        const QChar c = command.toLower();
        size_t i = 0;
        const auto at = [&](size_t k) { return args[i + k]; };
        if (c == 'm' || c == 'l') {
            bool first = c == 'm';
            for (; i + 2 <= args.size(); i += 2) {
                QPointF p(at(0), at(1));
                if (relative)
                    p += current;
                if (first) {
                    path.moveTo(p);
                    start = p;
                    first = false; // Further pairs after a move are lines.
                } else {
                    path.lineTo(p);
                }
                current = p;
            }
        } else if (c == 'h') {
            for (; i < args.size(); ++i) {
                current.setX(relative ? current.x() + args[i] : args[i]);
                path.lineTo(current);
            }
        } else if (c == 'v') {
            for (; i < args.size(); ++i) {
                current.setY(relative ? current.y() + args[i] : args[i]);
                path.lineTo(current);
            }
        } else if (c == 'z') {
            path.closeSubpath();
            current = start;
        }
        args.clear();
    };
    auto it = token.globalMatch(d);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        if (!m.captured(1).isEmpty()) {
            if (!command.isNull())
                flush();
            command = m.captured(1).at(0);
            if (command.toLower() == 'z')
                flush();
        } else {
            args.push_back(m.captured(2).toDouble());
        }
    }
    if (!command.isNull() && command.toLower() != 'z')
        flush();
    return path;
}

void KeyboardView::rebuild() {
    // The ids pick a layout, then a geometry and zones that fit it.
    const Layout *layout = Layout::find(m_layoutId);
    if (layout == nullptr)
        layout = &Layout::enUs();
    if (m_designer != nullptr) {
        // The designer's characters on the US layout's own geometry, as in
        // keybr's context.tsx; the custom layout has no zones of its own.
        const Geometry &ansi = Geometry::ansi101();
        layout = &Layout::custom();
        m_keyboard = std::make_unique<Keyboard>(layout, &ansi, m_designer->builder().dict(), ansi.dict);
    } else {
        const Geometry *geometry = Geometry::find(m_geometryId);
        if (geometry == nullptr || !layout->hasGeometry(geometry))
            geometry = &Geometry::first(layout->geometries);
        const ZoneMod *zones = ZoneMod::find(m_zonesId);
        if (zones == nullptr || layout->mod != Layout::Mod::None || !geometry->hasZones(zones))
            zones = geometry->zones.empty() ? &ZoneMod::standard() : geometry->zones.front();
        m_keyboard = std::make_unique<Keyboard>(Keyboard::load(*layout, geometry, zones));
    }

    const Language &language = layout->language;
    m_keys.clear();
    double cols = 0, rows = 0;
    for (const KeyShape &shape : m_keyboard->shapes()) {
        DrawnKey key;
        key.id = shape.id;
        key.rect = QRectF(shape.x * keySize, shape.y * keySize, shape.w * keySize - keyGap, shape.h * keySize - keyGap);
        if (!shape.shape.isEmpty())
            key.path = parseSvgPath(shape.shape);
        key.homing = shape.homing;
        key.finger = shape.finger;
        key.center = keyCenter(shape);
        cols = std::max(cols, shape.x + shape.w);
        rows = std::max(rows, shape.y + shape.h);

        for (const LabelShape &label : shape.labels)
            key.labels.push_back({label.text, label.x, label.y, label.horizontal, label.vertical, 10, DrawnLabel::Plain});

        // Key.tsx: a letter whose two levels have the same capital shows once,
        // big; otherwise both levels show small, shifted one on top.
        const auto text = [&](const Character &ch) { return language.letterName(ch.codePoint); };
        const auto isPrintable = [](const Character &ch) {
            return KeyCharacters::isCodePoint(ch) && !isSpace(ch.codePoint);
        };
        const bool ta = KeyCharacters::isCodePoint(shape.a), tb = KeyCharacters::isCodePoint(shape.b);
        const bool tc = KeyCharacters::isCodePoint(shape.c), td = KeyCharacters::isCodePoint(shape.d);
        const bool ab = ta && tb && text(shape.a) == text(shape.b);
        const bool cd = tc && td && text(shape.c) == text(shape.d);
        const auto add = [&](const QString &t, double x, double y, int size, DrawnLabel::Role role) {
            key.labels.push_back({t, x, y, 'm', 'm', size, role});
        };
        if (ta && !ab && isPrintable(shape.a))
            add(text(shape.a), 10, 27, 11, DrawnLabel::Plain);
        if (tb && !ab && isPrintable(shape.b))
            add(text(shape.b), 10, 12, 11, DrawnLabel::Plain);
        if (tc && !cd && isPrintable(shape.c))
            add(text(shape.c), 25, 27, 11, DrawnLabel::Plain);
        if (td && !cd && isPrintable(shape.d))
            add(text(shape.d), 25, 12, 11, DrawnLabel::Plain);
        if (ta && ab && isPrintable(shape.a))
            add(text(shape.a), 10, 12, 14, DrawnLabel::Plain);
        if (tc && cd && isPrintable(shape.c))
            add(text(shape.c), 25, 27, 14, DrawnLabel::Plain);
        const std::array<std::pair<const Character *, std::pair<double, double>>, 4> levels = {{
            {&shape.a, {10, 27}}, {&shape.b, {10, 12}}, {&shape.c, {25, 27}}, {&shape.d, {25, 12}}}};
        for (const auto &[ch, pos] : levels) {
            if (KeyCharacters::isDead(*ch)) {
                const QString t = Diacritics::isDiacritic(ch->codePoint) ? toQString(Word{0x25cc, ch->codePoint})
                                                                         : toQString(Word(1, ch->codePoint));
                add(t, pos.first, pos.second, 11, DrawnLabel::Dead);
            }
        }
        for (const auto &[ch, pos] : levels) {
            if (KeyCharacters::isLigature(*ch))
                add(ch->ligature, pos.first, pos.second, 11, DrawnLabel::Ligature);
        }
        m_keys.push_back(std::move(key));
    }
    m_frameSize = QSizeF(margin * 2 + cols * keySize - keyGap, margin * 2 + rows * keySize - keyGap);
    updateImplicitSize();
    updateHighlight();
    updateHeat();
}

void KeyboardView::updateHighlight() {
    m_nextKeys.clear();
    m_modifierKeys.clear();
    if (m_nextCodePoint <= 0 || !m_keyboard)
        return;
    const KeyCombo *combo = m_keyboard->getCombo(static_cast<CodePoint>(m_nextCodePoint));
    // PointersLayer.tsx: the key, each dead key before it, and for Shift or
    // Alt the one under the thumb side opposite the key's hand, or both.
    for (; combo != nullptr; combo = combo->prefix.get()) {
        const KeyShape *shape = m_keyboard->getShape(combo->id);
        if (shape == nullptr)
            continue;
        m_nextKeys.insert(shape->id);
        const auto modifier = [&](const char *left, const char *right) {
            if (shape->hand == Zone::Left) {
                m_modifierKeys.insert(right);
            } else if (shape->hand == Zone::Right) {
                m_modifierKeys.insert(left);
            } else {
                m_modifierKeys.insert(left);
                m_modifierKeys.insert(right);
            }
        };
        if (hasShift(combo->modifier))
            modifier("ShiftLeft", "ShiftRight");
        if (hasAlt(combo->modifier))
            modifier("AltLeft", "AltRight");
    }
}

void KeyboardView::updateHeat() {
    m_heat = heatOf(m_heatmapSource);
    m_missHeat = heatOf(m_missSource);
}

KeyboardView::Heat KeyboardView::heatOf(const QVariantMap &source) const {
    Heat heat;
    if (!m_keyboard)
        return heat;
    // Several characters on one key add up, as HeatmapLayer.tsx sums them.
    QHash<QString, double> perKey;
    for (auto it = source.begin(); it != source.end(); ++it) {
        const Word word = toWord(it.key());
        CodePoint c = 0;
        if (word.size() == 1) {
            c = word[0];
        } else {
            bool ok = false;
            c = static_cast<CodePoint>(it.key().toUInt(&ok));
            if (!ok)
                continue;
        }
        const double value = it.value().toDouble();
        if (c == 0x20 || value <= 0)
            continue;
        if (const KeyCombo *combo = m_keyboard->getCombo(c))
            perKey[combo->id] += value;
    }
    double lo = INFINITY, hi = -INFINITY;
    for (double v : perKey) {
        lo = std::min(lo, v);
        hi = std::max(hi, v);
    }
    for (const DrawnKey &key : m_keys) {
        const auto it = perKey.constFind(key.id);
        if (it == perKey.constEnd())
            continue;
        // `normalize`: the least heat is 0, the most 1, and equal heats are one half.
        const double value = m_normalizeHeatmap ? (hi > lo ? (it.value() - lo) / (hi - lo) : 0.5) : std::min(1.0, it.value());
        heat.emplace_back(key.center, value);
    }
    // Hot spots last so they stay on top, as upstream sorts them.
    std::sort(heat.begin(), heat.end(), [](const auto &a, const auto &b) { return a.second < b.second; });
    return heat;
}

// Draws in device pixels from the key's snapped corner: the font at a whole
// pixel size and the baseline on a whole pixel, so the label stays sharp.
void KeyboardView::drawLabel(QPainter *painter, const DrawnLabel &label, const QColor &color, double scale) const {
    QFont font = m_font;
    font.setPixelSize(std::max(1, static_cast<int>(std::lround(label.pixelSize * scale))));
    painter->setFont(font);
    painter->setPen(color);
    const QFontMetricsF metrics(font);
    const qreal x = label.x * scale, y = label.y * scale;
    const qreal w = metrics.horizontalAdvance(label.text);
    const qreal left = label.horizontal == 's' ? x : label.horizontal == 'm' ? x - w / 2 : x - w;
    const qreal top = label.vertical == 't' ? y : label.vertical == 'b' ? y - metrics.height() : y - metrics.height() / 2;
    painter->drawText(QPointF(std::round(left), std::round(top + metrics.ascent())), label.text);
}

void KeyboardView::paint(QPainter *painter) {
    if (m_frameSize.width() <= 0 || width() <= 0)
        return;
    const double scale = width() / m_frameSize.width();
    // The frame and keys go on whole device pixels, so their edges stay sharp
    // at any size; the pointers and heatmap are round and keep the plain scale.
    const auto snap = [scale](const QRectF &r) {
        return QRectF(QPointF(std::round(r.left() * scale), std::round(r.top() * scale)),
                      QPointF(std::round(r.right() * scale), std::round(r.bottom() * scale)));
    };
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::TextAntialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_frameColor);
    painter->drawRoundedRect(snap(QRectF(QPointF(0, 0), m_frameSize)), 10 * scale, 10 * scale);

    for (const DrawnKey &key : m_keys) {
        const bool depressed = m_depressed.contains(key.id);
        QColor fill = m_keyColor;
        if (m_showZones && key.finger) {
            const int index = fingerIndex(*key.finger);
            if (index >= 0 && index < m_zoneColors.size() && m_zoneColors.at(index).canConvert<QColor>())
                fill = m_zoneColors.at(index).value<QColor>();
        }
        QColor text = m_keyTextColor;
        if (depressed) {
            fill = m_depressedColor;
            text = m_depressedTextColor;
        }

        const QRectF rect = snap(key.rect.translated(margin, margin));
        painter->save();
        painter->translate(rect.topLeft());
        painter->setPen(Qt::NoPen);
        painter->setBrush(fill);
        if (key.path.isEmpty()) {
            painter->drawRect(QRectF(QPointF(0, 0), rect.size()));
        } else {
            painter->save();
            painter->scale(rect.width() / key.rect.width(), rect.height() / key.rect.height());
            painter->drawPath(key.path);
            painter->restore();
        }
        if (key.homing) {
            painter->setBrush(text);
            painter->drawEllipse(QPointF(rect.width() / 2, rect.height() - 5 * scale), 3 * scale, 3 * scale);
        }
        for (const DrawnLabel &label : key.labels) {
            QColor color = text;
            if (!depressed) {
                if (label.role == DrawnLabel::Dead)
                    color = m_deadTextColor;
                else if (label.role == DrawnLabel::Ligature)
                    color = m_ligatureTextColor;
            }
            drawLabel(painter, label, color, scale);
        }
        painter->restore();
    }
    painter->scale(scale, scale);

    // PointersLayer.tsx: a ring of radius 30 on the key's center, solid for
    // the key and dashed for the Shift or Alt it needs; its color is
    // keybr's --KeyboardKey-pointer__color at half opacity.
    if (m_pointerProgress > 0) {
        const QColor ring = withAlpha(QColor(0x4b, 0xa0, 0xf2), 0.5 * m_pointerProgress);
        const double r = 30 * m_pointerProgress;
        painter->setBrush(Qt::NoBrush);
        for (const DrawnKey &key : m_keys) {
            const bool next = m_nextKeys.contains(key.id);
            if (!next && !m_modifierKeys.contains(key.id))
                continue;
            QPen pen(ring, next ? 5 : 3);
            if (!next)
                pen.setDashPattern({1, 1}); // 3px dashes in units of the 3px width.
            painter->setPen(pen);
            painter->drawEllipse(key.center + QPointF(margin, margin), r, r);
        }
    }

    painter->setPen(Qt::NoPen);
    if (m_splitHeatmap) {
        // HeatmapLayer.tsx "h" and "m": the chord of each half circle runs
        // from the key's lower left to its upper right, so the circle's
        // radius is that of the diagonal, `r` times the square root of two.
        const auto half = [&](const Heat &heat, const QColor &color, int startAngle) {
            painter->setBrush(color);
            for (const auto &[center, value] : heat) {
                const double r = (value * 15 + 5) * M_SQRT2;
                const QPointF c = center + QPointF(margin, margin);
                QPainterPath path;
                path.arcMoveTo(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), startAngle);
                path.arcTo(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), startAngle, 180);
                path.closeSubpath();
                painter->drawPath(path);
            }
        };
        half(m_missHeat, m_missColor, 225);
        half(m_heat, m_heatmapColor, 45);
    } else {
        // HeatmapLayer.tsx "f": a full circle of radius 5 to 25 on the key's center.
        painter->setBrush(m_heatmapColor);
        for (const auto &[center, heat] : m_heat)
            painter->drawEllipse(center + QPointF(margin, margin), heat * 20 + 5, heat * 20 + 5);
    }
    painter->restore();
}

void KeyboardView::registerQmlType() { qmlRegisterType<KeyboardView>("Omakeybr", 1, 0, "KeyboardView"); }
