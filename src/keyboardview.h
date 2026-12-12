#pragma once

#include <QColor>
#include <QFont>
#include <QHash>
#include <QPainterPath>
#include <QQuickPaintedItem>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QVariantAnimation>
#include <QVariantList>
#include <QVariantMap>

#include <memory>
#include <vector>

#include "keyboard.h"
#include "layoutdesigner.h"



// The virtual keyboard, keybr-keyboard-ui's VirtualKeyboard with its key,
// zones, pointers and heatmap layers. Sizes follow upstream's key units (40
// per key, 2 gap, 15 margin) and everything scales to the item's width;
// `implicitHeight` follows the width so `height: implicitHeight` keeps the
// keyboard's proportions.
class KeyboardView : public QQuickPaintedItem {
    Q_OBJECT
    // Ids as in the settings "keyboard.layout", "keyboard.geometry" and
    // "keyboard.zones". An id that is empty or does not fit falls back as
    // KeyboardOptions does: the layout's first geometry, the geometry's first zones.
    Q_PROPERTY(QString layoutId READ layoutId WRITE setLayoutId NOTIFY keyboardChanged)
    Q_PROPERTY(QString geometryId READ geometryId WRITE setGeometryId NOTIFY keyboardChanged)
    Q_PROPERTY(QString zonesId READ zonesId WRITE setZonesId NOTIFY keyboardChanged)
    // KeyboardEvent.code names of the keys held down, such as "KeyA".
    // Shows the designer's custom layout on the ANSI 101 geometry, as keybr's
    // CustomLayoutProvider does, instead of the layout of `layoutId`.
    Q_PROPERTY(LayoutDesigner *designer READ designer WRITE setDesigner NOTIFY keyboardChanged)
    // Whether a click on a key says so with `keyClicked`: KeyLayer's `onKeyClick`.
    Q_PROPERTY(bool interactive READ interactive WRITE setInteractive NOTIFY interactiveChanged)
    Q_PROPERTY(QStringList depressedKeys READ depressedKeys WRITE setDepressedKeys NOTIFY depressedKeysChanged)
    // The code point to type next, 0 for none. Its key, its dead key and the
    // Shift or Alt of the other hand are highlighted.
    Q_PROPERTY(int nextCodePoint READ nextCodePoint WRITE setNextCodePoint NOTIFY nextCodePointChanged)
    // Colors keys by finger with `zoneColors`.
    // How long the next key waits before its pointer shows, in milliseconds:
    // PointersLayer.tsx's `delay`, a second unless a preview wants it sooner.
    Q_PROPERTY(int pointerDelay MEMBER m_pointerDelayMs NOTIFY appearanceChanged)
    Q_PROPERTY(bool showZones READ showZones WRITE setShowZones NOTIFY appearanceChanged)
    // Heat per character, 0 to 1, as {"a": 0.3, "e": 1}. A key is a single
    // character, or a code point in decimal ("233"). Painted as a circle on
    // the key in `heatmapColor`; an empty map draws none.
    Q_PROPERTY(QVariantMap heatmap READ heatmap WRITE setHeatmap NOTIFY heatmapChanged)
    Q_PROPERTY(QColor heatmapColor MEMBER m_heatmapColor NOTIFY appearanceChanged)
    // A second heat, `missHeatmap`, in `missColor`, as upstream's profile page
    // draws hits as the top left half circle of a key and misses as the bottom
    // right one. Off, only `heatmap` is drawn, as a full circle.
    Q_PROPERTY(QVariantMap missHeatmap READ missHeatmap WRITE setMissHeatmap NOTIFY heatmapChanged)
    Q_PROPERTY(QColor missColor MEMBER m_missColor NOTIFY appearanceChanged)
    Q_PROPERTY(bool splitHeatmap MEMBER m_splitHeatmap NOTIFY appearanceChanged)
    // Takes the heat as counts, which add up per key and are then scaled so
    // the least is 0 and the most 1, as HeatmapLayer.tsx's `normalize` does.
    Q_PROPERTY(bool normalizeHeatmap READ normalizeHeatmap WRITE setNormalizeHeatmap NOTIFY heatmapChanged)
    Q_PROPERTY(QColor frameColor MEMBER m_frameColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor keyColor MEMBER m_keyColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor keyTextColor MEMBER m_keyTextColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor deadTextColor MEMBER m_deadTextColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor ligatureTextColor MEMBER m_ligatureTextColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor accentColor MEMBER m_accentColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor accentTextColor MEMBER m_accentTextColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor depressedColor MEMBER m_depressedColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor depressedTextColor MEMBER m_depressedTextColor NOTIFY appearanceChanged)
    // Six colors in upstream's order: pinky, ring, middle, left index, right
    // index, thumb. Missing ones leave the key color.
    Q_PROPERTY(QVariantList zoneColors READ zoneColors WRITE setZoneColors NOTIFY appearanceChanged)
    Q_PROPERTY(QFont font READ font WRITE setFont NOTIFY appearanceChanged)

public:
    explicit KeyboardView(QQuickItem *parent = nullptr);
    // Makes `import Omakeybr` offer KeyboardView; the app and the tests call it.
    static void registerQmlType();

    QString layoutId() const { return m_layoutId; }
    void setLayoutId(const QString &id);
    QString geometryId() const { return m_geometryId; }
    void setGeometryId(const QString &id);
    QString zonesId() const { return m_zonesId; }
    void setZonesId(const QString &id);
    LayoutDesigner *designer() const { return m_designer; }
    void setDesigner(LayoutDesigner *designer);
    bool interactive() const { return m_interactive; }
    void setInteractive(bool interactive);
    QStringList depressedKeys() const { return m_depressedKeys; }
    void setDepressedKeys(const QStringList &codes);
    int nextCodePoint() const { return m_nextCodePoint; }
    void setNextCodePoint(int codePoint);
    bool showZones() const { return m_showZones; }
    void setShowZones(bool show);
    QVariantMap heatmap() const { return m_heatmapSource; }
    void setHeatmap(const QVariantMap &heatmap);
    QVariantMap missHeatmap() const { return m_missSource; }
    void setMissHeatmap(const QVariantMap &heatmap);
    bool normalizeHeatmap() const { return m_normalizeHeatmap; }
    void setNormalizeHeatmap(bool normalize);
    QVariantList zoneColors() const { return m_zoneColors; }
    void setZoneColors(const QVariantList &colors);
    QFont font() const { return m_font; }
    void setFont(const QFont &font);

    // The keyboard as resolved from the ids.
    const Keyboard &keyboard() const { return *m_keyboard; }
    // The frame in upstream's units, before scaling to the width.
    QSizeF frameSize() const { return m_frameSize; }

    void paint(QPainter *painter) override;

signals:
    void keyboardChanged();
    void interactiveChanged();
    // The id of the key under a click, such as "KeyA".
    void keyClicked(const QString &id);
    void depressedKeysChanged();
    void nextCodePointChanged();
    void heatmapChanged();
    void appearanceChanged();

protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    struct DrawnLabel {
        QString text;
        double x, y;
        char horizontal, vertical;
        int pixelSize;
        enum Role { Plain, Dead, Ligature } role;
    };
    struct DrawnKey {
        QString id;
        QRectF rect;        // In frame units.
        QPainterPath path;  // In key coordinates; empty for a plain rectangle.
        bool homing;
        std::optional<Zone> finger;
        QPointF center;
        std::vector<DrawnLabel> labels;
    };

    void rebuild();
    void updateHighlight();
    void updateHeat();
    using Heat = std::vector<std::pair<QPointF, double>>;
    Heat heatOf(const QVariantMap &source) const;
    void updateImplicitSize();
    static QPainterPath parseSvgPath(const QString &d);
    void drawLabel(QPainter *painter, const DrawnLabel &label, const QColor &color, double scale) const;

    QString keyAt(const QPointF &position) const;

    LayoutDesigner *m_designer = nullptr;
    QMetaObject::Connection m_designerConnection;
    bool m_interactive = false;
    QString m_pressedKey;
    QString m_layoutId = QStringLiteral("en-us");
    QString m_geometryId;
    QString m_zonesId;
    QStringList m_depressedKeys;
    QSet<QString> m_depressed;
    int m_nextCodePoint = 0;
    bool m_showZones = false;
    QVariantMap m_heatmapSource;
    QVariantMap m_missSource;
    bool m_splitHeatmap = false;
    bool m_normalizeHeatmap = false;
    QColor m_missColor = QColor(255, 60, 60, 170);
    QVariantList m_zoneColors;
    QFont m_font;
    QColor m_heatmapColor = QColor(255, 120, 60, 170);
    QColor m_frameColor = QColor(0x1e, 0x21, 0x27);
    QColor m_keyColor = QColor(0x3b, 0x40, 0x4c);
    QColor m_keyTextColor = QColor(0xd8, 0xde, 0xe9);
    QColor m_deadTextColor = QColor(0xeb, 0xcb, 0x8b);
    QColor m_ligatureTextColor = QColor(0xa3, 0xbe, 0x8c);
    QColor m_accentColor = QColor(0x88, 0xc0, 0xd0);
    QColor m_accentTextColor = QColor(0x1e, 0x21, 0x27);
    QColor m_depressedColor = QColor(0x81, 0xa1, 0xc1);
    QColor m_depressedTextColor = QColor(0x1e, 0x21, 0x27);

    std::unique_ptr<Keyboard> m_keyboard;
    std::vector<DrawnKey> m_keys;
    QSizeF m_frameSize;
    QSet<QString> m_nextKeys;     // The key and its dead key.
    QSet<QString> m_modifierKeys; // Shift or Alt on the other hand.
    Heat m_heat;     // Key center and 0..1 heat.
    Heat m_missHeat; // The same for `missHeatmap`.
    // PointersLayer.tsx: the pointer appears a second after the next key
    // changes, then grows in over half a second.
    QTimer m_pointerDelay;
    QVariantAnimation m_pointerGrowth;
    int m_pointerDelayMs = 1000;
    double m_pointerProgress = 0; // 0 hidden, 1 fully grown.
};
