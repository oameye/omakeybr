#include <QDateTime>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

#include "appcontext.h"
#include "backend.h"
#include "calendaritem.h"
#include "chartitem.h"
#include "keyboardview.h"
#include "profilemodel.h"
#include "resultstore.h"
#include "settings.h"
#include "textboard.h"
#include "theme.h"
#include "translator.h"

namespace {

constexpr int resultTotal = 12;

double stamp(int year, int month, int day) { return QDateTime(QDate(year, month, day), QTime(12, 0)).toMSecsSinceEpoch(); }

// Lesson `i` of a practice that gets faster: the letters a to f, ten hits
// each, and a single mistake in the sixth lesson.
Result makeResult(int i, double timeStamp, const QString &layout = "en-us", char first = 'a') {
    Result r;
    r.layout = layout;
    r.timeStamp = timeStamp;
    std::vector<Sample> samples;
    int time = 0;
    for (int k = 0; k < 6; ++k) {
        Sample s;
        s.codePoint = first + k;
        s.hitCount = 10;
        s.missCount = (i == 5 && k == 0) ? 1 : 0;
        s.timeToType = 400 - 10 * i + 5 * k;
        time += s.timeToType * s.hitCount;
        samples.push_back(s);
    }
    r.histogram = Histogram(samples);
    r.length = 60;
    r.errors = i == 5 ? 1 : 0;
    r.time = time;
    return r;
}

// The days of the lessons: the last four are on one day, the day the test calls today.
double dayOf(int i) { return i >= resultTotal - 4 ? stamp(2025, 3, 15) + i * 60000 : stamp(2025, 3, 1 + i); }

QStringList keysOf(const QVariantList &series) {
    QStringList keys;
    for (const QVariant &s : series)
        keys << s.toMap().value("key").toString();
    return keys;
}

} // namespace

class ProfileTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        QQuickStyle::setStyle("Material");
        AppContext::registerQmlTypes();
    }

    void summariesFollowTheResults() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        std::vector<Result> results;
        for (int i = 0; i < resultTotal; ++i) {
            results.push_back(makeResult(i, dayOf(i)));
            QVERIFY(store.append(results.back()));
        }
        Backend backend(&settings, &store, nullptr, 1.0);
        ProfileModel model(&backend, &store);
        model.setToday(LocalDate(2025, 3, 15));
        model.setSpeedFactor(0.2);

        double time = 0, top = 0, sum = 0, accuracy = 0;
        for (const Result &r : results) {
            time += r.time;
            top = std::max(top, r.speed());
            sum += r.speed();
            accuracy += r.accuracy();
        }
        const QVariantMap all = model.allTime();
        QCOMPARE(all["count"].toInt(), resultTotal);
        QCOMPARE(all["time"].toDouble(), time);
        QCOMPARE(all["topSpeed"].toDouble(), top * 0.2);
        QVERIFY(qAbs(all["averageSpeed"].toDouble() - sum / resultTotal * 0.2) < 1e-9);
        QVERIFY(qAbs(all["averageAccuracy"].toDouble() - accuracy / resultTotal) < 1e-12);
        QCOMPARE(all["topAccuracy"].toDouble(), 1.0);

        // Lessons 8 to 11 are today's.
        const QVariantMap today = model.today();
        QCOMPARE(today["count"].toInt(), 4);
        QCOMPARE(today["topSpeed"].toDouble(), results[11].speed() * 0.2);
    }

    void selectorsFilterTheStatistics() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        for (int i = 0; i < resultTotal; ++i)
            QVERIFY(store.append(makeResult(i, dayOf(i))));
        for (int i = 0; i < 3; ++i) {
            QVERIFY(store.append(makeResult(i, stamp(2025, 3, 20 + i), "en-dvorak")));
            QVERIFY(store.append(makeResult(i, stamp(2025, 3, 25 + i), "en-us", '1')));
        }
        Backend backend(&settings, &store, nullptr, 1.0);
        ProfileModel model(&backend, &store);
        model.setToday(LocalDate(2025, 3, 15));

        // Both layouts are offered, the configured one is chosen, and the letters are shown.
        QStringList ids;
        for (const QVariant &l : model.layouts())
            ids << l.toMap()["id"].toString();
        QCOMPARE(ids.size(), 2);
        QVERIFY(ids.contains("en-us") && ids.contains("en-dvorak"));
        QCOMPARE(model.layoutId(), backend.layoutId());
        QCOMPARE(model.characterClasses().size(), 4);
        QCOMPARE(model.characterClass(), QString("letters"));

        // Each layout counts its own results, in every section.
        QCOMPARE(model.allTime()["count"].toInt(), resultTotal + 3);
        const int usCalendarDays = [&] {
            int n = 0;
            for (const QVariant &m : model.calendar())
                for (const QVariant &d : m.toMap()["days"].toList())
                    n += d.toMap()["count"].toInt() > 0;
            return n;
        }();
        QSignalSpy changed(&model, &ProfileModel::resultsChanged);
        model.setLayoutId("en-dvorak");
        model.setActive(true);
        QCOMPARE(model.layoutId(), QString("en-dvorak"));
        QCOMPARE(model.allTime()["count"].toInt(), 3);
        QCOMPARE(model.resultCount(), 3);
        QVERIFY(model.streaks().size() > 0);
        QCOMPARE(model.streaks().first().toMap()["lessons"].toInt(), 3);
        int dvorakDays = 0;
        for (const QVariant &m : model.calendar())
            for (const QVariant &d : m.toMap()["days"].toList())
                dvorakDays += d.toMap()["count"].toInt() > 0;
        QVERIFY(dvorakDays != usCalendarDays || usCalendarDays == 0);
        QVERIFY(model.hitHeatmap().contains("a"));
        model.setActive(false);
        model.setLayoutId("en-us");
        QCOMPARE(model.allTime()["count"].toInt(), resultTotal + 3);

        // A class shows only its characters: the digits on en-us come from three lessons.
        QVERIFY(model.hitHeatmap().contains("a"));
        QVERIFY(!model.hitHeatmap().contains("1"));
        model.setCharacterClass("digits");
        QCOMPARE(model.keys().size(), 10);
        QVERIFY(model.hitHeatmap().contains("1"));
        QVERIFY(!model.hitHeatmap().contains("a"));
        QCOMPARE(model.keyHits()["bars"].toList().size(), 10);
        QCOMPARE(model.selectedKey(), int('0'));
        model.setCharacterClass("punctuators");
        QCOMPARE(model.keys().size(), 9);
        QVERIFY(model.hitHeatmap().isEmpty());
        model.setCharacterClass("specials");
        QCOMPARE(model.keys().size(), 24);
        model.setCharacterClass("nonsense");
        QCOMPARE(model.characterClass(), QString("specials"));
        model.setCharacterClass("letters");
        QVERIFY(model.keys().size() >= 26);

        // The practice layout cannot be dropped by choosing one without results.
        model.setLayoutId("en-colemak");
        QCOMPARE(model.layoutId(), QString("en-us"));
    }

    void layoutAndKeyAreAnnouncedWhenTheyMove() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        for (int i = 0; i < 3; ++i)
            QVERIFY(store.append(makeResult(i, dayOf(i), "en-dvorak")));
        Backend backend(&settings, &store, nullptr, 1.0);
        ProfileModel model(&backend, &store);
        model.setActive(true);
        QSignalSpy layoutSpy(&model, &ProfileModel::layoutChanged);
        QSignalSpy keySpy(&model, &ProfileModel::selectedKeyChanged);

        // The first read pins the only layout with results, not the configured one.
        QCOMPARE(model.layoutId(), QString("en-dvorak"));
        // A pinned layout stays when another one gains results.
        QVERIFY(store.append(makeResult(3, dayOf(3), "en-us")));
        QCOMPARE(model.layoutId(), QString("en-dvorak"));
        QCOMPARE(layoutSpy.count(), 0);

        // A class with other keys moves the effective key, which is announced.
        const int letter = model.selectedKey();
        model.setCharacterClass("digits");
        QCOMPARE(keySpy.count(), 1);
        QVERIFY(model.selectedKey() != letter);
        model.setCharacterClass("letters");
        QCOMPARE(keySpy.count(), 2);
        QCOMPARE(model.selectedKey(), letter);

        // A layout switch moves the key of the letters when the models differ,
        // and always announces the layout.
        model.setLayoutId("en-us");
        QCOMPARE(layoutSpy.count(), 1);
        QCOMPARE(model.layoutId(), QString("en-us"));
    }

    void layoutMovesWhenItsResultsAreGone() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        Backend backend(&settings, &store, nullptr, 1.0);
        ProfileModel model(&backend, &store);
        model.setActive(true);
        QSignalSpy layoutSpy(&model, &ProfileModel::layoutChanged);
        // No results: the configured layout stands in and is pinned.
        const QString configured = model.layoutId();
        QVERIFY(store.append(makeResult(0, dayOf(0), "en-dvorak")));
        // The pin lost its place among the layouts with results: re-pinned.
        QCOMPARE(model.layoutId(), QString("en-dvorak"));
        QCOMPARE(layoutSpy.count(), configured == "en-dvorak" ? 0 : 1);
    }

    void keyNumbersMatchTheSamples() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        for (int i = 0; i < resultTotal; ++i)
            QVERIFY(store.append(makeResult(i, dayOf(i))));
        Backend backend(&settings, &store, nullptr, 1.0);
        ProfileModel model(&backend, &store);

        // The letter a: hits and misses add up, and the time to type is the
        // exponential filter of keybr with alpha 0.1.
        QVariantMap a;
        for (const QVariant &k : model.keys())
            if (k.toMap()["label"].toString() == "A")
                a = k.toMap();
        QCOMPARE(a["hits"].toInt(), 10 * resultTotal);
        QCOMPARE(a["misses"].toInt(), 1);
        QCOMPARE(a["samples"].toInt(), resultTotal);
        double filtered = 400, best = 400;
        for (int i = 1; i < resultTotal; ++i) {
            filtered = 0.1 * (400 - 10 * i) + 0.9 * filtered;
            best = std::min(best, filtered);
        }
        QVERIFY(qAbs(a["speed"].toDouble() - 60000 / filtered) < 1e-9);
        QVERIFY(qAbs(a["bestSpeed"].toDouble() - 60000 / best) < 1e-9);
        QVERIFY(a["measured"].toBool());
        QCOMPARE(model.selectedKey(), static_cast<int>(model.keys().first().toMap()["codePoint"].toInt()));

        // A letter that was never typed is unmeasured.
        QVariantMap z;
        for (const QVariant &k : model.keys())
            if (k.toMap()["label"].toString() == "Z")
                z = k.toMap();
        QVERIFY(!z["measured"].toBool());
        QCOMPARE(z["confidence"].toDouble(), -1.0);

        // The heatmaps hold the counts of the letters that have any.
        QCOMPARE(model.hitHeatmap().value("a").toDouble(), 10.0 * resultTotal);
        QCOMPARE(model.missHeatmap().size(), 1);
        QCOMPARE(model.missHeatmap().value("a").toDouble(), 1.0);
        QVERIFY(!model.hitHeatmap().contains("z"));

        // Key frequency bars show every letter, the ratio only where both counts exist.
        QCOMPARE(model.keyHits()["bars"].toList().size(), static_cast<qsizetype>(model.keys().size()));
        QCOMPARE(model.keyRatios()["bars"].toList().first().toMap()["value"].toDouble(), 1.0 / (10 * resultTotal));
    }

    void speedChartIsSmoothedAsKeybr() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        std::vector<Result> results;
        for (int i = 0; i < resultTotal; ++i) {
            results.push_back(makeResult(i, dayOf(i)));
            QVERIFY(store.append(results.back()));
        }
        Backend backend(&settings, &store, nullptr, 1.0);
        ProfileModel model(&backend, &store);
        model.setSpeedFactor(1);

        // No smoothing: the points are the results.
        model.setSpeedSmoothness(0);
        auto speed = [&](const QVariantMap &chart) {
            for (const QVariant &s : chart["series"].toList())
                if (s.toMap()["key"] == "speed")
                    return s.toMap()["points"].toList();
            return QVariantList();
        };
        QVariantList points = speed(model.speedChart());
        QCOMPARE(points.size(), 2 * resultTotal);
        for (int i = 0; i < resultTotal; ++i) {
            QCOMPARE(points[2 * i].toDouble(), i + 1.0);
            QVERIFY(qAbs(points[2 * i + 1].toDouble() - results[static_cast<size_t>(i)].speed()) < 1e-9);
        }
        QCOMPARE(keysOf(model.speedChart()["series"].toList()), (QStringList{"complexity", "accuracy", "speed", "trend"}));
        // The axis rounds out to multiples of 5 characters per minute.
        QCOMPARE(std::fmod(model.speedChart()["yMax"].toDouble(), 5), 0.0);
        QVERIFY(model.speedChart()["yMin"].toDouble() <= results[0].speed());
        QVERIFY(model.speedChart()["yMax"].toDouble() >= results[11].speed());

        // Smoothness 1 filters with alpha 0.001: hardly any change from the first value.
        model.setSpeedSmoothness(1);
        points = speed(model.speedChart());
        QVERIFY(qAbs(points[2 * 11 + 1].toDouble() - results[0].speed()) < 0.05 * (results[11].speed() - results[0].speed()));
    }

    void chartsAreEmptyWithoutEnoughResults() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        Backend backend(&settings, &store, nullptr, 1.0);
        ProfileModel model(&backend, &store);
        QCOMPARE(model.resultCount(), 0);
        QVERIFY(model.speedChart()["series"].toList().isEmpty());
        QVERIFY(model.keyChart()["series"].toList().isEmpty());
        QVERIFY(model.streaks().isEmpty());
        QVERIFY(model.hitHeatmap().isEmpty());
        QVERIFY(model.keyHits()["bars"].toList().isEmpty());
        QCOMPARE(model.allTime()["count"].toInt(), 0);
        QCOMPARE(model.allTime()["topSpeed"].toDouble(), 0.0);
        // The histograms still show everyone else, with nobody marked.
        QCOMPARE(model.speedHistogram()["bars"].toList().size(), 751);
        QCOMPARE(model.speedHistogram()["averageBeats"].toDouble(), -1.0);
    }

    void keyChartHasTrendTargetAndFit() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        for (int i = 0; i < resultTotal; ++i)
            QVERIFY(store.append(makeResult(i, dayOf(i))));
        Backend backend(&settings, &store, nullptr, 1.0);
        ProfileModel model(&backend, &store);
        model.setSpeedFactor(1);
        model.setKeySmoothness(0);

        const QVariantMap chart = model.keyChart();
        const QStringList keys = keysOf(chart["series"].toList());
        QVERIFY(keys.contains("speed") && keys.contains("trend") && keys.contains("target"));
        // The target line sits at the lesson's target speed and the axis includes it.
        for (const QVariant &s : chart["series"].toList())
            if (s.toMap()["key"] == "target")
                QCOMPARE(s.toMap()["points"].toList()[1].toDouble(), backend.targetSpeed());
        QVERIFY(chart["yMax"].toDouble() >= backend.targetSpeed());

        // The speed rises steadily, so the fit is certain and has a rate.
        const QVariantMap details = model.keyDetails();
        QVERIFY(details["calibrated"].toBool());
        QVERIFY(details["hasLearningRate"].toBool());
        QVERIFY(details["learningRate"].toDouble() > 0);
        // keybr charts the trend only, not the learning rate fit.
        QVERIFY(!keys.contains("fit"));

        // Choosing another key charts it.
        model.setSelectedKey('c');
        QCOMPARE(model.keyDetails()["label"].toString(), QString("C"));
        QCOMPARE(model.selectedKey(), static_cast<int>('c'));
        // A key outside the lesson falls back to the first letter.
        model.setSelectedKey(0x2603);
        QCOMPARE(model.selectedKey(), static_cast<int>(model.keys().first().toMap()["codePoint"].toInt()));
    }

    void keyProgressHasAConfidencePerLessonAndKey() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        for (int i = 0; i < resultTotal; ++i)
            QVERIFY(store.append(makeResult(i, dayOf(i))));
        Backend backend(&settings, &store, nullptr, 1.0);
        ProfileModel model(&backend, &store);

        // ProgressOverviewChart.tsx: a row for each letter, holding the
        // target's confidence in the time to type of every lesson with the letter.
        const QVariantMap progress = model.keyProgress();
        QCOMPARE(progress["count"].toInt(), resultTotal);
        const QVariantList letters = progress["letters"].toList();
        const QVariantList rows = progress["rows"].toList();
        QCOMPARE(rows.size(), letters.size());
        const Target target{backend.targetSpeed()};
        // Letter "C" is the third of the six in the lessons, 5 ms slower for each place.
        const int row = static_cast<int>(letters.indexOf("C"));
        QVERIFY(row >= 0);
        const QVariantList c = rows[row].toList();
        QCOMPARE(c.size(), 2 * resultTotal);
        for (int i = 0; i < resultTotal; ++i) {
            QCOMPARE(c[2 * i].toInt(), i);
            QCOMPARE(c[2 * i + 1].toDouble(), *target.confidence(400.0 - 10 * i + 5 * 2));
        }
        // The confidence rises as the lessons get faster.
        QVERIFY(c.last().toDouble() > c[1].toDouble());
        // The letters not typed have an empty row.
        const int none = static_cast<int>(letters.indexOf("Z"));
        if (none >= 0)
            QVERIFY(rows[none].toList().isEmpty());
    }

    void calendarCoversTheLastYear() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        std::vector<Result> results;
        for (int i = 0; i < resultTotal; ++i) {
            results.push_back(makeResult(i, dayOf(i)));
            QVERIFY(store.append(results.back()));
        }
        Backend backend(&settings, &store, nullptr, 1.0);
        ProfileModel model(&backend, &store);
        model.setToday(LocalDate(2025, 3, 15));

        const QVariantList months = model.calendar();
        // Only March 2025 has results and it is the current month: keybr's
        // calendar lists the months with results and today's.
        QCOMPARE(months.size(), 1);
        const QVariantMap march = months.last().toMap();
        QCOMPARE(march["year"].toInt(), 2025);
        QCOMPARE(march["month"].toInt(), 3);
        // The first of March 2025 was a Saturday.
        QCOMPARE(march["offset"].toInt(), 5);
        const QVariantList days = march["days"].toList();
        QCOMPARE(days.size(), 31);
        QCOMPARE(days[0].toMap()["count"].toInt(), 1);
        QCOMPARE(days[14].toMap()["count"].toInt(), 4);
        QCOMPARE(days[19].toMap()["count"].toInt(), 0);
        // Effort is the time practiced against the daily goal, 30 minutes by default.
        QCOMPARE(days[0].toMap()["effort"].toDouble(), results[0].time / 60000.0 / 30);

        // An earlier month with a result is listed before it, oldest first.
        QVERIFY(store.append(makeResult(0, stamp(2024, 12, 5))));
        ProfileModel later(&backend, &store);
        later.setToday(LocalDate(2025, 3, 15));
        const QVariantList two = later.calendar();
        QCOMPARE(two.size(), 2);
        QCOMPARE(two.first().toMap()["year"].toInt(), 2024);
        QCOMPARE(two.first().toMap()["month"].toInt(), 12);
        QCOMPARE(two.first().toMap()["days"].toList().size(), 31);
        QCOMPARE(two.first().toMap()["days"].toList()[4].toMap()["count"].toInt(), 1);
    }

    void streaksAndHistogramsPlaceTheUser() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        for (int i = 0; i < resultTotal; ++i)
            QVERIFY(store.append(makeResult(i, dayOf(i))));
        Backend backend(&settings, &store, nullptr, 1.0);
        ProfileModel model(&backend, &store);
        model.setSpeedFactor(1);

        // One slip in the sixth lesson splits the perfect run in two, and the
        // longer, lessons 7 to 12, is reported. All twelve lessons are above
        // 97%, which upstream lists once, at the strictest level they meet;
        // nothing is left to show at 95%.
        const QVariantList streaks = model.streaks();
        QCOMPARE(streaks.size(), 2);
        QCOMPARE(streaks[0].toMap()["level"].toDouble(), 1.0);
        QCOMPARE(streaks[0].toMap()["lessons"].toInt(), 6);
        QCOMPARE(streaks[0].toMap()["characters"].toInt(), 360);
        QCOMPARE(streaks[1].toMap()["level"].toDouble(), 0.97);
        QCOMPARE(streaks[1].toMap()["lessons"].toInt(), resultTotal);

        const QVariantMap speed = model.speedHistogram();
        QCOMPARE(speed["bars"].toList().size(), 751);
        // The tallest bar is 1, the cumulative line ends at 1, and the first bar is labeled 0.
        double tallest = 0;
        for (const QVariant &b : speed["bars"].toList())
            tallest = std::max(tallest, b.toMap()["value"].toDouble());
        QCOMPARE(tallest, 1.0);
        QCOMPARE(speed["bars"].toList().last().toMap()["overlay"].toDouble(), 1.0);
        QCOMPARE(speed["bars"].toList().first().toMap()["label"].toString(), QString("0"));
        const double top = model.allTime()["topSpeed"].toDouble();
        QCOMPARE(speed["topPosition"].toDouble(), top / 750);
        QVERIFY(speed["topBeats"].toDouble() > 0 && speed["topBeats"].toDouble() <= 1);
        QVERIFY(speed["topBeats"].toDouble() >= speed["averageBeats"].toDouble());

        const QVariantMap accuracy = model.accuracyHistogram();
        QCOMPARE(accuracy["bars"].toList().size(), 201);
        QCOMPARE(accuracy["bars"].toList().first().toMap()["label"].toString(), QString("80%"));
        QCOMPARE(accuracy["bars"].toList().last().toMap()["label"].toString(), QString("100%"));
        // A perfect lesson is at the right edge of the chart.
        QCOMPARE(accuracy["topPosition"].toDouble(), 1.0);
    }

    void speedUnitScalesEverySpeed() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        for (int i = 0; i < resultTotal; ++i)
            QVERIFY(store.append(makeResult(i, dayOf(i))));
        Backend backend(&settings, &store, nullptr, 1.0);
        ProfileModel model(&backend, &store);
        model.setSpeedFactor(1);
        const double cpm = model.allTime()["topSpeed"].toDouble();
        const double keyCpm = model.keys().first().toMap()["bestSpeed"].toDouble();
        model.setSpeedFactor(0.2);
        QVERIFY(qAbs(model.allTime()["topSpeed"].toDouble() - cpm * 0.2) < 1e-9);
        QVERIFY(qAbs(model.keys().first().toMap()["bestSpeed"].toDouble() - keyCpm * 0.2) < 1e-9);
    }

    void changesWaitWhileThePageIsHidden() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        Backend backend(&settings, &store, nullptr, 1.0);
        ProfileModel model(&backend, &store);
        QCOMPARE(model.resultCount(), 0);
        QSignalSpy changed(&model, &ProfileModel::resultsChanged);

        backend.typeForTest(backend.text(), 150);
        QVERIFY(backend.resultCount() > 0);
        // Hidden: the model is told nothing, yet a read finds the new result.
        QCOMPARE(changed.count(), 0);
        QCOMPARE(model.resultCount(), backend.resultCount());
        // Shown: what changed meanwhile is announced.
        model.setActive(true);
        QCOMPARE(changed.count(), 1);
        // And while shown, every lesson is.
        backend.typeForTest(backend.text(), 150);
        QVERIFY(changed.count() >= 2);
    }

    void windowShowsTheProfile_data() {
        QTest::addColumn<bool>("withResults");
        QTest::newRow("no results") << false;
        QTest::newRow("with results") << true;
    }

    void windowShowsTheProfile() {
        QFETCH(bool, withResults);
        QTemporaryDir dir;
        if (withResults) {
            ResultStore seed(dir.filePath("results.bin"));
            for (int i = 0; i < 30; ++i)
                QVERIFY(seed.append(makeResult(i % resultTotal, stamp(2025, 1, 1) + i * 86400000.0)));
            seed.waitForWrites();
        }
        AppContext::Options options;
        options.configDirectory = options.dataDirectory = options.themeDirectory = dir.path();
        options.languageFile = dir.path() + "/language";
        options.seed = 9.0;
        AppContext app(options);
        ProfileModel &profile = app.profile;

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        app.expose(engine);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        QVERIFY(!profile.active());
        QTest::keyClick(window, Qt::Key_3, Qt::ControlModifier);
        QTRY_VERIFY(profile.active());
        QTest::qWait(100);

        auto *view = window->findChild<QQuickItem *>("profile");
        QVERIFY(view);
        auto *empty = view->findChild<QQuickItem *>("profileEmpty");
        auto *flick = view->findChild<QQuickItem *>("profileFlick");
        QVERIFY(empty && flick);
        QCOMPARE(empty->isVisible(), !withResults);
        QCOMPARE(flick->isVisible(), withResults);

        if (withResults) {
            QTRY_VERIFY(view->hasActiveFocus());
            // Page Down scrolls the column, Left and Right pick the key.
            QCOMPARE(flick->property("contentY").toDouble(), 0.0);
            QTest::keyClick(window, Qt::Key_PageDown);
            QVERIFY(flick->property("contentY").toDouble() > 0);
            QTest::keyClick(window, Qt::Key_Home);
            QCOMPARE(flick->property("contentY").toDouble(), 0.0);
            const int first = profile.selectedKey();
            QTest::keyClick(window, Qt::Key_Right);
            QVERIFY(profile.selectedKey() != first);
            QTest::keyClick(window, Qt::Key_Left);
            QCOMPARE(profile.selectedKey(), first);
            // Every section scrolls through without a warning; light up the
            // calendar's tooltip and the heatmap on the way.
            QTest::keyClick(window, Qt::Key_End);
            QTest::qWait(50);
        }
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }
};

QTEST_MAIN(ProfileTests)
#include "profile_tests.moc"
