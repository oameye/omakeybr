#pragma once

#include <QColor>
#include <QFont>
#include <QQuickPaintedItem>
#include <QVariantList>

// Charts for the profile, drawn in the theme's colors. A line chart takes
// series of points; a bar chart takes labeled values. Both draw a light grid
// with labeled axes, and nothing but a message when there is no data.
class ChartItem : public QQuickPaintedItem {
    Q_OBJECT
    // Line: [{ points: [x0, y0, x1, y1, ...], color, dots, width }].
    Q_PROPERTY(QVariantList series MEMBER m_series NOTIFY changed)
    // Bar: [{ label, value, color (optional) }].
    Q_PROPERTY(QVariantList bars MEMBER m_bars NOTIFY changed)
    Q_PROPERTY(QString kind MEMBER m_kind NOTIFY changed) // "line" or "bar"
    Q_PROPERTY(QColor textColor MEMBER m_textColor NOTIFY changed)
    Q_PROPERTY(QColor gridColor MEMBER m_gridColor NOTIFY changed)
    Q_PROPERTY(QColor barColor MEMBER m_barColor NOTIFY changed)
    Q_PROPERTY(QFont font MEMBER m_font NOTIFY changed)
    Q_PROPERTY(QString emptyText MEMBER m_emptyText NOTIFY changed)
    // Fixed y range when yMax > yMin; otherwise it fits the data.
    Q_PROPERTY(double yMin MEMBER m_yMin NOTIFY changed)
    Q_PROPERTY(double yMax MEMBER m_yMax NOTIFY changed)
    Q_PROPERTY(int yDecimals MEMBER m_yDecimals NOTIFY changed)
    Q_PROPERTY(QString ySuffix MEMBER m_ySuffix NOTIFY changed)

public:
    explicit ChartItem(QQuickItem *parent = nullptr);
    static void registerQmlType();
    void paint(QPainter *painter) override;

signals:
    void changed();

private:
    void paintLine(QPainter *painter, const QRectF &plot);
    void paintBars(QPainter *painter, const QRectF &plot);
    void paintYAxis(QPainter *painter, const QRectF &plot, double lo, double hi);

    QVariantList m_series;
    QVariantList m_bars;
    QString m_kind = "line";
    QColor m_textColor = Qt::gray, m_gridColor = Qt::darkGray, m_barColor = Qt::yellow;
    QFont m_font;
    QString m_emptyText;
    double m_yMin = 0, m_yMax = 0;
    int m_yDecimals = 0;
    QString m_ySuffix;
};
