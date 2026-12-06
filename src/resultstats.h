#pragma once

#include <QString>

#include <functional>
#include <vector>

#include "result.h"

// Statistics over a list of results: localdate.ts, group.ts, summarystats.ts,
// dailystats.ts, recover.ts and accuracy.ts of keybr-result/lib.

// `LocalDate`: a calendar day in the local time zone.
class LocalDate {
public:
    // The day containing a time stamp (milliseconds since the epoch).
    static LocalDate fromTimeStamp(double timeStamp);
    static LocalDate now();
    // Throws std::invalid_argument for a day that does not exist.
    LocalDate(int year, int month, int day);

    int year() const { return m_year; }
    int month() const { return m_month; }       // 1 to 12.
    int dayOfMonth() const { return m_day; }    // 1 to 31.
    int dayOfWeek() const { return m_weekday; } // 1 (Monday) to 7 (Sunday).
    double timeStamp() const { return m_timeStamp; } // Local midnight, milliseconds.
    QString value() const;                      // YYYY-MM-DD.

    LocalDate plusDays(int days) const;
    LocalDate minusDays(int days) const { return plusDays(-days); }

    bool operator==(const LocalDate &o) const { return m_timeStamp == o.m_timeStamp; }
    bool operator!=(const LocalDate &o) const { return !(*this == o); }
    bool operator<(const LocalDate &o) const { return m_timeStamp < o.m_timeStamp; }

private:
    LocalDate() = default;
    static LocalDate fromDate(int year, int month, int day);
    int m_year = 1970;
    int m_month = 1;
    int m_day = 1;
    int m_weekday = 4;
    double m_timeStamp = 0;
};

// `LocalDateRange`: from inclusive, to exclusive.
class LocalDateRange {
public:
    LocalDateRange(const LocalDate &from, const LocalDate &to) : m_from(from), m_to(to) {}
    const LocalDate &from() const { return m_from; }
    const LocalDate &to() const { return m_to; }
    bool includes(double timeStamp) const { return m_from.timeStamp() <= timeStamp && timeStamp < m_to.timeStamp(); }

private:
    LocalDate m_from;
    LocalDate m_to;
};

LocalDateRange today(const LocalDate &now = LocalDate::now());     // `Today`
LocalDateRange yesterday(const LocalDate &now = LocalDate::now()); // `Yesterday`

// `Group` and `ResultGroups`: results bucketed by a key, in order of first appearance.
template <typename Key>
struct ResultGroup {
    Key key;
    std::vector<Result> results;
};

std::vector<ResultGroup<LocalDate>> groupByDate(const std::vector<Result> &results);
std::vector<ResultGroup<QString>> groupByLayout(const std::vector<Result> &results);       // Key: layout id.
std::vector<ResultGroup<QString>> groupByLayoutFamily(const std::vector<Result> &results); // Key: family.

// `Metric` and `SummaryStats`.
struct Metric {
    double last = 0;  // The last value.
    double delta = 0; // The last value minus the average of the earlier ones.
    double min = 0;
    double max = 0;
    double avg = 0;
};

struct SummaryStats {
    int count = 0;
    double time = 0; // Total milliseconds.
    Metric speed;
    Metric accuracy;
    Metric score;
};

class MutableMetric {
public:
    void append(double value);
    Metric copy() const { return m_metric; }

private:
    int m_count = 0;
    double m_sum = 0;
    Metric m_metric;
};

class MutableSummaryStats {
public:
    void append(const Result &result);
    SummaryStats copy() const;

private:
    int m_count = 0;
    double m_time = 0;
    MutableMetric m_speed;
    MutableMetric m_accuracy;
    MutableMetric m_score;
};

SummaryStats makeSummaryStats(const std::vector<Result> &results);

// `DailyStats` and `DailyStatsMap`.
struct DailyStats {
    LocalDate date;
    std::vector<Result> results;
    SummaryStats stats;
};

class DailyStatsMap {
public:
    explicit DailyStatsMap(const std::vector<Result> &results, const LocalDate &now = LocalDate::now());
    const std::vector<DailyStats> &all() const { return m_days; } // Order of first appearance.
    bool has(const LocalDate &date) const;
    DailyStats get(const LocalDate &date) const; // Empty stats for a day without results.
    // May be absent from all().
    const DailyStats &today() const { return m_today; }

private:
    std::vector<DailyStats> m_days;
    DailyStats m_today;
};

// `recoverResults`: repairs results that fail validation by dropping their
// invalid samples, and drops those that still fail.
std::vector<Result> recoverResults(const std::vector<Result> &raw);

// A run of results at or above an accuracy level, `Streak` in accuracy.ts.
struct Streak {
    double level = 0;
    std::vector<Result> results;
};

using AcceptStreak = std::function<void(const Streak &)>;

// `MutableStreakList`: the current streaks at the three accuracy levels.
class MutableStreakList {
public:
    static constexpr double level1 = 1.0;
    static constexpr double level2 = 0.97;
    static constexpr double level3 = 0.95;

    // The longest streak at each level, shorter levels dropping empty ones.
    static std::vector<Streak> findLongest(const std::vector<Result> &results);

    MutableStreakList();
    MutableStreakList(const MutableStreakList &) = delete;
    MutableStreakList &operator=(const MutableStreakList &) = delete;

    Streak streak1() const { return m_nodes[3].copy(); } // Accuracy 1.0.
    Streak streak2() const { return m_nodes[2].copy(); } // Accuracy 0.97.
    Streak streak3() const { return m_nodes[1].copy(); } // Accuracy 0.95.

    void append(const Result &result, const AcceptStreak &accept = nullptr);
    void end(const AcceptStreak &accept);

private:
    // One link of the chain, `MutableStreak`: each level feeds the next stricter one.
    struct Node {
        double level = 0;
        Node *next = nullptr; // Null for the top.
        bool isTop = false;
        std::vector<Result> results;
        bool append(const Result &result, const AcceptStreak &accept);
        void end(const AcceptStreak &accept);
        Streak copy() const { return {level, results}; }
    };
    // The chain runs 0: bottom, 1 to 3: levels 0.95, 0.97 and 1.0, 4: the top that accepts nothing.
    Node m_nodes[5];
};
