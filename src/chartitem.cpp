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
    if (m_kind == "progress") {
        paintReport(painter);
        return;
    }
    if (m_kind == "histogram" || m_kind == "rolling") {
        paintReport(painter);
        return;
    }
    const bool empty = m_kind == "bar" ? m_bars.isEmpty() : std::none_of(m_series.begin(), m_series.end(), [](const QVariant &s) {
        return s.toMap().value("points").toList().size() >= 2;
    });
    if (empty) {
        if (!m_emptyStyle.isEmpty()) {
            paintEmpty(painter);
            return;
        }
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

// `chartArea` in keybr-chart/lib/Chart.tsx: margins of 5 and 2 line heights.
QRectF ChartItem::reportArea() const {
    const double h = m_lineHeight * 5, v = m_lineHeight * 2;
    return QRectF(std::round(h), std::round(v), std::round(width() - h * 2), std::round(height() - v * 2));
}

void ChartItem::paintReport(QPainter *painter) {
    const QRectF area = reportArea();
    if (area.width() <= 0 || area.height() <= 0)
        return;
    // RollingSpeedChart draws from the second character, which is one point.
    const bool empty = m_kind == "histogram" ? m_bars.isEmpty()
        : m_kind == "progress"               ? m_progress.value("rows").toList().isEmpty()
                                             : m_rolling.value("points").toList().size() < 2;
    if (empty) {
        if (!m_emptyStyle.isEmpty()) {
            paintEmpty(painter);
            return;
        }
        painter->setPen(m_textColor);
        painter->drawText(boundingRect(), Qt::AlignCenter, m_emptyText);
        return;
    }
    if (m_kind == "progress") {
        paintProgress(painter, area);
        return;
    }
    paintReportFrame(painter, area);
    if (m_kind == "histogram")
        paintHistogram(painter, area);
    else
        paintRolling(painter, area);
    paintReportTicks(painter, area);
}

// `Rect.round()` of keybr-widget on a row of `hBoxes` (or a column of `vBoxes`):
// the slot of item `index` of `count` in `area`, `margin` apart.
static QRectF slot(const QRectF &area, int index, int count, double margin, bool rows) {
    if (count == 1)
        return QRectF(std::round(area.x()), std::round(area.y()), std::round(area.width()), std::round(area.height()));
    if (rows) {
        const double size = (area.height() + margin) / count;
        return QRectF(std::round(area.x()), std::round(area.y() + index * size), std::round(area.width()), std::round(size - margin));
    }
    const double size = (area.width() + margin) / count;
    return QRectF(std::round(area.x() + index * size), std::round(area.y()), std::round(size - margin), std::round(area.height()));
}

// `paintFrame`: a one pixel outline just outside the box.
void ChartItem::paintFrame(QPainter *painter, const QRectF &box) {
    painter->fillRect(QRectF(box.x() - 1, box.y() - 1, box.width() + 2, 1), m_gridColor);
    painter->fillRect(QRectF(box.x() - 1, box.y() + box.height(), box.width() + 2, 1), m_gridColor);
    painter->fillRect(QRectF(box.x() - 1, box.y() - 1, 1, box.height() + 2), m_gridColor);
    painter->fillRect(QRectF(box.x() + box.width(), box.y() - 1, 1, box.height() + 2), m_gridColor);
}

// `paintKeyTicks`: the letters beside (left) or under the box, one to a slot.
void ChartItem::paintKeyTicks(QPainter *painter, const QRectF &box, bool left, double margin) {
    painter->setFont(m_keyFont);
    painter->setPen(m_valueColor);
    const QFontMetricsF metrics(m_keyFont);
    const int count = m_letters.size();
    for (int i = 0; i < count; ++i) {
        const QRectF r = slot(box, i, count, margin, left);
        if (left) {
            painter->drawText(QRectF(box.x() - 4 - 100, r.y() + r.height() / 2 - metrics.height() / 2, 100, metrics.height()),
                              Qt::AlignRight | Qt::AlignVCenter | Qt::TextDontClip, m_letters[i]);
        } else {
            painter->drawText(QRectF(r.x() + r.width() / 2 - 50, box.y() + box.height() + 3, 100, metrics.height()),
                              Qt::AlignHCenter | Qt::AlignTop | Qt::TextDontClip, m_letters[i]);
        }
    }
    painter->setFont(m_font);
}

// `paintNoData`: the title just above the middle of the box, the text just below.
void ChartItem::paintNoData(QPainter *painter, const QRectF &box) {
    painter->setPen(m_gridColor);
    painter->setFont(m_headerFont);
    const QFontMetricsF header(m_headerFont);
    painter->drawText(QRectF(box.center().x() - 400, box.center().y() - header.height(), 800, header.height()),
                      Qt::AlignHCenter | Qt::AlignBottom | Qt::TextDontClip, m_emptyTitle);
    painter->setFont(m_subheaderFont);
    const QFontMetricsF sub(m_subheaderFont);
    painter->drawText(QRectF(box.center().x() - 400, box.center().y(), 800, sub.height()),
                      Qt::AlignHCenter | Qt::AlignTop | Qt::TextDontClip, m_emptyText);
    painter->setFont(m_font);
}

// The empty charts of keybr-chart: what each paints without data.
void ChartItem::paintEmpty(QPainter *painter) {
    const QRectF area = reportArea();
    if (area.width() <= 0 || area.height() <= 0)
        return;
    if (m_emptyStyle == "grid") {
        paintReportFrame(painter, area);
        paintNoData(painter, area);
    } else if (m_emptyStyle == "frame") {
        paintFrame(painter, area);
        paintKeyTicks(painter, area, false, 5);
        paintNoData(painter, area);
    } else if (m_emptyStyle == "frames") {
        // `boxes` of KeyFrequencyHistogram.tsx.
        const double h = area.height();
        const QRectF hit(area.x(), area.y(), area.width(), h * 0.34);
        const QRectF miss(area.x(), hit.bottom() + 10, area.width(), h * 0.33 - 10);
        const QRectF ratio(area.x(), miss.bottom() + 10, area.width(), h * 0.33 - 10);
        for (const QRectF &b : {hit, miss, ratio})
            paintFrame(painter, QRectF(std::round(b.x()), std::round(b.y()), std::round(b.width()), std::round(b.height())));
        paintKeyTicks(painter, area, false, 5);
        paintNoData(painter, hit);
    } else if (m_emptyStyle == "progress") {
        const int count = m_letters.size();
        for (int i = 0; i < count; ++i) {
            const QRectF r = slot(area, i, count, 4, true);
            painter->fillRect(QRectF(r.x(), r.y() + r.height() / 2, r.width(), 1), m_gridColor);
        }
        paintNoData(painter, area);
        paintFrame(painter, area);
        paintKeyTicks(painter, area, true, 4);
    }
}

// `paintGraph` of ProgressOverviewChart.tsx: every row is the letter's
// confidence by lesson, resampled to the row's width by nearest neighbour.
void ChartItem::paintProgress(QPainter *painter, const QRectF &area) {
    const QVariantList rows = m_progress.value("rows").toList();
    const int count = m_progress.value("count").toInt();
    const int n = static_cast<int>(rows.size());
    for (int i = 0; i < n; ++i) {
        const QRectF r = slot(area, i, n, 4, true);
        painter->fillRect(QRectF(r.x(), r.y() + r.height() / 2, r.width(), 1), m_gridColor);
    }
    for (int i = 0; i < 5; ++i)
        painter->fillRect(QRectF(std::round(area.x() + area.width() / 4 * i), area.y(), 1, area.height()), m_gridColor);
    const QFontMetricsF metrics(m_font);
    painter->setPen(m_valueColor);
    for (int i = 0; i < 5; ++i) {
        const double x = std::round(area.x() + area.width() / 4 * i);
        const double v = 1 + (count - 1) * i / 4.0;
        painter->drawText(QRectF(x - 100, area.bottom() + 5, 200, metrics.height()), Qt::AlignHCenter | Qt::AlignTop | Qt::TextDontClip,
                          QLocale().toString(static_cast<qlonglong>(std::round(v))));
    }
    for (int i = 0; i < n; ++i) {
        const QRectF r = slot(area, i, n, 4, true);
        const int w = static_cast<int>(std::floor(r.width()));
        if (w <= 0 || count <= 0)
            continue;
        std::vector<double> data(count, -1);
        const QVariantList row = rows[i].toList();
        for (qsizetype k = 0; k + 1 < row.size(); k += 2) {
            const int index = row[k].toInt();
            if (index >= 0 && index < count)
                data[index] = row[k + 1].toDouble();
        }
        const double ratio = static_cast<double>(count) / w;
        for (int x = 0; x < w; ++x) {
            const double value = data[static_cast<size_t>(std::floor(x * ratio))];
            if (value < 0)
                continue;
            const double t = std::clamp(value, 0.0, 1.0);
            const QColor color = QColor::fromRgbF(m_slowColor.redF() + (m_fastColor.redF() - m_slowColor.redF()) * t,
                                                  m_slowColor.greenF() + (m_fastColor.greenF() - m_slowColor.greenF()) * t,
                                                  m_slowColor.blueF() + (m_fastColor.blueF() - m_slowColor.blueF()) * t);
            painter->fillRect(QRectF(r.x() + x, r.y(), 1, r.height()), color);
        }
    }
    paintFrame(painter, area);
    paintKeyTicks(painter, area, true, 4);
}

// `paintGrid` and `paintAxis`: five lines each way, thick axes left and below.
void ChartItem::paintReportFrame(QPainter *painter, const QRectF &area) {
    for (int i = 0; i < 5; ++i) {
        painter->fillRect(QRectF(area.x(), std::round(area.y() + area.height() - area.height() / 4 * i), area.width(), 1), m_gridColor);
        painter->fillRect(QRectF(std::round(area.x() + area.width() / 4 * i), area.y(), 1, area.height()), m_gridColor);
    }
    painter->fillRect(QRectF(area.x() - 1, area.y() - 20, 3, area.height() + 20), m_gridColor);
    painter->fillRect(QRectF(area.x(), area.y() + area.height() - 1, area.width() + 20, 3), m_gridColor);
}

// `paintTicks`: labels under, left of and right of the frame.
void ChartItem::paintReportTicks(QPainter *painter, const QRectF &area) {
    const QFontMetricsF metrics(m_font);
    const double h = metrics.height();
    auto vertical = [&](const QStringList &labels, double x, int flags, const QColor &color) {
        painter->setPen(color);
        for (int i = 0; i < labels.size() && i < 5; ++i) {
            const double y = std::round(area.y() + area.height() - area.height() / 4 * i);
            painter->drawText(QRectF(flags & Qt::AlignRight ? x - 200 : x, y - h / 2, 200, h), flags | Qt::AlignVCenter | Qt::TextDontClip, labels[i]);
        }
    };
    painter->setPen(m_valueColor);
    for (int i = 0; i < m_ticks.size() && i < 5; ++i) {
        const double x = std::round(area.x() + area.width() / 4 * i);
        painter->drawText(QRectF(x - 100, area.bottom() + 5, 200, h), Qt::AlignHCenter | Qt::AlignTop | Qt::TextDontClip, m_ticks[i]);
    }
    vertical(m_leftTicks, area.x() - 5, Qt::AlignRight, m_valueColor);
    vertical(m_rightTicks, area.right() + 5, Qt::AlignLeft, m_thresholdColor);
}

// `paintPmfHistogram`, `paintCdfHistogram` and the threshold lines of SpeedHistogram.tsx.
void ChartItem::paintHistogram(QPainter *painter, const QRectF &area) {
    const qsizetype n = m_bars.size();
    const double w = std::ceil(area.width() / std::max<qsizetype>(1, n - 1));
    for (qsizetype i = 0; i < n; ++i) {
        const QVariantMap bar = m_bars[i].toMap();
        const double x = area.x() + std::round(static_cast<double>(i) / static_cast<double>(n) * area.width());
        const double y = std::round(bar.value("value").toDouble() * area.height());
        painter->fillRect(QRectF(x, area.y() + area.height() - y, w, y), m_speedColor);
        if (bar.contains("overlay")) {
            const double c = std::round(bar.value("overlay").toDouble() * area.height());
            painter->fillRect(QRectF(x, area.y() + area.height() - c - 1, w, 1), m_thresholdColor);
        }
    }
    const QFontMetricsF metrics(m_font);
    for (const QVariant &tv : m_thresholds) {
        const QVariantMap t = tv.toMap();
        if (t.value("x").toDouble() < 0)
            continue;
        const double x = area.x() + std::round(t.value("x").toDouble() * area.width());
        painter->fillRect(QRectF(x, area.y() - 10, 1, area.height() + 20), m_valueColor);
        painter->setPen(m_valueColor);
        painter->drawText(QRectF(x + 5, area.bottom() - 5 - metrics.height(), 300, metrics.height()),
                          Qt::AlignLeft | Qt::AlignBottom | Qt::TextDontClip, t.value("label").toString());
        const double y = std::round(t.value("y").toDouble() * area.height());
        painter->fillRect(QRectF(area.x() - 10, area.y() + area.height() - y, area.width() + 20, 1), m_thresholdColor);
        painter->setPen(m_thresholdColor);
        painter->drawText(QRectF(area.right() - 5 - 300, area.y() + area.height() - y - 5 - metrics.height(), 300, metrics.height()),
                          Qt::AlignRight | Qt::AlignBottom | Qt::TextDontClip, t.value("yLabel").toString());
    }
}

// RollingSpeedChart.tsx: a dot for each speed, the average as a line, and a
// line with a dot below it at each typo.
void ChartItem::paintRolling(QPainter *painter, const QRectF &area) {
    const QVariantList points = m_rolling.value("points").toList();
    const double xMin = m_rolling.value("xMin").toDouble(), xMax = m_rolling.value("xMax").toDouble();
    const double yMin = m_rolling.value("yMin").toDouble(), yMax = m_rolling.value("yMax").toDouble();
    auto px = [&](double v) { return area.x() + (xMax > xMin ? (v - xMin) / (xMax - xMin) : 0) * area.width(); };
    auto py = [&](double v) { return area.y() + (area.height() - (yMax > yMin ? (v - yMin) / (yMax - yMin) : 0) * area.height()); };
    const qsizetype count = points.size() / 2;
    const double r = std::round(std::min(std::max(area.width() / static_cast<double>(count), 2.0), 6.0));
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_speedColor);
    for (qsizetype i = 0; i + 1 < points.size(); i += 2)
        painter->drawEllipse(QPointF(px(points[i].toDouble()), py(points[i + 1].toDouble())), r, r);
    const QFontMetricsF metrics(m_font);
    const double y = std::round(py(m_rolling.value("average").toDouble()));
    painter->fillRect(QRectF(area.x() - 10, y, area.width() + 20, 1), m_thresholdColor);
    painter->setPen(m_thresholdColor);
    painter->drawText(QRectF(area.right() + 15, y - metrics.height() / 2, 300, metrics.height()),
                      Qt::AlignLeft | Qt::AlignVCenter | Qt::TextDontClip, m_rolling.value("averageLabel").toString());
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_accuracyColor);
    for (const QVariant &bump : m_rolling.value("bumps").toList()) {
        const double x = std::round(px(bump.toDouble()));
        painter->fillRect(QRectF(x, area.y(), 1, area.height()), m_accuracyColor);
        painter->drawEllipse(QPointF(x, area.y() + area.height()), r, r);
    }
    painter->setBrush(Qt::NoBrush);
}
