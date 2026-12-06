#include "result.h"

#include <algorithm>
#include <cmath>

double speedToTime(double cpm) { return 1000 / (cpm / 60); }
double timeToSpeed(double ms) { return 60 * 1000 / ms; }

double Result::speed() const {
    return length > 0 && time > 0 && complexity() > 0 ? length / (time / 1000.0) * 60 : 0;
}

double Result::accuracy() const {
    return length > 0 && time > 0 && complexity() > 0 ? static_cast<double>(length - errors) / length : 0;
}

double Result::score() const {
    if (length <= 0 || time <= 0 || complexity() <= 0)
        return 0;
    return speed() * complexity() / (errors + 1) * (length / 50.0);
}

bool Result::validate() const {
    return length >= 10 && time >= 1000 && complexity() >= 1 && speed() >= 1 && histogram.validate();
}

Result Result::fromStats(const QString &layout, const QString &textType, double timeStamp, const Stats &stats) {
    return {layout, textType, timeStamp, stats.length, stats.time, stats.errors, stats.histogram};
}

void KeyStats::append(const Result &result) {
    if (const Sample *sample = result.histogram.get(m_letter.codePoint); sample && sample->timeToType > 0) {
        // `makeFilter(0.1)` in keybr-math/lib/filter.ts.
        ++m_filterCount;
        m_filterValue = m_filterCount > 1 ? 0.1 * sample->timeToType + 0.9 * m_filterValue : sample->timeToType;
        m_samples.push_back({m_index, result.timeStamp, sample->hitCount, sample->missCount,
                             static_cast<double>(sample->timeToType), m_filterValue});
        m_timeToType = m_filterValue;
        m_bestTimeToType = std::min(m_bestTimeToType.value_or(INFINITY), m_filterValue);
    }
    ++m_index;
}

KeyStatsMap::KeyStatsMap(const std::vector<Letter> &letters) {
    for (const Letter &l : letters)
        m_stats.emplace_back(l);
}

void KeyStatsMap::append(const Result &result) {
    for (KeyStats &s : m_stats)
        s.append(result);
}

const KeyStats &KeyStatsMap::get(const Letter &letter) const {
    static const KeyStats none;
    const auto it = std::find_if(m_stats.begin(), m_stats.end(),
                                 [&](const KeyStats &s) { return s.letter().codePoint == letter.codePoint; });
    return it == m_stats.end() ? none : *it;
}
