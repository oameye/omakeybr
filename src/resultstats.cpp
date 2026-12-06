#include "resultstats.h"

#include <QDate>
#include <QDateTime>
#include <QTimeZone>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <unordered_map>

#include "resultio_ids.h"
#include "textinput.h"

namespace {

double midnight(const QDate &date) { return static_cast<double>(date.startOfDay(QTimeZone::LocalTime).toMSecsSinceEpoch()); }

} // namespace

LocalDate LocalDate::fromDate(int year, int month, int day) {
    const QDate date(year, month, day);
    LocalDate d;
    d.m_year = date.year();
    d.m_month = date.month();
    d.m_day = date.day();
    d.m_weekday = date.dayOfWeek();
    d.m_timeStamp = midnight(date);
    return d;
}

LocalDate::LocalDate(int year, int month, int day) {
    if (!QDate::isValid(year, month, day))
        throw std::invalid_argument("Invalid local date arguments");
    *this = fromDate(year, month, day);
}

LocalDate LocalDate::fromTimeStamp(double timeStamp) {
    const QDate date = QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(timeStamp), QTimeZone::LocalTime).date();
    return fromDate(date.year(), date.month(), date.day());
}

LocalDate LocalDate::now() { return fromTimeStamp(static_cast<double>(QDateTime::currentMSecsSinceEpoch())); }

QString LocalDate::value() const {
    return QStringLiteral("%1-%2-%3").arg(m_year, 4, 10, QLatin1Char('0')).arg(m_month, 2, 10, QLatin1Char('0')).arg(m_day, 2, 10, QLatin1Char('0'));
}

LocalDate LocalDate::plusDays(int days) const {
    const QDate date = QDate(m_year, m_month, m_day).addDays(days);
    return fromDate(date.year(), date.month(), date.day());
}

LocalDateRange today(const LocalDate &now) { return {now, now.plusDays(1)}; }
LocalDateRange yesterday(const LocalDate &now) { return {now.minusDays(1), now}; }

std::vector<ResultGroup<LocalDate>> groupByDate(const std::vector<Result> &results) {
    std::vector<ResultGroup<LocalDate>> groups;
    std::unordered_map<double, size_t> index;
    // `dateKey` remembers the current day, so a run of results shares one lookup.
    LocalDate date = LocalDate::fromTimeStamp(0);
    LocalDate next = date.plusDays(1);
    for (const Result &result : results) {
        if (!(date.timeStamp() <= result.timeStamp && result.timeStamp < next.timeStamp())) {
            date = LocalDate::fromTimeStamp(result.timeStamp);
            next = date.plusDays(1);
        }
        const auto [it, added] = index.try_emplace(date.timeStamp(), groups.size());
        if (added)
            groups.push_back({date, {}});
        groups[it->second].results.push_back(result);
    }
    return groups;
}

namespace {

std::vector<ResultGroup<QString>> groupByString(const std::vector<Result> &results,
                                                const std::function<QString(const Result &)> &keyOf) {
    std::vector<ResultGroup<QString>> groups;
    std::unordered_map<QString, size_t> index;
    for (const Result &result : results) {
        const QString key = keyOf(result);
        const auto [it, added] = index.try_emplace(key, groups.size());
        if (added)
            groups.push_back({key, {}});
        groups[it->second].results.push_back(result);
    }
    return groups;
}

} // namespace

std::vector<ResultGroup<QString>> groupByLayout(const std::vector<Result> &results) {
    return groupByString(results, [](const Result &r) { return r.layout; });
}

std::vector<ResultGroup<QString>> groupByLayoutFamily(const std::vector<Result> &results) {
    return groupByString(results, [](const Result &r) { return layoutFamily(r.layout); });
}

void MutableMetric::append(double value) {
    ++m_count;
    if (m_count == 1) {
        m_metric = {value, value, value, value, value};
        m_sum = value;
    } else {
        m_metric.last = value;
        m_metric.delta = value - m_metric.avg;
        m_sum += value;
        m_metric.min = std::min(m_metric.min, value);
        m_metric.max = std::max(m_metric.max, value);
        m_metric.avg = m_sum / m_count;
    }
}

void MutableSummaryStats::append(const Result &result) {
    ++m_count;
    m_time += result.time;
    m_speed.append(result.speed());
    m_accuracy.append(result.accuracy());
    m_score.append(result.score());
}

SummaryStats MutableSummaryStats::copy() const {
    return {m_count, m_time, m_speed.copy(), m_accuracy.copy(), m_score.copy()};
}

SummaryStats makeSummaryStats(const std::vector<Result> &results) {
    MutableSummaryStats stats;
    for (const Result &r : results)
        stats.append(r);
    return stats.copy();
}

DailyStatsMap::DailyStatsMap(const std::vector<Result> &results, const LocalDate &now)
    : m_today{now, {}, makeSummaryStats({})} {
    for (auto &group : groupByDate(results)) {
        SummaryStats stats = makeSummaryStats(group.results);
        if (group.key == now)
            m_today = {group.key, group.results, stats};
        m_days.push_back({group.key, std::move(group.results), stats});
    }
}

bool DailyStatsMap::has(const LocalDate &date) const {
    return std::any_of(m_days.begin(), m_days.end(), [&](const DailyStats &d) { return d.date == date; });
}

DailyStats DailyStatsMap::get(const LocalDate &date) const {
    const auto it = std::find_if(m_days.begin(), m_days.end(), [&](const DailyStats &d) { return d.date == date; });
    return it == m_days.end() ? DailyStats{date, {}, makeSummaryStats({})} : *it;
}

std::vector<Result> recoverResults(const std::vector<Result> &raw) {
    std::vector<Result> results;
    for (const Result &result : raw) {
        if (result.validate()) {
            results.push_back(result);
            continue;
        }
        std::vector<Sample> samples;
        for (const auto &[codePoint, sample] : result.histogram.samples())
            if (validateSample(sample))
                samples.push_back(sample);
        Result recovered = result;
        recovered.histogram = Histogram(std::move(samples));
        if (recovered.validate())
            results.push_back(std::move(recovered));
    }
    return results;
}

MutableStreakList::MutableStreakList() {
    const double levels[5] = {0, level3, level2, level1, std::numeric_limits<double>::infinity()};
    for (int i = 0; i < 5; ++i) {
        m_nodes[i].level = levels[i];
        m_nodes[i].next = i < 4 ? &m_nodes[i + 1] : nullptr;
    }
    m_nodes[4].isTop = true;
}

bool MutableStreakList::Node::append(const Result &result, const AcceptStreak &accept) {
    if (isTop)
        return false;
    const bool started = results.size() > next->results.size();
    if (next->append(result, accept)) {
        if (started)
            results.push_back(result);
        return true;
    }
    if (!started)
        results.insert(results.end(), next->results.begin(), next->results.end());
    next->results.clear();
    if (result.accuracy() >= level) {
        results.push_back(result);
        return true;
    }
    if (started && !results.empty() && accept)
        accept(copy());
    return false;
}

void MutableStreakList::Node::end(const AcceptStreak &accept) {
    if (next)
        next->end(accept);
    if (!results.empty())
        accept(copy());
}

void MutableStreakList::append(const Result &result, const AcceptStreak &accept) { m_nodes[0].append(result, accept); }
void MutableStreakList::end(const AcceptStreak &accept) { m_nodes[0].end(accept); }

std::vector<Streak> MutableStreakList::findLongest(const std::vector<Result> &results) {
    std::vector<Streak> candidates = {{level1, {}}, {level2, {}}, {level3, {}}};
    const AcceptStreak accept = [&](const Streak &streak) {
        for (Streak &candidate : candidates) {
            if (streak.level >= candidate.level && streak.results.size() >= candidate.results.size()) {
                candidate.results = streak.results;
                break;
            }
        }
    };
    MutableStreakList list;
    for (const Result &r : results)
        list.append(r, accept);
    list.end(accept);
    candidates.erase(std::remove_if(candidates.begin(), candidates.end(),
                                    [](const Streak &s) { return s.results.empty(); }),
                     candidates.end());
    return candidates;
}
