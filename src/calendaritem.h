#pragma once

#include <QColor>
#include <QFont>
#include <QQuickPaintedItem>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <vector>

// The practice calendar of keybr-lesson-ui's Calendar: a block of days for
// each month, a day shaded by the effort made on it. Blocks wrap to the
// item's width and `implicitHeight` follows, so `height: implicitHeight`
// shows all of them.
class CalendarItem : public QQuickPaintedItem {
    Q_OBJECT
    // [{ year, month, offset (days the first one is after Monday), days: [{ day, count, effort, ... }] }].
    Q_PROPERTY(QVariantList months MEMBER m_months NOTIFY monthsChanged)
    // Seven names, Monday first.
    Q_PROPERTY(QStringList weekdayNames MEMBER m_weekdayNames NOTIFY appearanceChanged)
    Q_PROPERTY(QColor textColor MEMBER m_textColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor mutedColor MEMBER m_mutedColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor cellColor MEMBER m_cellColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor captionColor MEMBER m_captionColor NOTIFY appearanceChanged)
    // Header row background, and the size of a cell (also of the caption and
    // the header row, as keybr's 1.5rem table cells); 0 sizes cells by the font.
    Q_PROPERTY(QColor headerColor MEMBER m_headerColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor borderColor MEMBER m_borderColor NOTIFY appearanceChanged)
    Q_PROPERTY(double cellSize MEMBER m_cellSize NOTIFY appearanceChanged)
    Q_PROPERTY(QColor activeColor MEMBER m_activeColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor activeTextColor MEMBER m_activeTextColor NOTIFY appearanceChanged)
    Q_PROPERTY(QFont font MEMBER m_font NOTIFY appearanceChanged)
    // The day under the pointer, its map from `months` with `year`, `month`
    // and the cell's `x`, `y`, `width` and `height` added; empty off the days.
    Q_PROPERTY(QVariantMap hovered READ hovered NOTIFY hoveredChanged)

public:
    explicit CalendarItem(QQuickItem *parent = nullptr);
    static void registerQmlType();
    void paint(QPainter *painter) override;
    QVariantMap hovered() const { return m_hovered; }

signals:
    void monthsChanged();
    void appearanceChanged();
    void hoveredChanged();

protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;

private:
    struct Layout {
        double cell = 22;
        double captionHeight = 0, headerHeight = 0, blockWidth = 0, blockHeight = 0, gap = 14;
        int columns = 1;
    };
    Layout layout() const;
    QPointF blockOrigin(const Layout &l, int block) const;
    void relayout();
    void setHovered(const QVariantMap &day);

    QVariantList m_months;
    QStringList m_weekdayNames;
    double m_cellSize = 0;
    QColor m_headerColor = Qt::darkGray, m_borderColor = Qt::darkGray;
    QColor m_textColor = Qt::white, m_mutedColor = Qt::gray, m_cellColor = Qt::darkGray, m_captionColor = Qt::darkGray;
    QColor m_activeColor = Qt::yellow, m_activeTextColor = Qt::black;
    QFont m_font;
    QVariantMap m_hovered;
};
