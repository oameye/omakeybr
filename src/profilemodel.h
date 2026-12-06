#pragma once

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include <memory>
#include <optional>
#include <vector>

#include "resultstats.h"

class Backend;
class ResultStore;
class KeyStatsMap;

// Everything the profile page draws, computed from the practice session's
// results and key statistics as keybr's page-profile and keybr-chart do.
// Each property is rebuilt the first time it is read after the results
// change, and while the page is not `active` the change is only noted, so a
// lesson finished on the practice page costs the profile nothing.
//
// Speeds are in the unit `speedFactor` converts characters per minute to.
// Chart properties are maps QML hands to ChartItem: `series` entries carry a
// `key` naming what they show, and QML attaches the colors.
class ProfileModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(double speedFactor READ speedFactor WRITE setSpeedFactor NOTIFY speedFactorChanged)
    // Smoothness of the two line charts, 0 to 1 as keybr's SmoothnessRange.
    Q_PROPERTY(double speedSmoothness READ speedSmoothness WRITE setSpeedSmoothness NOTIFY speedSmoothnessChanged)
    Q_PROPERTY(double keySmoothness READ keySmoothness WRITE setKeySmoothness NOTIFY keySmoothnessChanged)
    // The key of the per-key chart, a code point; falls back to the first letter.
    Q_PROPERTY(int selectedKey READ selectedKey WRITE setSelectedKey NOTIFY selectedKeyChanged)

    // "Show statistics for:" as ResultGrouper.tsx: the layout, from those with
    // results ({id, name}), and the character class ("letters", "digits",
    // "punctuators" or "specials"). Every statistic below covers the choice.
    Q_PROPERTY(QString layoutId READ layoutId WRITE setLayoutId NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList layouts READ layouts NOTIFY resultsChanged)
    Q_PROPERTY(QString characterClass READ characterClass WRITE setCharacterClass NOTIFY characterClassChanged)
    Q_PROPERTY(QVariantList characterClasses READ characterClasses CONSTANT)

    Q_PROPERTY(int resultCount READ resultCount NOTIFY resultsChanged)
    // {count, time (ms), topSpeed, averageSpeed, topAccuracy, averageAccuracy}; 0 where unknown.
    Q_PROPERTY(QVariantMap allTime READ allTime NOTIFY resultsChanged)
    Q_PROPERTY(QVariantMap today READ today NOTIFY resultsChanged)
    // Every letter: {label, codePoint, measured, speed, bestSpeed, confidence,
    // bestConfidence (both -1 when unmeasured), hits, misses, samples}.
    Q_PROPERTY(QVariantList keys READ keys NOTIFY resultsChanged)
    // {series, yMin, yMax, rightMin, rightMax}: speed, accuracy and the
    // number of keys per lesson, and the speed trend.
    Q_PROPERTY(QVariantMap speedChart READ speedChart NOTIFY speedChartChanged)
    // {label, calibrated, speed, bestSpeed, confidence, bestConfidence,
    // learningRate, remainingLessons (-1 when unknown), targetSpeed}.
    Q_PROPERTY(QVariantMap keyDetails READ keyDetails NOTIFY keyChartChanged)
    // {series, yMin, yMax}: the selected key's speeds, trend, target and learning rate fit.
    Q_PROPERTY(QVariantMap keyChart READ keyChart NOTIFY keyChartChanged)
    // {months: [{year, month, offset, days: [{day, count, time, speed,
    // accuracy, effort}]}]}, the last twelve months, oldest first.
    Q_PROPERTY(QVariantList calendar READ calendar NOTIFY resultsChanged)
    // {bars: [{label, value, overlay}], average, top, averagePosition,
    // topPosition (-1 when off the chart), averageBeats, topBeats (-1 when unknown)}.
    Q_PROPERTY(QVariantMap speedHistogram READ speedHistogram NOTIFY resultsChanged)
    Q_PROPERTY(QVariantMap accuracyHistogram READ accuracyHistogram NOTIFY resultsChanged)
    // [{level, lessons, characters, topSpeed, averageSpeed, startTime (ms)}].
    Q_PROPERTY(QVariantList streaks READ streaks NOTIFY resultsChanged)
    // {bars: [{label, value}], yMax}.
    Q_PROPERTY(QVariantMap keySpeedHistogram READ keySpeedHistogram NOTIFY resultsChanged)
    Q_PROPERTY(QVariantMap keyHits READ keyHits NOTIFY resultsChanged)
    Q_PROPERTY(QVariantMap keyMisses READ keyMisses NOTIFY resultsChanged)
    Q_PROPERTY(QVariantMap keyRatios READ keyRatios NOTIFY resultsChanged)
    // {letters: [label], count (lessons), rows: [[lesson, confidence, ...]]}: for
    // every letter the lessons it was typed in with its confidence, as the
    // rows of keybr's ProgressOverviewChart. Empty when there is too little data.
    Q_PROPERTY(QVariantMap keyProgress READ keyProgress NOTIFY resultsChanged)
    // Counts per character, {"a": 120}, for KeyboardView's heatmaps.
    Q_PROPERTY(QVariantMap hitHeatmap READ hitHeatmap NOTIFY resultsChanged)
    Q_PROPERTY(QVariantMap missHeatmap READ missHeatmap NOTIFY resultsChanged)

public:
    ProfileModel(Backend *backend, ResultStore *store, QObject *parent = nullptr);
    ~ProfileModel() override;

    bool active() const { return m_active; }
    void setActive(bool active);
    double speedFactor() const { return m_speedFactor; }
    void setSpeedFactor(double factor);
    double speedSmoothness() const { return m_speedSmoothness; }
    void setSpeedSmoothness(double value);
    double keySmoothness() const { return m_keySmoothness; }
    void setKeySmoothness(double value);
    int selectedKey() const;
    void setSelectedKey(int codePoint);

    QString layoutId() const;
    void setLayoutId(const QString &id);
    QVariantList layouts() const;
    QString characterClass() const { return m_characterClass; }
    void setCharacterClass(const QString &id);
    QVariantList characterClasses() const;

    // The day the calendar and today's statistics count back from; tests fix it.
    void setToday(const LocalDate &date);

    int resultCount() const;
    QVariantMap allTime() const;
    QVariantMap today() const;
    QVariantList keys() const;
    QVariantMap speedChart() const;
    QVariantMap keyDetails() const;
    QVariantMap keyChart() const;
    QVariantMap keyProgress() const;
    QVariantList calendar() const;
    QVariantMap speedHistogram() const;
    QVariantMap accuracyHistogram() const;
    QVariantList streaks() const;
    QVariantMap keySpeedHistogram() const;
    QVariantMap keyHits() const;
    QVariantMap keyMisses() const;
    QVariantMap keyRatios() const;
    QVariantMap hitHeatmap() const;
    QVariantMap missHeatmap() const;

signals:
    void activeChanged();
    void speedFactorChanged();
    void speedSmoothnessChanged();
    void keySmoothnessChanged();
    void selectedKeyChanged();
    void layoutChanged();
    void characterClassChanged();
    // The results, and so everything but the two line charts, changed.
    void resultsChanged();
    void speedChartChanged();
    void keyChartChanged();

private:
    // What a property returns, built on first read after `invalidate`.
    struct Cache;
    Cache &cache() const;
    const std::vector<QString> &layoutIds() const;
    const std::vector<Result> &results() const;
    const KeyStatsMap &keyStats() const;
    void invalidate();
    void notify();
    void resetSelection();
    // Emits layoutChanged and selectedKeyChanged when the effective values moved
    // since the last call, which a change of results or character class can do.
    void announceIdentity();

    Backend *m_backend;
    ResultStore *m_store;
    // Pinned on first read, as ResultGrouper's useState is.
    mutable std::optional<QString> m_layoutId;
    mutable std::optional<QString> m_notifiedLayout;
    mutable std::optional<int> m_notifiedKey;
    QString m_characterClass = "letters";
    bool m_active = false;
    bool m_stale = false;
    double m_speedFactor = 1;
    double m_speedSmoothness = 0.5;
    double m_keySmoothness = 0.5;
    std::optional<int> m_selectedKey;
    std::optional<LocalDate> m_today;
    mutable std::unique_ptr<Cache> m_cache;
};
