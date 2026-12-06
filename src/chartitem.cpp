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

// Decimals a label needs to tell neighboring multiples of `step` apart.
int decimalsFor(double step, int atLeast) {
    int d = 0;
    while (d < 4 && std::fabs(step * std::pow(10, d) - std::round(step * std::pow(10, d))) > 1e-6)
        ++d;
    return std::max(d, atLeast);
}
} // namespace

ChartItem::ChartItem(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    connect(this, &ChartItem::changed, this, [this] { update(); });
}

void ChartItem::registerQmlType() { qmlRegisterType<ChartItem>("Omakeybr", 1, 0, "ChartItem"); }

QRectF ChartItem::plotRect() const {
    const QFontMetricsF metrics(m_font);
    const double left = m_leftLabels ? metrics.horizontalAdvance("00000" + m_ySuffix) + 8 : metrics.horizontalAdvance("000") / 2 + 4;
    const double right = m_rightMax > m_rightMin ? metrics.horizontalAdvance("00000" + m_rightSuffix) + 8 : 4;
    return QRectF(left, metrics.height() / 2, width() - left - right, height() - metrics.height() * 2.2);
}

void ChartItem::paint(QPainter *painter) {
    painter->setFont(m_font);
    const QRectF plot = plotRect();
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
    for (double v = std::ceil(lo / step - 1e-9) * step; v <= hi + step * 1e-9; v += step) {
        const double y = plot.bottom() - (v - lo) / (hi - lo) * plot.height();
        painter->setPen(QPen(m_gridColor, 1));
        painter->drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        if (!m_leftLabels)
            continue;
        painter->setPen(m_textColor);
        const QString label = locale.toString(v, 'f', decimalsFor(step, m_yDecimals)) + m_ySuffix;
        painter->drawText(QRectF(0, y - metrics.height() / 2, plot.left() - 6, metrics.height()),
                          Qt::AlignRight | Qt::AlignVCenter, label);
    }
}

void ChartItem::paintRightAxis(QPainter *painter, const QRectF &plot) {
    if (m_rightMax <= m_rightMin)
        return;
    const QFontMetricsF metrics(m_font);
    const double step = niceStep(m_rightMax - m_rightMin, 4);
    const QLocale locale;
    painter->setPen(m_textColor);
    for (double v = std::ceil(m_rightMin / step - 1e-9) * step; v <= m_rightMax + step * 1e-9; v += step) {
        const double y = plot.bottom() - (v - m_rightMin) / (m_rightMax - m_rightMin) * plot.height();
        painter->drawText(QRectF(plot.right() + 6, y - metrics.height() / 2, width() - plot.right() - 6, metrics.height()),
                          Qt::AlignLeft | Qt::AlignVCenter | Qt::TextDontClip,
                          locale.toString(v, 'f', decimalsFor(step, m_rightDecimals)) + m_rightSuffix);
    }
}

void ChartItem::paintXTicks(QPainter *painter, const QRectF &plot, double lo, double hi) {
    const QFontMetricsF metrics(m_font);
    const double step = std::max(1.0, std::round(niceStep(hi - lo, 5)));
    const QLocale locale;
    painter->setPen(m_textColor);
    for (double v = std::ceil(lo / step - 1e-9) * step; v <= hi + 1e-9; v += step) {
        const double x = plot.left() + (v - lo) / (hi - lo) * plot.width();
        painter->drawText(QRectF(x - 40, plot.bottom() + 4, 80, metrics.height()), Qt::AlignHCenter | Qt::AlignTop | Qt::TextDontClip,
                          locale.toString(static_cast<qlonglong>(v)));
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
    paintRightAxis(painter, plot);
    if (m_showXTicks)
        paintXTicks(painter, plot, xLo, xHi);
    for (const QVariant &sv : m_series) {
        const QVariantMap s = sv.toMap();
        const double lo = s.value("yMax").toDouble() > s.value("yMin").toDouble() ? s.value("yMin").toDouble() : yLo;
        const double hi = s.value("yMax").toDouble() > s.value("yMin").toDouble() ? s.value("yMax").toDouble() : yHi;
        auto map = [&](double x, double y) {
            return QPointF(plot.left() + (x - xLo) / (xHi - xLo) * plot.width(),
                           plot.bottom() - (std::clamp(y, lo, hi) - lo) / (hi - lo) * plot.height());
        };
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
    paintRightAxis(painter, plot);
    const QFontMetricsF metrics(m_font);
    const double slot = plot.width() / static_cast<double>(m_bars.size());
    const double barWidth = std::max(1.0, slot * m_barRatio);
    QPainterPath overlay;
    bool overlayStarted = false;
    for (qsizetype i = 0; i < m_bars.size(); ++i) {
        const QVariantMap b = m_bars[i].toMap();
        const double v = std::clamp(b.value("value").toDouble(), lo, hi);
        const double h = (v - lo) / (hi - lo) * plot.height();
        const double x = plot.left() + slot * static_cast<double>(i) + (slot - barWidth) / 2;
        const QColor color = b.contains("color") ? b.value("color").value<QColor>() : m_barColor;
        painter->fillRect(QRectF(x, plot.bottom() - h, barWidth, h), color);
        if (b.contains("overlay")) {
            const QPointF p(x + barWidth / 2, plot.bottom() - std::clamp(b.value("overlay").toDouble(), 0.0, 1.0) * plot.height());
            if (overlayStarted)
                overlay.lineTo(p);
            else
                overlay.moveTo(p);
            overlayStarted = true;
        }
        const QString label = b.value("label").toString();
        if (!label.isEmpty()) {
            painter->setPen(m_textColor);
            // A label may be wider than its bar, which is how a histogram
            // of hundreds of thin bars labels only a few of them.
            painter->drawText(QRectF(x + barWidth / 2 - 40, plot.bottom() + 2, 80, metrics.height() * 1.5),
                              Qt::AlignHCenter | Qt::AlignTop | Qt::TextDontClip, label);
        }
    }
    if (overlayStarted) {
        painter->setPen(QPen(m_overlayColor, 1.5));
        painter->drawPath(overlay);
    }
    for (const QVariant &mv : m_markers) {
        const QVariantMap marker = mv.toMap();
        const double x = plot.left() + std::clamp(marker.value("position").toDouble(), 0.0, 1.0) * plot.width();
        const QColor color = marker.value("color").value<QColor>();
        painter->setPen(QPen(color, 1.5));
        painter->drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
        // The label sits beside the line, on the side with room for it.
        const QString label = marker.value("label").toString();
        const double w = metrics.horizontalAdvance(label);
        const bool right = x + 6 + w <= plot.right();
        painter->drawText(QRectF(right ? x + 5 : x - 5 - w, plot.top() + 2, w + 2, metrics.height()),
                          Qt::AlignLeft | Qt::AlignTop | Qt::TextDontClip, label);
    }
}
