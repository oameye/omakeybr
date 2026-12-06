#pragma once

#include <QString>

#include <optional>
#include <vector>

#include "phoneticmodel.h"
#include "textinput.h"

// One finished lesson, `Result` in keybr-result/lib/result.ts.
struct Result {
    QString layout = "en-us";
    QString textType = "generated";
    double timeStamp = 0; // Milliseconds since the epoch.
    int length = 0;
    int time = 0; // Milliseconds.
    int errors = 0;
    Histogram histogram;

    int complexity() const { return histogram.complexity(); }
    double speed() const; // Characters per minute.
    double accuracy() const;
    double score() const;
    // Long, slow and varied enough to count, `Result.validate`.
    bool validate() const;

    static Result fromStats(const QString &layout, const QString &textType, double timeStamp, const Stats &stats);
};

double speedToTime(double cpm);
double timeToSpeed(double ms);

// One lesson's measurement of a letter, `KeySample` in keystats.ts.
struct KeySample {
    int index = 0;
    double timeStamp = 0;
    int hitCount = 0;
    int missCount = 0;
    double timeToType = 0;
    double filteredTimeToType = 0;
};

// A letter's history over every lesson, smoothed exponentially with
// alpha 0.1, `MutableKeyStats` in keystats.ts.
class KeyStats {
public:
    explicit KeyStats(Letter letter = {}) : m_letter(std::move(letter)) {}
    void append(const Result &result);

    const Letter &letter() const { return m_letter; }
    const std::vector<KeySample> &samples() const { return m_samples; }
    std::optional<double> timeToType() const { return m_timeToType; }
    std::optional<double> bestTimeToType() const { return m_bestTimeToType; }

private:
    Letter m_letter;
    std::vector<KeySample> m_samples;
    int m_index = 0;
    int m_filterCount = 0;
    double m_filterValue = 0;
    std::optional<double> m_timeToType;
    std::optional<double> m_bestTimeToType;
};

class KeyStatsMap {
public:
    explicit KeyStatsMap(const std::vector<Letter> &letters = {});
    void append(const Result &result);
    const KeyStats &get(const Letter &letter) const;
    const std::vector<KeyStats> &all() const { return m_stats; }

private:
    std::vector<KeyStats> m_stats;
};
