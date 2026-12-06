#include "profilemodel.h"

#include <QCollator>
#include <QLocale>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <limits>

#include "backend.h"
#include "keyboard.h"
#include "layout.h"
#include "learning.h"
#include "lessons.h"
#include "mathlib.h"
#include "phoneticmodel.h"
#include "profiledist.h"
#include "resultio_ids.h"
#include "resultstore.h"
#include "settingscatalog.h"

namespace {

// `Range` in keybr-math/lib/range.ts: the lower and upper end only ever
// widen, which is how upstream pins an axis to include a value.
struct Range {
    double min = NAN;
    double max = NAN;

    static Range from(const std::vector<double> &values) {
        Range r;
        for (double v : values) {
            r.lower(v);
            r.raise(v);
        }
        return r;
    }
    void lower(double v) { min = std::isnan(min) ? v : std::min(min, v); }
    void raise(double v) { max = std::isnan(max) ? v : std::max(max, v); }
    // Widens both ends to multiples of `step`.
    Range &round(double step) {
        const double t0 = max / step;
        const double r0 = std::floor(t0);
        if (t0 != r0)
            max = (r0 + 1) * step;
        const double t1 = min / step;
        const double r1 = std::ceil(t1);
        if (t1 != r1)
            min = (r1 - 1) * step;
        return *this;
    }
    double normalize(double v) const { return max == min ? min : (v - min) / (max - min); }
};

// `smooth` in keybr-math/lib/util.ts: an exponential filter that keeps
// less of the past the smoother the chart is asked to be.
class Smoother {
public:
    explicit Smoother(double smoothness) : m_alpha(1 / std::pow(10, smoothness * 3)) {}
    double add(double v) {
        m_value = m_n++ > 0 ? m_alpha * v + (1 - m_alpha) * m_value : v;
        return m_value;
    }

private:
    double m_alpha;
    double m_value = NAN;
    int m_n = 0;
};

// `Distribution` in keybr-math/lib/dist.ts.
class Distribution {
public:
    explicit Distribution(const std::vector<double> &samples) : m_pmf(samples.size()), m_cdf(samples.size()) {
        double total = 0;
        for (double v : samples)
            total += v;
        double running = 0;
        for (size_t i = 0; i < samples.size(); ++i) {
            m_pmf[i] = samples[i] / total;
            m_cdf[i] = running += samples[i] / total;
        }
    }
    int length() const { return static_cast<int>(m_pmf.size()); }
    double pmf(int i) const { return i < 0 || i >= length() ? 0 : m_pmf[static_cast<size_t>(i)]; }
    double cdf(double index) const {
        const long i = std::lround(index);
        if (i < 0)
            return 0;
        if (i > length() - 1)
            return 1;
        return m_cdf[static_cast<size_t>(i)];
    }
    // A value in 0..1 to a histogram index.
    int scale(double value) const { return static_cast<int>(std::clamp<long>(std::lround(value * (length() - 1)), 0, length() - 1)); }
    double unscale(int index) const { return static_cast<double>(index) / (length() - 1); }

private:
    std::vector<double> m_pmf, m_cdf;
};

// `smooth` of keybr-chart/lib/dist/util.ts: a moving average of 2 * wnd + 1.
std::vector<double> movingAverage(const std::vector<double> &data, int wnd) {
    std::vector<double> result = data;
    const int n = static_cast<int>(data.size());
    for (int i = 0; i < n; ++i) {
        const int a = std::max(0, i - wnd);
        const int b = std::min(n, i + wnd + 1);
        double sum = 0;
        for (int j = a; j < b; ++j)
            sum += data[static_cast<size_t>(j)];
        result[static_cast<size_t>(i)] = sum / (b - a);
    }
    return result;
}

// `bucketize` of the same file: each of `buckets` runs of values takes its mean.
std::vector<double> bucketize(const std::vector<double> &data, int buckets) {
    std::vector<double> result = data;
    const double size = static_cast<double>(data.size()) / buckets;
    for (int i = 0; i < buckets; ++i) {
        const int a = static_cast<int>(std::floor(i * size));
        const int b = static_cast<int>(std::floor((i + 1) * size));
        double sum = 0;
        for (int j = a; j < b; ++j)
            sum += data[static_cast<size_t>(j)];
        for (int j = a; j < b; ++j)
            result[static_cast<size_t>(j)] = sum / (b - a);
    }
    return result;
}

// `makeSpeedDistribution` and `makeAccuracyDistribution` of keybr-chart/lib/dist/dist.ts.
Distribution speedDistribution() { return Distribution(bucketize(movingAverage(movingAverage(movingAverage(rawSpeedCounts(), 5), 5), 5), 150)); }
Distribution accuracyDistribution() { return Distribution(movingAverage(movingAverage(movingAverage(rawAccuracyCounts(), 5), 5), 5)); }

QVariantList toList(const std::vector<double> &values) {
    QVariantList out;
    out.reserve(static_cast<qsizetype>(values.size()));
    for (double v : values)
        out << v;
    return out;
}

QString characterOf(CodePoint c) { return QString::fromUcs4(reinterpret_cast<const char32_t *>(&c), 1); }

QString percentLabel(double fraction) { return QLocale().toString(fraction * 100, 'f', 0) + QLocale().percent(); }

QString plainNumber(double value) { return QLocale().toString(value, 'f', value == std::round(value) ? 0 : 1); }

QVariantMap summaryMap(const SummaryStats &s, double factor) {
    return {{"count", s.count},
            {"time", s.time},
            {"topSpeed", s.speed.max * factor},
            {"averageSpeed", s.speed.avg * factor},
            {"topAccuracy", s.accuracy.max},
            {"averageAccuracy", s.accuracy.avg}};
}

QVariantMap series(const QString &key, const std::vector<double> &points, bool dots, double yMin, double yMax, double width = 2) {
    return {{"key", key}, {"points", toList(points)}, {"dots", dots}, {"yMin", yMin}, {"yMax", yMax}, {"width", width}};
}

// A line through two ends, as `paintCurve` draws a fitted model.
std::vector<double> segment(double x0, double x1, const Polynomial &model, double factor) {
    return {x0, model.eval(x0) * factor, x1, model.eval(x1) * factor};
}

} // namespace

// The inputs every property is built from, read from the backend on demand.
struct ProfileModel::Cache {
    std::optional<QVariantMap> allTime, today, speedChart, keyDetails, keyChart, speedHistogram, accuracyHistogram,
        keySpeedHistogram, keyHits, keyMisses, keyRatios, hitHeatmap, missHeatmap;
    std::optional<QVariantList> keys, calendar, streaks;
    std::optional<SummaryStats> summary;
    std::optional<std::vector<QString>> layoutIds;
    std::optional<std::vector<Result>> results;
    std::optional<KeyStatsMap> keyStats;
};

ProfileModel::ProfileModel(Backend *backend, ResultStore *store, QObject *parent)
    : QObject(parent), m_backend(backend), m_store(store) {
    connect(backend, &Backend::statsChanged, this, &ProfileModel::invalidate);
    connect(backend, &Backend::lessonChanged, this, &ProfileModel::invalidate);
    connect(store, &ResultStore::resultsChanged, this, &ProfileModel::invalidate);
}

ProfileModel::~ProfileModel() = default;

ProfileModel::Cache &ProfileModel::cache() const {
    if (!m_cache)
        m_cache = std::make_unique<Cache>();
    return *m_cache;
}

void ProfileModel::invalidate() {
    m_cache.reset();
    m_stale = true;
    if (m_active)
        notify();
}

void ProfileModel::notify() {
    m_stale = false;
    emit resultsChanged();
    emit speedChartChanged();
    emit keyChartChanged();
}

void ProfileModel::setActive(bool active) {
    if (active == m_active)
        return;
    m_active = active;
    emit activeChanged();
    if (m_active && m_stale)
        notify();
}

void ProfileModel::setSpeedFactor(double factor) {
    if (factor == m_speedFactor || !(factor > 0))
        return;
    m_speedFactor = factor;
    emit speedFactorChanged();
    invalidate();
}

void ProfileModel::setSpeedSmoothness(double value) {
    value = std::clamp(value, 0.0, 1.0);
    if (value == m_speedSmoothness)
        return;
    m_speedSmoothness = value;
    if (m_cache)
        m_cache->speedChart.reset();
    emit speedSmoothnessChanged();
    emit speedChartChanged();
}

void ProfileModel::setKeySmoothness(double value) {
    value = std::clamp(value, 0.0, 1.0);
    if (value == m_keySmoothness)
        return;
    m_keySmoothness = value;
    if (m_cache)
        m_cache->keyChart.reset();
    emit keySmoothnessChanged();
    emit keyChartChanged();
}

int ProfileModel::selectedKey() const {
    const auto &stats = keyStats().all();
    if (stats.empty())
        return 0;
    if (m_selectedKey)
        for (const KeyStats &s : stats)
            if (static_cast<int>(s.letter().codePoint) == *m_selectedKey)
                return *m_selectedKey;
    return static_cast<int>(stats.front().letter().codePoint);
}

void ProfileModel::setSelectedKey(int codePoint) {
    if (m_selectedKey && *m_selectedKey == codePoint)
        return;
    m_selectedKey = codePoint;
    if (m_cache) {
        m_cache->keyChart.reset();
        m_cache->keyDetails.reset();
    }
    emit selectedKeyChanged();
    emit keyChartChanged();
}

void ProfileModel::setToday(const LocalDate &date) {
    m_today = date;
    invalidate();
}

// `ResultGroups.byLayout`: the layouts that have results, in order of first
// appearance; the configured layout stands in when there are none.
const std::vector<QString> &ProfileModel::layoutIds() const {
    Cache &c = cache();
    if (!c.layoutIds) {
        std::vector<QString> ids;
        for (const Result &r : m_store->results())
            if (std::find(ids.begin(), ids.end(), r.layout) == ids.end())
                ids.push_back(r.layout);
        if (ids.empty())
            ids.push_back(m_backend->layoutId());
        c.layoutIds = ids;
    }
    return *c.layoutIds;
}

// The chosen layout while it still has results, else the configured one, else the first.
QString ProfileModel::layoutId() const {
    const std::vector<QString> &ids = layoutIds();
    const auto has = [&](const QString &id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
    if (m_layoutId && has(*m_layoutId))
        return *m_layoutId;
    return has(m_backend->layoutId()) ? m_backend->layoutId() : ids.front();
}

void ProfileModel::setLayoutId(const QString &id) {
    if (id == layoutId())
        return;
    m_layoutId = id;
    invalidate();
    emit layoutChanged();
}

// useLayoutOptions in ResultGrouper.tsx: "Language/Layout", sorted by name.
QVariantList ProfileModel::layouts() const {
    std::vector<std::pair<QString, QString>> items;
    for (const QString &id : layoutIds()) {
        const Layout *layout = Layout::find(id);
        items.emplace_back(layout ? QStringLiteral("%1/%2").arg(SettingsCatalog::languageName(layout->language.id),
                                                               SettingsCatalog::layoutName(layout->name))
                                  : id,
                           id);
    }
    QCollator collator;
    std::sort(items.begin(), items.end(), [&](const auto &a, const auto &b) { return collator.compare(a.first, b.first) < 0; });
    QVariantList out;
    for (const auto &[name, id] : items)
        out << QVariantMap{{"id", id}, {"name", name}};
    return out;
}

void ProfileModel::setCharacterClass(const QString &id) {
    if (id == m_characterClass || (id != "letters" && id != "digits" && id != "punctuators" && id != "specials"))
        return;
    m_characterClass = id;
    invalidate();
    emit characterClassChanged();
}

QVariantList ProfileModel::characterClasses() const {
    return {QVariantMap{{"id", "letters"}, {"name", tr("Letters")}},
            QVariantMap{{"id", "digits"}, {"name", tr("Digits")}},
            QVariantMap{{"id", "punctuators"}, {"name", tr("Punctuation characters")}},
            QVariantMap{{"id", "specials"}, {"name", tr("Special characters")}}};
}

namespace {
// `Letter.specials`.
std::vector<Letter> specialLetters() {
    std::vector<Letter> out;
    for (const char c : QByteArrayView("#$%&()*+-/<=>@[\\]^_`{|}~"))
        if (c)
            out.push_back({static_cast<CodePoint>(c), 1, QString(QChar(c))});
    return out;
}
} // namespace

// The results typed on the chosen layout, repaired as the practice page does.
const std::vector<Result> &ProfileModel::results() const {
    Cache &c = cache();
    if (!c.results) {
        const QString id = layoutId();
        std::vector<Result> raw;
        for (const Result &r : m_store->results())
            if (r.layout == id)
                raw.push_back(r);
        c.results = recoverResults(raw);
    }
    return *c.results;
}

// `makeKeyStatsMap` over the characters of the chosen class.
const KeyStatsMap &ProfileModel::keyStats() const {
    Cache &c = cache();
    if (!c.keyStats) {
        std::vector<Letter> letters;
        if (m_characterClass == "digits") {
            letters = digitLetters();
        } else if (m_characterClass == "punctuators") {
            letters = Letters::punctuators();
        } else if (m_characterClass == "specials") {
            letters = specialLetters();
        } else if (const Layout *layout = Layout::find(layoutId())) {
            if (const auto model = PhoneticModel::load(layout->language)) {
                QSet<CodePoint> typeable;
                const WeightedCodePointSet points = Keyboard::load(*layout).getCodePoints();
                for (CodePoint cp : points.codePoints())
                    typeable.insert(cp);
                letters = Letters::restrict(model->letters(), typeable);
            }
        }
        KeyStatsMap map(letters);
        for (const Result &r : results())
            map.append(r);
        c.keyStats = std::move(map);
    }
    return *c.keyStats;
}

int ProfileModel::resultCount() const { return static_cast<int>(results().size()); }

// keybr's AllTimeSummary and TodaySummary.
QVariantMap ProfileModel::allTime() const {
    Cache &c = cache();
    if (!c.summary)
        c.summary = makeSummaryStats(results());
    if (!c.allTime)
        c.allTime = summaryMap(*c.summary, m_speedFactor);
    return *c.allTime;
}

QVariantMap ProfileModel::today() const {
    Cache &c = cache();
    if (!c.today) {
        const DailyStatsMap days(results(), m_today.value_or(LocalDate::now()));
        c.today = summaryMap(days.today().stats, m_speedFactor);
    }
    return *c.today;
}

QVariantList ProfileModel::keys() const {
    Cache &c = cache();
    if (!c.keys) {
        const Target target{m_backend->targetSpeed()};
        QVariantList out;
        for (const KeyStats &s : keyStats().all()) {
            int hits = 0, misses = 0;
            for (const KeySample &sample : s.samples()) {
                hits += sample.hitCount;
                misses += sample.missCount;
            }
            const auto confidence = target.confidence(s.timeToType());
            const auto best = target.confidence(s.bestTimeToType());
            out << QVariantMap{{"label", s.letter().label},
                               {"codePoint", static_cast<int>(s.letter().codePoint)},
                               {"measured", s.timeToType().has_value()},
                               {"speed", s.timeToType() ? timeToSpeed(*s.timeToType()) * m_speedFactor : 0.0},
                               {"bestSpeed", s.bestTimeToType() ? timeToSpeed(*s.bestTimeToType()) * m_speedFactor : 0.0},
                               {"confidence", confidence.value_or(-1)},
                               {"bestConfidence", best.value_or(-1)},
                               {"hits", hits},
                               {"misses", misses},
                               {"samples", static_cast<int>(s.samples().size())}};
        }
        c.keys = out;
    }
    return *c.keys;
}

// SpeedChart.tsx: the lessons' speed, accuracy and complexity, each on its
// own scale, and the speed's linear trend.
QVariantMap ProfileModel::speedChart() const {
    Cache &c = cache();
    if (c.speedChart)
        return *c.speedChart;
    const std::vector<Result> &results = this->results();
    QVariantMap out{{"series", QVariantList()}};
    if (hasData(results.size())) {
        std::vector<double> index, complexity, accuracy, speed;
        Smoother sComplexity(m_speedSmoothness), sAccuracy(m_speedSmoothness), sSpeed(m_speedSmoothness);
        for (size_t i = 0; i < results.size(); ++i) {
            index.push_back(static_cast<double>(i + 1));
            complexity.push_back(sComplexity.add(results[i].complexity()));
            accuracy.push_back(sAccuracy.add(results[i].accuracy()));
            speed.push_back(sSpeed.add(results[i].speed()));
        }
        Range rComplexity = Range::from(complexity).round(1);
        Range rAccuracy = Range::from(accuracy).round(0.01);
        Range rSpeed = Range::from(speed).round(5);
        rComplexity.lower(3);
        const double f = m_speedFactor;
        std::vector<double> pc, pa, ps;
        for (size_t i = 0; i < index.size(); ++i) {
            pc.insert(pc.end(), {index[i], complexity[i]});
            pa.insert(pa.end(), {index[i], accuracy[i]});
            ps.insert(ps.end(), {index[i], speed[i] * f});
        }
        const Polynomial trend = linearRegression(index, speed);
        QVariantList list;
        list << series("complexity", pc, true, rComplexity.min, rComplexity.max)
             << series("accuracy", pa, true, rAccuracy.min, rAccuracy.max)
             << series("speed", ps, true, rSpeed.min * f, rSpeed.max * f)
             << series("trend", segment(index.front(), index.back(), trend, f), false, rSpeed.min * f, rSpeed.max * f);
        out["series"] = list;
        out["yMin"] = rSpeed.min * f;
        out["yMax"] = rSpeed.max * f;
        out["rightMin"] = rAccuracy.min * 100;
        out["rightMax"] = rAccuracy.max * 100;
    }
    c.speedChart = out;
    return out;
}

namespace {
const KeyStats *findKey(const KeyStatsMap &map, int codePoint) {
    for (const KeyStats &s : map.all())
        if (static_cast<int>(s.letter().codePoint) == codePoint)
            return &s;
    return nullptr;
}
} // namespace

// KeyDetails.tsx for the selected key.
QVariantMap ProfileModel::keyDetails() const {
    Cache &c = cache();
    if (c.keyDetails)
        return *c.keyDetails;
    QVariantMap out{{"calibrated", false}, {"label", QString()}, {"remainingLessons", -1}, {"learningRate", 0.0}, {"hasLearningRate", false}};
    if (const KeyStats *s = findKey(keyStats(), selectedKey())) {
        const Target target{m_backend->targetSpeed()};
        const auto confidence = target.confidence(s->timeToType());
        const auto best = target.confidence(s->bestTimeToType());
        out["label"] = s->letter().label;
        out["targetSpeed"] = target.targetSpeed * m_speedFactor;
        if (s->timeToType() && s->bestTimeToType() && confidence && best) {
            out["calibrated"] = true;
            out["speed"] = timeToSpeed(*s->timeToType()) * m_speedFactor;
            out["bestSpeed"] = timeToSpeed(*s->bestTimeToType()) * m_speedFactor;
            out["confidence"] = *confidence;
            out["bestConfidence"] = *best;
            if (const auto rate = LearningRate::from(s->samples(), target); rate && std::isfinite(rate->learningRate())) {
                out["hasLearningRate"] = true;
                out["learningRate"] = rate->learningRate() * m_speedFactor;
                if (*confidence < 1 && std::isfinite(rate->remainingLessons()))
                    out["remainingLessons"] = rate->remainingLessons();
            }
        }
    }
    c.keyDetails = out;
    return out;
}

// KeySpeedChart.tsx, with the learning rate fit of KeyDetails drawn over it.
QVariantMap ProfileModel::keyChart() const {
    Cache &c = cache();
    if (c.keyChart)
        return *c.keyChart;
    QVariantMap out{{"series", QVariantList()}};
    if (const KeyStats *s = findKey(keyStats(), selectedKey()); s && hasData(s->samples().size())) {
        const double f = m_speedFactor;
        const Target target{m_backend->targetSpeed()};
        std::vector<double> index, speed;
        Smoother smoother(m_keySmoothness);
        for (size_t i = 0; i < s->samples().size(); ++i) {
            index.push_back(static_cast<double>(i + 1));
            speed.push_back(smoother.add(timeToSpeed(s->samples()[i].timeToType)));
        }
        Range rSpeed = Range::from(speed);
        rSpeed.lower(target.targetSpeed);
        rSpeed.raise(target.targetSpeed);
        rSpeed.round(5);
        std::vector<double> points;
        for (size_t i = 0; i < index.size(); ++i)
            points.insert(points.end(), {index[i], speed[i] * f});
        const Polynomial trend = linearRegression(index, speed);
        QVariantList list;
        list << series("speed", points, true, rSpeed.min * f, rSpeed.max * f);
        // The fit runs over the key's latest session, whose samples are
        // numbered by lesson, so it is placed at their place in the chart.
        if (const auto rate = LearningRate::from(s->samples(), target); rate && rate->certainty() >= 0.5) {
            std::vector<double> fit;
            for (double lesson : rate->indices()) {
                for (size_t i = 0; i < s->samples().size(); ++i)
                    if (s->samples()[i].index + 1 == lesson) {
                        fit.insert(fit.end(), {static_cast<double>(i + 1), rate->model().eval(lesson) * f});
                        break;
                    }
            }
            list << series("fit", fit, false, rSpeed.min * f, rSpeed.max * f, 3);
        }
        list << series("trend", segment(index.front(), index.back(), trend, f), false, rSpeed.min * f, rSpeed.max * f);
        list << series("target", {index.front(), target.targetSpeed * f, index.back(), target.targetSpeed * f}, false,
                       rSpeed.min * f, rSpeed.max * f, 1);
        out["series"] = list;
        out["yMin"] = rSpeed.min * f;
        out["yMax"] = rSpeed.max * f;
    }
    c.keyChart = out;
    return out;
}

// CalendarSection.tsx: the months of the last year as blocks of days, each
// with its day's statistics and its effort, the time practiced against the daily goal.
QVariantList ProfileModel::calendar() const {
    Cache &c = cache();
    if (c.calendar)
        return *c.calendar;
    const LocalDate now = m_today.value_or(LocalDate::now());
    const DailyStatsMap days(results(), now);
    const MutableDailyGoal goal(m_backend->dailyGoal());
    QVariantList months;
    for (int back = 11; back >= 0; --back) {
        const int serial = now.year() * 12 + now.month() - 1 - back;
        const int year = serial / 12, month = serial % 12 + 1;
        const LocalDate first(year, month, 1);
        QVariantList cells;
        for (int k = 0; k < 31; ++k) {
            const LocalDate date = first.plusDays(k);
            if (date.month() != month)
                break;
            const DailyStats stats = days.get(date);
            cells << QVariantMap{{"day", date.dayOfMonth()},
                                 {"count", stats.stats.count},
                                 {"time", stats.stats.time},
                                 {"speed", stats.stats.speed.avg * m_speedFactor},
                                 {"accuracy", stats.stats.accuracy.avg},
                                 {"effort", m_backend->dailyGoal() > 0 ? goal.measure(stats.stats.time) : 1.0}};
        }
        months << QVariantMap{{"year", year}, {"month", month}, {"offset", first.dayOfWeek() - 1}, {"days", cells}};
    }
    c.calendar = months;
    return months;
}

// SpeedHistogram.tsx and AccuracyHistogram.tsx: bars scaled to the tallest,
// the cumulative distribution as an overlay, and where the user's average and
// top values lie on the chart and how many other people they beat.
QVariantMap ProfileModel::speedHistogram() const {
    Cache &c = cache();
    if (c.speedHistogram)
        return *c.speedHistogram;
    const Distribution dist = speedDistribution();
    std::vector<double> pmf;
    for (int i = 0; i < dist.length(); ++i)
        pmf.push_back(dist.pmf(i));
    const Range rPmf = Range::from(pmf);
    QVariantList bars;
    for (int i = 0; i < dist.length(); ++i)
        bars << QVariantMap{{"label", i % 150 == 0 ? plainNumber(i * m_speedFactor) : QString()},
                            {"value", rPmf.normalize(dist.pmf(i))},
                            {"overlay", dist.cdf(i)}};
    if (!c.summary)
        c.summary = makeSummaryStats(results());
    QVariantMap out{{"bars", bars}};
    const double last = dist.length() - 1;
    for (const auto &[name, value] : {std::pair{"average", c.summary->speed.avg}, std::pair{"top", c.summary->speed.max}}) {
        const QString key = name;
        out[key] = value * m_speedFactor;
        out[key + "Position"] = value >= 0 && value <= last ? value / last : -1.0;
        out[key + "Beats"] = value > 0 ? dist.cdf(value) : -1.0;
    }
    c.speedHistogram = out;
    return out;
}

QVariantMap ProfileModel::accuracyHistogram() const {
    Cache &c = cache();
    if (c.accuracyHistogram)
        return *c.accuracyHistogram;
    const Distribution dist = accuracyDistribution();
    std::vector<double> pmf;
    for (int i = 0; i < dist.length(); ++i)
        pmf.push_back(dist.pmf(i));
    const Range rPmf = Range::from(pmf);
    // keybr shows only the top fifth: 80% to 100%.
    const int from = dist.scale(0.8), to = dist.scale(1.0);
    QVariantList bars;
    for (int i = from; i <= to; ++i)
        bars << QVariantMap{{"label", (i - from) % 40 == 0 ? percentLabel(dist.unscale(i)) : QString()},
                            {"value", rPmf.normalize(dist.pmf(i))},
                            {"overlay", dist.cdf(i)}};
    if (!c.summary)
        c.summary = makeSummaryStats(results());
    QVariantMap out{{"bars", bars}};
    for (const auto &[name, value] : {std::pair{"average", c.summary->accuracy.avg}, std::pair{"top", c.summary->accuracy.max}}) {
        const QString key = name;
        const int index = dist.scale(value);
        out[key] = value;
        out[key + "Position"] = index >= from && index <= to ? static_cast<double>(index - from) / (to - from) : -1.0;
        out[key + "Beats"] = value > 0 ? dist.cdf(index) : -1.0;
    }
    c.accuracyHistogram = out;
    return out;
}

// AccuracyStreaksSection.tsx.
QVariantList ProfileModel::streaks() const {
    Cache &c = cache();
    if (!c.streaks) {
        QVariantList out;
        for (const Streak &streak : MutableStreakList::findLongest(results())) {
            if (streak.results.empty())
                continue;
            int characters = 0;
            for (const Result &r : streak.results)
                characters += r.length;
            const SummaryStats stats = makeSummaryStats(streak.results);
            out << QVariantMap{{"level", streak.level},
                               {"lessons", static_cast<int>(streak.results.size())},
                               {"characters", characters},
                               {"topSpeed", stats.speed.max * m_speedFactor},
                               {"averageSpeed", stats.speed.avg * m_speedFactor},
                               {"startTime", streak.results.front().timeStamp}};
        }
        c.streaks = out;
    }
    return *c.streaks;
}

// KeySpeedHistogram.tsx: each letter's current speed.
QVariantMap ProfileModel::keySpeedHistogram() const {
    Cache &c = cache();
    if (c.keySpeedHistogram)
        return *c.keySpeedHistogram;
    QVariantList bars;
    std::vector<double> values;
    for (const KeyStats &s : keyStats().all()) {
        const double speed = s.timeToType() ? timeToSpeed(*s.timeToType()) : 0.0;
        values.push_back(speed);
        bars << QVariantMap{{"label", s.letter().label}, {"value", speed * m_speedFactor}};
    }
    QVariantMap out{{"bars", hasData(results().size()) ? bars : QVariantList()}, {"yMin", 0.0}, {"yMax", 0.0}};
    if (!values.empty() && hasData(results().size())) {
        Range r = Range::from(values).round(5);
        out["yMax"] = r.max * m_speedFactor;
    }
    c.keySpeedHistogram = out;
    return out;
}

namespace {

struct KeyUsage {
    std::vector<QString> labels;
    std::vector<CodePoint> codePoints;
    std::vector<double> hit, miss, ratio;
};

// `keyUsage` in keybr-chart/lib/keyusage.ts.
KeyUsage keyUsage(const KeyStatsMap &map) {
    KeyUsage u;
    for (const KeyStats &s : map.all()) {
        double hit = 0, miss = 0;
        for (const KeySample &sample : s.samples()) {
            hit += sample.hitCount;
            miss += sample.missCount;
        }
        u.labels.push_back(s.letter().label);
        u.codePoints.push_back(s.letter().codePoint);
        u.hit.push_back(hit);
        u.miss.push_back(miss);
        u.ratio.push_back(hit > 0 && miss > 0 ? miss / hit : 0);
    }
    return u;
}

QVariantMap barsMap(const KeyUsage &u, const std::vector<double> &values, bool enough) {
    QVariantList bars;
    if (enough)
        for (size_t i = 0; i < values.size(); ++i)
            bars << QVariantMap{{"label", u.labels[i]}, {"value", values[i]}};
    return {{"bars", bars}};
}

QVariantMap heatmapMap(const KeyUsage &u, const std::vector<double> &values, bool enough) {
    QVariantMap out;
    if (enough)
        for (size_t i = 0; i < values.size(); ++i)
            if (values[i] > 0)
                out.insert(characterOf(u.codePoints[i]), values[i]);
    return out;
}

} // namespace

// KeyFrequencyHistogram.tsx. Upstream starts the bars at the smallest count,
// which hides the rarest key; here they start at zero so every key shows.
QVariantMap ProfileModel::keyHits() const {
    Cache &c = cache();
    if (!c.keyHits) {
        const KeyUsage u = keyUsage(keyStats());
        c.keyHits = barsMap(u, u.hit, hasData(results().size()));
    }
    return *c.keyHits;
}

QVariantMap ProfileModel::keyMisses() const {
    Cache &c = cache();
    if (!c.keyMisses) {
        const KeyUsage u = keyUsage(keyStats());
        c.keyMisses = barsMap(u, u.miss, hasData(results().size()));
    }
    return *c.keyMisses;
}

QVariantMap ProfileModel::keyRatios() const {
    Cache &c = cache();
    if (!c.keyRatios) {
        const KeyUsage u = keyUsage(keyStats());
        c.keyRatios = barsMap(u, u.ratio, hasData(results().size()));
    }
    return *c.keyRatios;
}

// KeyFrequencyHeatmap.tsx: the hit and miss counts of each letter.
QVariantMap ProfileModel::hitHeatmap() const {
    Cache &c = cache();
    if (!c.hitHeatmap) {
        const KeyUsage u = keyUsage(keyStats());
        c.hitHeatmap = heatmapMap(u, u.hit, true);
    }
    return *c.hitHeatmap;
}

QVariantMap ProfileModel::missHeatmap() const {
    Cache &c = cache();
    if (!c.missHeatmap) {
        const KeyUsage u = keyUsage(keyStats());
        c.missHeatmap = heatmapMap(u, u.miss, true);
    }
    return *c.missHeatmap;
}
