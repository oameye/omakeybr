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
    // Left axis labels; off for charts whose values are only relative.
    Q_PROPERTY(bool leftLabels MEMBER m_leftLabels NOTIFY changed)
    // Lesson-number style labels under a line chart.
    Q_PROPERTY(bool showXTicks MEMBER m_showXTicks NOTIFY changed)
    // A second axis on the right, labels only, over rightMin..rightMax when
    // rightMax > rightMin. A series can carry its own `yMin` and `yMax` to be
    // scaled to the full height on an axis of its own.
    Q_PROPERTY(double rightMin MEMBER m_rightMin NOTIFY changed)
    Q_PROPERTY(double rightMax MEMBER m_rightMax NOTIFY changed)
    Q_PROPERTY(int rightDecimals MEMBER m_rightDecimals NOTIFY changed)
    Q_PROPERTY(QString rightSuffix MEMBER m_rightSuffix NOTIFY changed)
    // Share of a bar's slot it fills: 1 makes a histogram.
    Q_PROPERTY(double barRatio MEMBER m_barRatio NOTIFY changed)
    // Bar entries may carry `overlay`, 0 to 1 of the height, joined into a line.
    Q_PROPERTY(QColor overlayColor MEMBER m_overlayColor NOTIFY changed)
    // Vertical lines over a bar chart: [{ position (0 to 1 of the width), label, color }].
    Q_PROPERTY(QVariantList markers MEMBER m_markers NOTIFY changed)

    // The kinds "histogram" and "rolling" draw keybr's report charts
    // (SpeedHistogram, RollingSpeedChart and kin of keybr-chart): a frame in
    // `gridColor` 5 lines each way inside margins of `lineHeight` pixels,
    // pixel-exact as upstream paints it, with `ticks` under it, `leftTicks`
    // and `rightTicks` beside it as lists of five labels.
    // Histogram: `bars` as [{value, overlay}] (both 0 to 1 of the height,
    // the overlay a cumulative curve in `thresholdColor`) and `thresholds`
    // as [{x (0 to 1 across, negative for none), label, y (0 to 1 up), yLabel}].
    // Rolling: `rolling` as {points: [x0, y0, ...], bumps: [x, ...], xMin,
    // xMax, yMin, yMax, average, averageLabel}.
    Q_PROPERTY(QStringList ticks MEMBER m_ticks NOTIFY changed)
    Q_PROPERTY(QStringList leftTicks MEMBER m_leftTicks NOTIFY changed)
    Q_PROPERTY(QStringList rightTicks MEMBER m_rightTicks NOTIFY changed)
    Q_PROPERTY(QVariantList thresholds MEMBER m_thresholds NOTIFY changed)
    Q_PROPERTY(QVariantMap rolling MEMBER m_rolling NOTIFY changed)
    Q_PROPERTY(double lineHeight MEMBER m_lineHeight NOTIFY changed)
    Q_PROPERTY(QColor speedColor MEMBER m_speedColor NOTIFY changed)
    Q_PROPERTY(QColor thresholdColor MEMBER m_thresholdColor NOTIFY changed)
    Q_PROPERTY(QColor accuracyColor MEMBER m_accuracyColor NOTIFY changed)
    Q_PROPERTY(QColor valueColor MEMBER m_valueColor NOTIFY changed)

    // keybr's empty charts, drawn instead of `emptyText` alone when no data
    // is given: "grid" (the line charts), "frame" (one framed histogram),
    // "frames" (the three frequency histograms) and "progress". The title
    // `emptyTitle` and the text `emptyText` sit in the middle in the fonts
    // `headerFont` and `subheaderFont`, in `gridColor`.
    Q_PROPERTY(QString emptyStyle MEMBER m_emptyStyle NOTIFY changed)
    Q_PROPERTY(QString emptyTitle MEMBER m_emptyTitle NOTIFY changed)
    Q_PROPERTY(QFont headerFont MEMBER m_headerFont NOTIFY changed)
    Q_PROPERTY(QFont subheaderFont MEMBER m_subheaderFont NOTIFY changed)
    // Labels of the keys under (frames) or beside (progress) the chart, in `keyFont`.
    Q_PROPERTY(QStringList letters MEMBER m_letters NOTIFY changed)
    Q_PROPERTY(QFont keyFont MEMBER m_keyFont NOTIFY changed)
    // kind "progress", keybr's ProgressOverviewChart: {letters, count, rows:
    // [[lesson, confidence, ...]]}, a row per letter with its confidence in
    // every lesson, painted from `slowColor` to `fastColor`.
    Q_PROPERTY(QVariantMap progress MEMBER m_progress NOTIFY changed)
    Q_PROPERTY(QColor slowColor MEMBER m_slowColor NOTIFY changed)
    Q_PROPERTY(QColor fastColor MEMBER m_fastColor NOTIFY changed)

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
    void paintRightAxis(QPainter *painter, const QRectF &plot);
    void paintXTicks(QPainter *painter, const QRectF &plot, double lo, double hi);
    QRectF plotRect() const;
    QRectF reportArea() const;
    void paintReport(QPainter *painter);
    void paintReportFrame(QPainter *painter, const QRectF &area);
    void paintReportTicks(QPainter *painter, const QRectF &area);
    void paintHistogram(QPainter *painter, const QRectF &area);
    void paintRolling(QPainter *painter, const QRectF &area);
    void paintProgress(QPainter *painter, const QRectF &area);
    void paintEmpty(QPainter *painter);
    void paintNoData(QPainter *painter, const QRectF &box);
    void paintFrame(QPainter *painter, const QRectF &box);
    void paintKeyTicks(QPainter *painter, const QRectF &box, bool left, double margin);

    QVariantList m_series;
    QVariantList m_bars;
    QString m_kind = "line";
    QColor m_textColor = Qt::gray, m_gridColor = Qt::darkGray, m_barColor = Qt::yellow;
    QFont m_font;
    QString m_emptyText;
    double m_yMin = 0, m_yMax = 0;
    int m_yDecimals = 0;
    QString m_ySuffix;
    bool m_leftLabels = true;
    bool m_showXTicks = false;
    double m_rightMin = 0, m_rightMax = 0;
    int m_rightDecimals = 0;
    QString m_rightSuffix;
    double m_barRatio = 0.7;
    QColor m_overlayColor = Qt::gray;
    QVariantList m_markers;
    QStringList m_ticks, m_leftTicks, m_rightTicks;
    QVariantList m_thresholds;
    QVariantMap m_rolling;
    double m_lineHeight = 16;
    QString m_emptyStyle, m_emptyTitle;
    QFont m_headerFont, m_subheaderFont, m_keyFont;
    QStringList m_letters;
    QVariantMap m_progress;
    QColor m_slowColor = Qt::red, m_fastColor = Qt::green;
    QColor m_speedColor = Qt::yellow, m_thresholdColor = Qt::gray, m_accuracyColor = Qt::red, m_valueColor = Qt::white;
};
