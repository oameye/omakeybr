#include "chartitem.h"

#include <QFontMetricsF>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QQmlEngine>

#include <algorithm>
#include <cmath>

namespace {
// A round step for about `ticks` grid lines over the range.
double niceStep(double range, int ticks) {
    if (range <= 0)
        return 1;
    const double raw = range / ticks;
    const double magnitude = std::pow(10, std::floor(std::log10(raw)));
    for (double m : {1.0, 2.0, 2.5, 5.0, 10.0})
        if (raw <= m * magnitude)
            return m * magnitude;
    return 10 * magnitude;
}
} // namespace

ChartItem::ChartItem(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    connect(this, &ChartItem::changed, this, [this] { update(); });
}

void ChartItem::registerQmlType() { qmlRegisterType<ChartItem>("Omakeybr", 1, 0, "ChartItem"); }

void ChartItem::paint(QPainter *painter) {
    painter->setFont(m_font);
    const QFontMetricsF metrics(m_font);
    const QRectF plot(metrics.horizontalAdvance("00000" + m_ySuffix) + 8, metrics.height() / 2,
                      width() - metrics.horizontalAdvance("00000" + m_ySuffix) - 12,
                      height() - metrics.height() * 2.2);
    if (plot.width() <= 0 || plot.height() <= 0)
        return;
    const bool empty = m_kind == "bar" ? m_bars.isEmpty() : std::none_of(m_series.begin(), m_series.end(), [](const QVariant &s) {
        return s.toMap().value("points").toList().size() >= 2;
    });
    if (empty) {
        painter->setPen(m_textColor);
        painter->drawText(boundingRect(), Qt::AlignCenter, m_emptyText);
        return;
    }
    if (m_kind == "bar")
        paintBars(painter, plot);
    else
        paintLine(painter, plot);
}

void ChartItem::paintYAxis(QPainter *painter, const QRectF &plot, double lo, double hi) {
    const QFontMetricsF metrics(m_font);
    const double step = niceStep(hi - lo, 4);
    const QLocale locale;
    for (double v = std::ceil(lo / step) * step; v <= hi + step * 1e-9; v += step) {
        const double y = plot.bottom() - (v - lo) / (hi - lo) * plot.height();
        painter->setPen(QPen(m_gridColor, 1));
        painter->drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        painter->setPen(m_textColor);
        const QString label = locale.toString(v, 'f', m_yDecimals) + m_ySuffix;
        painter->drawText(QRectF(0, y - metrics.height() / 2, plot.left() - 6, metrics.height()),
                          Qt::AlignRight | Qt::AlignVCenter, label);
    }
}

void ChartItem::paintLine(QPainter *painter, const QRectF &plot) {
    double xLo = INFINITY, xHi = -INFINITY, yLo = INFINITY, yHi = -INFINITY;
    for (const QVariant &s : m_series) {
        const QVariantList pts = s.toMap().value("points").toList();
        for (qsizetype i = 0; i + 1 < pts.size(); i += 2) {
            xLo = std::min(xLo, pts[i].toDouble());
            xHi = std::max(xHi, pts[i].toDouble());
            yLo = std::min(yLo, pts[i + 1].toDouble());
            yHi = std::max(yHi, pts[i + 1].toDouble());
        }
    }
    if (m_yMax > m_yMin) {
        yLo = m_yMin;
        yHi = m_yMax;
    } else {
        const double step = niceStep(yHi - yLo, 4);
        yLo = std::floor(yLo / step) * step;
        yHi = std::ceil(yHi / step) * step;
        if (yHi <= yLo)
            yHi = yLo + step;
    }
    if (xHi <= xLo)
        xHi = xLo + 1;
    paintYAxis(painter, plot, yLo, yHi);
    auto map = [&](double x, double y) {
        return QPointF(plot.left() + (x - xLo) / (xHi - xLo) * plot.width(),
                       plot.bottom() - (std::clamp(y, yLo, yHi) - yLo) / (yHi - yLo) * plot.height());
    };
    for (const QVariant &sv : m_series) {
        const QVariantMap s = sv.toMap();
        const QVariantList pts = s.value("points").toList();
        const QColor color = s.value("color").value<QColor>();
        if (s.value("dots").toBool()) {
            painter->setPen(Qt::NoPen);
            QColor dot = color;
            dot.setAlphaF(0.5);
            painter->setBrush(dot);
            for (qsizetype i = 0; i + 1 < pts.size(); i += 2)
                painter->drawEllipse(map(pts[i].toDouble(), pts[i + 1].toDouble()), 2.5, 2.5);
            painter->setBrush(Qt::NoBrush);
        } else {
            QPainterPath path;
            for (qsizetype i = 0; i + 1 < pts.size(); i += 2) {
                const QPointF p = map(pts[i].toDouble(), pts[i + 1].toDouble());
                if (i == 0)
                    path.moveTo(p);
                else
                    path.lineTo(p);
            }
            painter->setPen(QPen(color, s.value("width", 2).toDouble(), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawPath(path);
        }
    }
}

void ChartItem::paintBars(QPainter *painter, const QRectF &plot) {
    double hi = 0;
    for (const QVariant &b : m_bars)
        hi = std::max(hi, b.toMap().value("value").toDouble());
    double lo = 0;
    if (m_yMax > m_yMin) {
        lo = m_yMin;
        hi = m_yMax;
    } else {
        const double step = niceStep(hi, 4);
        hi = std::max(step, std::ceil(hi / step) * step);
    }
    paintYAxis(painter, plot, lo, hi);
    const QFontMetricsF metrics(m_font);
    const double slot = plot.width() / static_cast<double>(m_bars.size());
    const double barWidth = std::max(1.0, slot * 0.7);
    for (qsizetype i = 0; i < m_bars.size(); ++i) {
        const QVariantMap b = m_bars[i].toMap();
        const double v = std::clamp(b.value("value").toDouble(), lo, hi);
        const double h = (v - lo) / (hi - lo) * plot.height();
        const double x = plot.left() + slot * static_cast<double>(i) + (slot - barWidth) / 2;
        const QColor color = b.contains("color") ? b.value("color").value<QColor>() : m_barColor;
        painter->fillRect(QRectF(x, plot.bottom() - h, barWidth, h), color);
        painter->setPen(m_textColor);
        painter->drawText(QRectF(x - slot * 0.15, plot.bottom() + 2, slot, metrics.height() * 1.5),
                          Qt::AlignHCenter | Qt::AlignTop, b.value("label").toString());
    }
}
