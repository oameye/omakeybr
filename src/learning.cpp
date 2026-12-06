#include "learning.h"

#include <algorithm>
#include <cmath>

#include <QCoreApplication>
#include <QLocale>

namespace {

// A home for the translated texts below.
struct Indicators {
    Q_DECLARE_TR_FUNCTIONS(Indicators)
};

} // namespace

MutableDailyGoal::MutableDailyGoal(double goalMinutes, const LocalDateRange &today)
    : m_goal(goalMinutes), m_today(today) {}

void MutableDailyGoal::append(const Result &result) {
    if (m_today.includes(result.timeStamp)) {
        m_time += result.time;
        m_value = measure(m_time);
    }
}

double MutableDailyGoal::measure(double time) const { return m_goal > 0 ? time / 1000 / 60 / m_goal : 0; }

std::vector<KeySample> findSession(const std::vector<KeySample> &samples) {
    const auto length = static_cast<long>(samples.size());
    for (long i = length - 1; i > 0; --i) {
        const KeySample &a = samples[static_cast<size_t>(i - 1)];
        const KeySample &b = samples[static_cast<size_t>(i)];
        if (b.timeStamp - a.timeStamp > /* one hour */ 3600000
            || (b.filteredTimeToType > a.filteredTimeToType && length - i + 1 >= 5))
            return {samples.begin() + i, samples.end()};
    }
    return samples;
}

namespace {

int polynomialDegree(size_t length) {
    if (length > 20)
        return 3; // A cubic.
    if (length > 10)
        return 2; // A quadratic.
    return 1;     // A line.
}

} // namespace

std::optional<LearningRate> LearningRate::from(const std::vector<KeySample> &samples, const Target &target) {
    const size_t keep = std::min<size_t>(30, samples.size());
    const std::vector<KeySample> recent(samples.end() - static_cast<std::ptrdiff_t>(keep), samples.end());
    if (hasData(recent.size()))
        return LearningRate(recent, target);
    return std::nullopt;
}

LearningRate LearningRate::example(const Target &target) {
    std::vector<KeySample> samples;
    for (int index = 0; index < 14; ++index) {
        const double timeToType = 500 - index * 10;
        // 2001-01-01T12:00:00Z, a minute apart.
        samples.push_back({index, 978350400000.0 + index * 60000, 30, 0, timeToType, timeToType});
    }
    return LearningRate(samples, target);
}

LearningRate::LearningRate(const std::vector<KeySample> &samples, const Target &target) {
    // Replace all samples with the latest learning session of lessons without breaks.
    const std::vector<KeySample> session = findSession(samples);
    const std::vector<KeySample> &used = hasData(session.size()) ? session : samples;
    for (const KeySample &sample : used) {
        m_indices.push_back(sample.index + 1);
        m_speeds.push_back(timeToSpeed(sample.filteredTimeToType));
    }
    m_model = polynomialRegression(m_indices, m_speeds, polynomialDegree(used.size()));
    const double certainty = r2(m_indices, m_speeds, m_model);
    if (certainty >= 0.5) {
        const double lastIndex = used.back().index + 1;
        m_certainty = certainty;
        m_learningRate = m_model.derivative().eval(lastIndex);
        for (int i = 1; i <= 50; ++i) {
            if (m_model.eval(lastIndex + i) >= target.targetSpeed) {
                m_remainingLessons = i;
                break;
            }
        }
    }
}

QString formatPercents(double value, int digits) {
    const QLocale locale;
    const auto format = [&](double v, int d) {
        QString s = locale.toString(v * 100, 'f', d);
        if (d > 0) {
            const QString point = locale.decimalPoint();
            while (s.endsWith(locale.zeroDigit()))
                s.chop(1);
            if (s.endsWith(point))
                s.chop(point.size());
        }
        return s + locale.percent();
    };
    QString s = format(value, digits);
    // Do not round up to 100% if the value is less than one.
    for (int i = digits; i <= 5 && value < 1.0 && s == format(1.0, digits); ++i)
        s = format(value, ++digits);
    return s;
}

QString formatSpeed(double cpm, double factor, const QString &unit) {
    return QLocale().toString(cpm * factor, 'f', factor < 0.1 ? 2 : 1) + unit;
}

QString streakListText(const std::vector<Streak> &streaks) {
    QStringList parts;
    for (const Streak &streak : streaks) {
        const auto length = static_cast<int>(streak.results.size());
        // A counted string, so a language with more plural forms than English
        // picks the right one.
        if (length >= 1)
            parts << Indicators::tr("%Ln lessons with %1 accuracy.", nullptr, length).arg(formatPercents(streak.level));
    }
    return parts.isEmpty() ? Indicators::tr("No accuracy streaks.") : parts.join(' ');
}

QString formatLearningRate(std::optional<double> rate, double factor, const QString &unit) {
    if (!rate || std::isnan(*rate))
        return Indicators::tr("Uncertain");
    return Indicators::tr("%1/lesson").arg((*rate > 0 ? "+" : "") + formatSpeed(*rate, factor, unit));
}

QString learningRateDescription(double bestConfidence, const std::optional<LearningRate> &rate) {
    if (bestConfidence >= 1)
        return Indicators::tr("This letter is already unlocked.");
    if (rate && rate->remainingLessons() > 0 && rate->certainty() > 0)
        return Indicators::tr("Approximately %Ln lessons remaining to unlock the next letter (%1 certainty).", nullptr,
                              static_cast<int>(std::min(std::ceil(rate->remainingLessons()), 1e9)))
            .arg(formatPercents(rate->certainty()));
    return Indicators::tr("Need more data to compute the remaining lessons to unlock this letter.");
}
