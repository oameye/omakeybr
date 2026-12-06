#pragma once

#include <QString>

#include <cmath>
#include <optional>
#include <vector>

#include "lesson.h"
#include "mathlib.h"
#include "resultstats.h"

// keybr-lesson's dailygoal.ts, learningsession.ts and learningrate.ts.

// `DailyGoal`.
struct DailyGoal {
    double goal = 0;  // Minutes.
    double value = 0; // Progress, 0 to 1 and beyond once the goal is met.
};

class MutableDailyGoal {
public:
    // `goalMinutes` is lesson.dailyGoal; 0 turns the goal off.
    explicit MutableDailyGoal(double goalMinutes, const LocalDateRange &today = ::today());
    void append(const Result &result); // Counts only results made today.
    double measure(double time) const; // Milliseconds to progress.
    DailyGoal copy() const { return {m_goal, m_value}; }

private:
    double m_goal;
    LocalDateRange m_today;
    double m_time = 0;
    double m_value = 0;
};

// `findSession`: the latest run of lessons without a break of an hour or a
// slowdown, over the key's samples.
std::vector<KeySample> findSession(const std::vector<KeySample> &samples);

// `LearningRate`: a polynomial fitted to a key's recent speeds. NaN marks
// the fields whose fit was too uncertain, as in upstream.
class LearningRate {
public:
    // Absent unless the last 30 samples hold enough data.
    static std::optional<LearningRate> from(const std::vector<KeySample> &samples, const Target &target);
    static LearningRate example(const Target &target);

    LearningRate(const std::vector<KeySample> &samples, const Target &target);

    const std::vector<double> &indices() const { return m_indices; } // Lesson numbers, `vIndex`.
    const std::vector<double> &speeds() const { return m_speeds; }   // Characters per minute, `vSpeed`.
    const Polynomial &model() const { return m_model; }              // `mSpeed`.
    double certainty() const { return m_certainty; }
    double learningRate() const { return m_learningRate; }
    double remainingLessons() const { return m_remainingLessons; }

private:
    std::vector<double> m_indices;
    std::vector<double> m_speeds;
    Polynomial m_model = Polynomial::from({0});
    double m_certainty = NAN;
    double m_learningRate = NAN;
    double m_remainingLessons = NAN;
};

// The words of keybr-lesson-ui's indicator rows (format.ts, StreakList.tsx,
// KeyDetails.tsx) and page-practice's LearningRateDescription.tsx.

// `formatPercents`: up to `digits` decimals, never rounding below 100% up to it.
QString formatPercents(double value, int digits = 2);
// `formatSpeed` with the unit: one decimal, two for per-second units (factor < 0.1).
QString formatSpeed(double cpm, double factor, const QString &unit);
// `StreakList`: "N lessons with X accuracy." for every streak that has results.
QString streakListText(const std::vector<Streak> &streaks);
// `formatLearningRate`: "+1.5wpm/lesson", or "Uncertain".
QString formatLearningRate(std::optional<double> rate, double factor, const QString &unit);
// `LearningRateDescription`: what is left before the next letter unlocks.
QString learningRateDescription(double bestConfidence, const std::optional<LearningRate> &rate);
