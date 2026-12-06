#include "calendaritem.h"

#include <QFontMetricsF>
#include <QHoverEvent>
#include <QLocale>
#include <QPainter>
#include <QQmlEngine>

#include <algorithm>
#include <cmath>

namespace {
QString plainInteger(int value) {
    QLocale locale;
    locale.setNumberOptions(QLocale::OmitGroupSeparator);
    return locale.toString(value);
}
} // namespace

CalendarItem::CalendarItem(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAcceptHoverEvents(true);
    setAntialiasing(true);
    connect(this, &CalendarItem::monthsChanged, this, [this] {
        relayout();
        update();
    });
    connect(this, &CalendarItem::appearanceChanged, this, [this] {
        relayout();
        update();
    });
}

void CalendarItem::registerQmlType() { qmlRegisterType<CalendarItem>("Omakeybr", 1, 0, "CalendarItem"); }

CalendarItem::Layout CalendarItem::layout() const {
    Layout l;
    const QFontMetricsF metrics(m_font);
    l.cell = std::max(20.0, std::ceil(metrics.height() * 1.5));
    l.captionHeight = metrics.height() + 6;
    l.headerHeight = metrics.height() + 4;
    l.blockWidth = l.cell * 7;
    // Every block has room for six weeks, so the blocks of a row line up.
    l.blockHeight = l.captionHeight + l.headerHeight + l.cell * 6;
    l.columns = std::max(1, static_cast<int>((width() + l.gap) / (l.blockWidth + l.gap)));
    return l;
}

QPointF CalendarItem::blockOrigin(const Layout &l, int block) const {
    const int column = block % l.columns, row = block / l.columns;
    const double used = l.columns * l.blockWidth + (l.columns - 1) * l.gap;
    // Blocks are centered, as upstream's flex row does.
    return QPointF((width() - used) / 2 + column * (l.blockWidth + l.gap), row * (l.blockHeight + l.gap));
}

void CalendarItem::relayout() {
    if (m_months.isEmpty()) {
        setImplicitHeight(0);
        return;
    }
    const Layout l = layout();
    const int rows = static_cast<int>((m_months.size() + l.columns - 1) / l.columns);
    setImplicitHeight(rows * l.blockHeight + (rows - 1) * l.gap);
}

void CalendarItem::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.width() != oldGeometry.width())
        relayout();
}

void CalendarItem::paint(QPainter *painter) {
    painter->setFont(m_font);
    const Layout l = layout();
    for (qsizetype i = 0; i < m_months.size(); ++i) {
        const QVariantMap month = m_months[i].toMap();
        const QPointF origin = blockOrigin(l, static_cast<int>(i));
        painter->fillRect(QRectF(origin, QSizeF(l.blockWidth, l.captionHeight)), m_captionColor);
        painter->setPen(m_textColor);
        painter->drawText(QRectF(origin, QSizeF(l.blockWidth, l.captionHeight)), Qt::AlignCenter,
                          plainInteger(month.value("year").toInt()) + "/" + plainInteger(month.value("month").toInt()));
        painter->setPen(m_mutedColor);
        for (int d = 0; d < 7; ++d)
            painter->drawText(QRectF(origin.x() + d * l.cell, origin.y() + l.captionHeight, l.cell, l.headerHeight), Qt::AlignCenter,
                              d < m_weekdayNames.size() ? m_weekdayNames[d] : QString());
        const int offset = month.value("offset").toInt();
        const QVariantList days = month.value("days").toList();
        for (qsizetype k = 0; k < days.size(); ++k) {
            const QVariantMap day = days[k].toMap();
            const int slot = offset + static_cast<int>(k);
            const QRectF cell(origin.x() + (slot % 7) * l.cell, origin.y() + l.captionHeight + l.headerHeight + (slot / 7) * l.cell,
                              l.cell, l.cell);
            painter->fillRect(cell.adjusted(1, 1, -1, -1), m_cellColor);
            QColor text = m_mutedColor;
            if (day.value("count").toInt() > 0) {
                // Upstream fades the color by the effort alone; a floor keeps
                // a day with little practice visibly different from none.
                QColor shade = m_activeColor;
                shade.setAlphaF(std::clamp(day.value("effort").toDouble(), 0.15, 1.0));
                painter->fillRect(cell.adjusted(1, 1, -1, -1), shade);
                text = day.value("effort").toDouble() > 0.6 ? m_activeTextColor : m_textColor;
            }
            painter->setPen(text);
            painter->drawText(cell, Qt::AlignCenter, plainInteger(day.value("day").toInt()));
        }
    }
}

void CalendarItem::setHovered(const QVariantMap &day) {
    if (day == m_hovered)
        return;
    m_hovered = day;
    emit hoveredChanged();
}

void CalendarItem::hoverMoveEvent(QHoverEvent *event) {
    const Layout l = layout();
    const QPointF p = event->position();
    for (qsizetype i = 0; i < m_months.size(); ++i) {
        const QPointF origin = blockOrigin(l, static_cast<int>(i));
        const double top = origin.y() + l.captionHeight + l.headerHeight;
        if (p.x() < origin.x() || p.x() >= origin.x() + l.blockWidth || p.y() < top || p.y() >= origin.y() + l.blockHeight)
            continue;
        const QVariantMap month = m_months[i].toMap();
        const int slot = static_cast<int>((p.y() - top) / l.cell) * 7 + static_cast<int>((p.x() - origin.x()) / l.cell);
        const QVariantList days = month.value("days").toList();
        const int k = slot - month.value("offset").toInt();
        if (k < 0 || k >= days.size())
            break;
        QVariantMap day = days[k].toMap();
        day["year"] = month.value("year");
        day["month"] = month.value("month");
        day["x"] = origin.x() + (slot % 7) * l.cell;
        day["y"] = top + (slot / 7) * l.cell;
        day["width"] = l.cell;
        day["height"] = l.cell;
        setHovered(day);
        return;
    }
    setHovered({});
}

void CalendarItem::hoverLeaveEvent(QHoverEvent *) { setHovered({}); }
