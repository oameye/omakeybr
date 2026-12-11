#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "binaryio.h"
#include "learning.h"
#include "mathlib.h"
#include "result.h"
#include "resultio.h"
#include "resultio_ids.h"
#include "resultstats.h"
#include "resultstore.h"
#include "settings.h"

namespace {

QByteArray readAll(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool writeFile(const QString &path, const QByteArray &data) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
}

const QJsonObject &fixtures() {
    static const QJsonObject object = [] {
        QFile file(QFINDTESTDATA("fixtures/storage.json"));
        return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
    }();
    return object;
}

Result resultFromFixture(const QJsonValue &value) {
    const QJsonObject o = value.toObject();
    Result r;
    r.layout = o["layout"].toString();
    r.textType = o["textType"].toString();
    r.timeStamp = o["timeStamp"].toDouble();
    r.length = o["length"].toInt();
    r.time = o["time"].toInt();
    r.errors = o["errors"].toInt();
    std::vector<Sample> samples;
    for (const QJsonValue &s : o["histogram"].toArray()) {
        const QJsonArray a = s.toArray();
        samples.push_back({static_cast<CodePoint>(a[0].toInt()), a[1].toInt(), a[2].toInt(), a[3].toInt()});
    }
    r.histogram = Histogram(samples);
    return r;
}

std::vector<Result> fixtureResults(const char *key = "results") {
    std::vector<Result> results;
    for (const QJsonValue &v : fixtures()[key].toArray())
        results.push_back(resultFromFixture(v));
    return results;
}

bool near(double a, double b, double tolerance = 1e-9) {
    if (std::isnan(a) || std::isnan(b))
        return std::isnan(a) && std::isnan(b);
    return std::abs(a - b) <= tolerance * std::max(1.0, std::max(std::abs(a), std::abs(b)));
}

bool sameResult(const Result &a, const Result &b) {
    if (a.layout != b.layout || a.textType != b.textType || a.timeStamp != b.timeStamp || a.length != b.length
        || a.time != b.time || a.errors != b.errors || a.histogram.samples().size() != b.histogram.samples().size())
        return false;
    for (const auto &[cp, s] : a.histogram.samples()) {
        const Sample *t = b.histogram.get(cp);
        if (!t || t->hitCount != s.hitCount || t->missCount != s.missCount || t->timeToType != s.timeToType)
            return false;
    }
    return true;
}

bool sameResults(const std::vector<Result> &a, const std::vector<Result> &b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), sameResult);
}

void verifyMetric(const Metric &m, const QJsonValue &expected) {
    const QJsonArray e = expected.toArray();
    QVERIFY(near(m.last, e[0].toDouble()));
    QVERIFY(near(m.delta, e[1].toDouble()));
    QVERIFY(near(m.min, e[2].toDouble()));
    QVERIFY(near(m.max, e[3].toDouble()));
    QVERIFY(near(m.avg, e[4].toDouble()));
}

void verifySummary(const SummaryStats &s, const QJsonValue &expected) {
    const QJsonObject e = expected.toObject();
    QCOMPARE(s.count, e["count"].toInt());
    QVERIFY(near(s.time, e["time"].toDouble()));
    verifyMetric(s.speed, e["speed"]);
    verifyMetric(s.accuracy, e["accuracy"]);
    verifyMetric(s.score, e["score"]);
}

Result simple(double timeStamp, int errors = 0) {
    Result r;
    r.timeStamp = timeStamp;
    r.length = 40;
    r.time = 12000;
    r.errors = errors;
    r.histogram = Histogram({{'a', 5, 0, 200}, {'b', 5, 0, 210}, {'c', 5, 1, 220}});
    return r;
}

} // namespace

class StorageTests : public QObject {
    Q_OBJECT

private slots:
    void binaryRoundTrip();
    void binaryRejectsBadVlq();
    void resultRoundTrip();
    void readsUpstreamFile();
    void writesWhatUpstreamWrites();
    void legacyJson();
    void downloadJson();
    void corruptFileIsReported();
    void storeAppends();
    void storeClears();
    void storeImportDedupes();
    void storeExports();
    void storeKeepsCorruptFile();
    void summaryDailyAndGroups();
    void streaks();
    void recover();
    void learningRate();
    void dailyGoal();
    void regression();
    void settingsDefaults();
    void settingsClamp();
    void settingsPersist();
    void settingsRejectsBadValues();
    void settingsSurvivesCorruptFile();
};

void StorageTests::binaryRoundTrip() {
    BinaryWriter w;
    const quint32 uints[] = {0, 1, 127, 128, 16256, 16257, 2080768, 2080769, 266338304, 266338305, 0xffffffffu};
    for (quint32 v : uints)
        w.putUintVlq(v);
    const qint32 ints[] = {0, 1, -1, 63, -64, 64, 1000000, -1000000, INT32_MAX, INT32_MIN};
    for (qint32 v : ints)
        w.putIntVlq(v);
    w.putUint8(200).putUint16(0xabcd).putInt32(-5).putUint32(0xdeadbeef).putFloat32(1.5f).putFloat64(-2.25);
    w.putString(QStringLiteral("aé€\U0001F600 z")).putString(QString());

    BinaryReader r(w.buffer());
    for (quint32 v : uints)
        QCOMPARE(r.getUintVlq(), v);
    for (qint32 v : ints)
        QCOMPARE(r.getIntVlq(), v);
    QCOMPARE(r.getUint8(), 200);
    QCOMPARE(r.getUint16(), 0xabcd);
    QCOMPARE(r.getInt32(), -5);
    QCOMPARE(r.getUint32(), 0xdeadbeefu);
    QCOMPARE(r.getFloat32(), 1.5f);
    QCOMPARE(r.getFloat64(), -2.25);
    QCOMPARE(r.getString(), QStringLiteral("aé€\U0001F600 z"));
    QCOMPARE(r.getString(), QString());
    QCOMPARE(r.remaining(), 0);
    QVERIFY_THROWS_EXCEPTION(DataError, r.getUint8());

    // Big-endian, and the VLQ bytes upstream's tests expect.
    BinaryWriter v;
    v.putUint16(0x0102).putUintVlq(300);
    QCOMPARE(v.buffer(), QByteArray("\x01\x02\x82\x2c", 4));
}

void StorageTests::binaryRejectsBadVlq() {
    // Six continuation bytes: too many trailing bits.
    BinaryReader trailing(QByteArray("\x80\x80\x80\x80\x80\x01", 6));
    QVERIFY_THROWS_EXCEPTION(DataError, trailing.getUintVlq());
    // The fifth byte may only carry four bits of a 32-bit value.
    BinaryReader leading(QByteArray("\xff\x80\x80\x80\x01", 5));
    QVERIFY_THROWS_EXCEPTION(DataError, leading.getUintVlq());
    // A string longer than the data.
    BinaryReader shortString(QByteArray("\x05" "ab", 3));
    QVERIFY_THROWS_EXCEPTION(DataError, shortString.getString());
}

void StorageTests::resultRoundTrip() {
    const std::vector<Result> results = fixtureResults();
    QCOMPARE(results.size(), size_t(60));
    const QByteArray file = ResultIo::formatFile(results);
    QCOMPARE(file.left(8), QByteArray("KEYB\0\0\0\x02", 8));
    const auto parsed = ResultIo::parseFile(file);
    QVERIFY2(parsed.ok(), qPrintable(parsed.error));
    QVERIFY(sameResults(parsed.results, results));
    // Chunks concatenate, which is what an append relies on.
    QCOMPARE(ResultIo::header() + ResultIo::fileChunk({results[0]}) + ResultIo::fileChunk({results[1]}),
             ResultIo::formatFile({results[0], results[1]}));
    // An empty file is an empty list.
    QVERIFY(ResultIo::parseFile(QByteArray()).ok());
    QVERIFY(ResultIo::parseFile(ResultIo::header()).results.empty());
}

void StorageTests::readsUpstreamFile() {
    const QByteArray bytes = readAll(QFINDTESTDATA("fixtures/upstream_results.bin"));
    QVERIFY(!bytes.isEmpty());
    const auto parsed = ResultIo::parseFile(bytes);
    QVERIFY2(parsed.ok(), qPrintable(parsed.error));
    QVERIFY(sameResults(parsed.results, fixtureResults()));
}

void StorageTests::writesWhatUpstreamWrites() {
    // Byte for byte, so keybr.com reads our export as its own.
    QCOMPARE(ResultIo::formatFile(fixtureResults()), readAll(QFINDTESTDATA("fixtures/upstream_results.bin")));
}

void StorageTests::legacyJson() {
    const QByteArray json = R"([
      {"l":"us","m":"guided","ts":1700000000000,"n":40,"t":12000,"e":1,
       "h":{"97":{"h":5,"m":0,"t":200.4},"98":{"h":5,"m":1,"t":210},"99":{"h":5,"m":0,"t":220}}},
      {"l":"nonsense","m":"guided","ts":1,"n":1,"t":1,"e":0,"h":{}},
      {"l":"en-dvorak","m":"custom","ts":1700000100000,"n":40,"t":12000,"e":0,"h":{"97":{"h":1,"m":0,"t":100}}}
    ])";
    const auto parsed = ResultIo::parseLegacyJson(json);
    QVERIFY2(parsed.ok(), qPrintable(parsed.error));
    QCOMPARE(parsed.results.size(), size_t(2)); // The unknown layout is dropped, as upstream does.
    QCOMPARE(parsed.results[0].layout, QStringLiteral("en-us"));
    QCOMPARE(parsed.results[0].textType, QStringLiteral("generated"));
    QCOMPARE(parsed.results[0].histogram.get('a')->timeToType, 200);
    QCOMPARE(parsed.results[1].textType, QStringLiteral("natural"));
    QVERIFY(!ResultIo::parseLegacyJson("{").ok());
}

void StorageTests::downloadJson() {
    // keybr's "Download data" file, as `JSON.stringify` writes its results.
    const QByteArray json = R"([
      {"layout":"en-us","textType":"generated","timeStamp":"2023-11-14T22:13:20.000Z","length":40,"time":12000,
       "errors":1,"speed":200,"histogram":[{"codePoint":97,"hitCount":5,"missCount":0,"timeToType":200.4},
       {"codePoint":98,"hitCount":5,"missCount":1,"timeToType":210}]},
      {"layout":"nonsense","textType":"generated","timeStamp":"2023-11-14T22:13:20.000Z","length":1,"time":1,
       "errors":0,"speed":60000,"histogram":[]},
      {"layout":"de-de","textType":"natural","timeStamp":"2023-11-14T22:15:00.000Z","length":40,"time":12000,
       "errors":0,"speed":200,"histogram":[{"codePoint":97,"hitCount":1,"missCount":0,"timeToType":100}]}
    ])";
    const auto parsed = ResultIo::parseAny(json);
    QVERIFY2(parsed.ok(), qPrintable(parsed.error));
    QCOMPARE(parsed.results.size(), size_t(2)); // The unknown layout is dropped.
    QCOMPARE(parsed.results[0].layout, QStringLiteral("en-us"));
    QCOMPARE(parsed.results[0].textType, QStringLiteral("generated"));
    QCOMPARE(parsed.results[0].timeStamp, 1700000000000.0);
    QCOMPARE(parsed.results[0].errors, 1);
    QCOMPARE(parsed.results[0].histogram.get('a')->timeToType, 200);
    QCOMPARE(parsed.results[0].histogram.get('b')->missCount, 1);
    QCOMPARE(parsed.results[1].layout, QStringLiteral("de-de"));
    QCOMPARE(parsed.results[1].textType, QStringLiteral("natural"));
}

void StorageTests::corruptFileIsReported() {
    const QByteArray good = ResultIo::formatFile(fixtureResults());
    QVERIFY(!ResultIo::parseFile(QByteArray("nonsense bytes")).ok());
    QCOMPARE(ResultIo::parseFile(QByteArray("KEYB\0\0\0\x03", 8) + good.mid(8)).error, QStringLiteral("Invalid header"));
    QVERIFY(!ResultIo::parseFile(good.left(good.size() - 3)).ok()); // Cut in the middle of a record.
    QByteArray badXid = good;
    badXid[8] = char(0xfe); // The first layout byte.
    QVERIFY(!ResultIo::parseFile(badXid).ok());
    // A result with no place in the format is not written.
    Result unknown = simple(1700000000000);
    unknown.layout = "no-such-layout";
    QVERIFY(ResultIo::fileChunk({unknown}).isEmpty());
}

void StorageTests::storeClears() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("results.bin");
    const std::vector<Result> results = fixtureResults();
    {
        ResultStore store(path);
        QVERIFY(store.append(results[0]));
        QVERIFY(store.append(results[1]));
        QSignalSpy changed(&store, &ResultStore::resultsChanged);
        QVERIFY(store.clear());
        QCOMPARE(changed.count(), 1);
        QCOMPARE(store.count(), 0);
        store.waitForWrites();
    }
    // The file is rewritten empty, so the results stay gone after a restart.
    ResultStore again(path);
    QVERIFY(again.error().isEmpty());
    QCOMPARE(again.count(), 0);
    QVERIFY(again.append(results[2]));
    again.waitForWrites();
    QVERIFY(sameResults(ResultStore(path).results(), {results[2]}));
}

void StorageTests::storeAppends() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("sub/results.bin"); // The directory does not exist yet.
    const std::vector<Result> results = fixtureResults();
    {
        ResultStore store(path);
        QVERIFY(store.error().isEmpty());
        QCOMPARE(store.count(), 0);
        QVERIFY(store.append(results[0]));
        QVERIFY(store.append(results[1]));
        store.waitForWrites();
    }
    QCOMPARE(readAll(path), ResultIo::formatFile({results[0], results[1]})); // One header only.
    {
        ResultStore store(path);
        QCOMPARE(store.count(), 2);
        QVERIFY(store.append(results[2]));
        store.waitForWrites();
        QVERIFY(sameResults(store.results(), {results[0], results[1], results[2]}));
    }
    ResultStore again(path);
    QVERIFY(sameResults(again.results(), {results[0], results[1], results[2]}));
    // A result keybr's format cannot hold is refused.
    Result unknown = simple(1700000000000);
    unknown.textType = "poetry";
    QVERIFY(!again.append(unknown));
    QCOMPARE(again.count(), 3);
}

void StorageTests::storeImportDedupes() {
    QTemporaryDir dir;
    const QString upstream = QFINDTESTDATA("fixtures/upstream_results.bin");
    const std::vector<Result> results = fixtureResults();
    const QString path = dir.filePath("results.bin");
    {
        ResultStore store(path);
        const auto first = store.importFile(upstream);
        QVERIFY2(first.error.isEmpty(), qPrintable(first.error));
        QCOMPARE(first.added, 60);
        QCOMPARE(first.skipped, 0);
        const auto second = store.importFile(upstream);
        QCOMPARE(second.added, 0);
        QCOMPARE(second.skipped, 60);
        QCOMPARE(store.count(), 60);
        store.waitForWrites();
    }
    QVERIFY(sameResults(ResultIo::parseFile(readAll(path)).results, results));

    // A store that already holds some of them, and one result of its own.
    const QString partial = dir.filePath("partial.bin");
    {
        ResultStore store(partial);
        for (size_t i = 0; i < 10; ++i)
            QVERIFY(store.append(results[i * 2]));
        const Result mine = simple(results[0].timeStamp - 5000);
        QVERIFY(store.append(mine));
        const auto outcome = store.importFile(upstream);
        QCOMPARE(outcome.added, 50);
        QCOMPARE(outcome.skipped, 10);
        QCOMPARE(store.count(), 61);
        store.waitForWrites();
    }
    ResultStore reread(partial);
    QCOMPARE(reread.count(), 61);
    for (size_t i = 1; i < reread.results().size(); ++i) // The import leaves the list in time order.
        QVERIFY(reread.results()[i - 1].timeStamp <= reread.results()[i].timeStamp);

    // The legacy JSON imports too.
    const QString jsonPath = dir.filePath("old.json");
    QVERIFY(writeFile(jsonPath, R"([{"l":"us","m":"guided","ts":1700000000000,"n":40,"t":12000,"e":1,
        "h":{"97":{"h":5,"m":0,"t":200},"98":{"h":5,"m":1,"t":210},"99":{"h":5,"m":0,"t":220}}}])"));
    ResultStore store(dir.filePath("json.bin"));
    QCOMPARE(store.importFile(jsonPath).added, 1);

    // A file that is not a result file is an error and changes nothing.
    const QString junk = dir.filePath("junk");
    QVERIFY(writeFile(junk, "junk"));
    QVERIFY(!store.importFile(junk).error.isEmpty());
    QVERIFY(!store.importFile(dir.filePath("missing")).error.isEmpty());
    QCOMPARE(store.count(), 1);
}

void StorageTests::storeExports() {
    QTemporaryDir dir;
    ResultStore store(dir.filePath("results.bin"));
    const std::vector<Result> results = fixtureResults();
    for (size_t i = 0; i < 5; ++i)
        QVERIFY(store.append(results[i]));
    QSignalSpy spy(&store, &ResultStore::exported);
    const QString target = dir.filePath("export.bin");
    store.exportTo(target);
    QVERIFY(spy.wait(5000));
    QCOMPARE(spy.at(0).at(0).toString(), target);
    QVERIFY(spy.at(0).at(1).toString().isEmpty());
    QCOMPARE(readAll(target), ResultIo::formatFile({results.begin(), results.begin() + 5}));

    QSignalSpy failed(&store, &ResultStore::exported);
    store.exportTo(dir.filePath("results.bin/inside-a-file")); // A file is no directory.
    QVERIFY(failed.wait(5000));
    QVERIFY(!failed.at(0).at(1).toString().isEmpty());
}

void StorageTests::storeKeepsCorruptFile() {
    QTemporaryDir dir;
    const QString path = dir.filePath("results.bin");
    const QByteArray damaged = ResultIo::formatFile(fixtureResults()).left(100);
    QVERIFY(writeFile(path, damaged));
    ResultStore store(path);
    QVERIFY(!store.error().isEmpty());
    QVERIFY(!store.writable());
    QCOMPARE(store.count(), 0);
    QVERIFY(!store.append(simple(1700000000000)));
    QVERIFY(!store.importFile(QFINDTESTDATA("fixtures/upstream_results.bin")).error.isEmpty());
    QVERIFY(!store.error().isEmpty());
    store.waitForWrites();
    QCOMPARE(readAll(path), damaged); // Untouched.

    QVERIFY(store.discardCorrupt());
    QCOMPARE(readAll(path + ".corrupt"), damaged);
    QVERIFY(store.error().isEmpty());
    QVERIFY(store.writable());
    QVERIFY(store.append(simple(1700000000000)));
    store.waitForWrites();
    QCOMPARE(ResultIo::parseFile(readAll(path)).results.size(), size_t(1));
}

void StorageTests::summaryDailyAndGroups() {
    const std::vector<Result> results = fixtureResults();
    verifySummary(makeSummaryStats(results), fixtures()["summary"]);

    const LocalDate today(2024, 3, 14);
    QCOMPARE(today.value(), QStringLiteral("2024-03-14"));
    QCOMPARE(today.dayOfWeek(), 4); // A Thursday.
    QCOMPARE(today.plusDays(20).value(), QStringLiteral("2024-04-03"));
    QCOMPARE(today.minusDays(14).value(), QStringLiteral("2024-02-29"));
    QVERIFY_THROWS_EXCEPTION(std::invalid_argument, LocalDate(2001, 2, 29));

    const DailyStatsMap daily(results, today);
    const QJsonArray days = fixtures()["daily"].toArray();
    QCOMPARE(daily.all().size(), static_cast<size_t>(days.size()));
    for (size_t i = 0; i < daily.all().size(); ++i) {
        const QJsonObject e = days[static_cast<int>(i)].toObject();
        QCOMPARE(daily.all()[i].date.value(), e["date"].toString());
        QCOMPARE(static_cast<int>(daily.all()[i].results.size()), e["count"].toInt());
        verifySummary(daily.all()[i].stats, e["stats"]);
    }
    verifySummary(daily.today().stats, fixtures()["todayStats"]);
    QVERIFY(daily.has(today));
    QVERIFY(!daily.has(LocalDate(2030, 1, 1)));
    QCOMPARE(DailyStatsMap(results, LocalDate(2030, 1, 1)).today().stats.count, 0);

    const auto layouts = groupByLayout(results);
    const QJsonArray byLayout = fixtures()["byLayout"].toArray();
    QCOMPARE(layouts.size(), static_cast<size_t>(byLayout.size()));
    for (size_t i = 0; i < layouts.size(); ++i) {
        QCOMPARE(layouts[i].key, byLayout[static_cast<int>(i)].toArray()[0].toString());
        QCOMPARE(static_cast<int>(layouts[i].results.size()), byLayout[static_cast<int>(i)].toArray()[1].toInt());
    }
    const auto families = groupByLayoutFamily(results);
    const QJsonArray byFamily = fixtures()["byFamily"].toArray();
    QCOMPARE(families.size(), static_cast<size_t>(byFamily.size()));
    for (size_t i = 0; i < families.size(); ++i) {
        QCOMPARE(families[i].key, byFamily[static_cast<int>(i)].toArray()[0].toString());
        QCOMPARE(static_cast<int>(families[i].results.size()), byFamily[static_cast<int>(i)].toArray()[1].toInt());
    }

    const LocalDateRange range = ::today(today);
    QVERIFY(range.includes(today.timeStamp()));
    QVERIFY(!range.includes(today.timeStamp() - 1));
    QVERIFY(!range.includes(today.plusDays(1).timeStamp()));
    QVERIFY(yesterday(today).includes(today.minusDays(1).timeStamp()));
}

void StorageTests::streaks() {
    const std::vector<Result> results = fixtureResults();
    const auto longest = MutableStreakList::findLongest(results);
    const QJsonArray expected = fixtures()["longest"].toArray();
    QCOMPARE(longest.size(), static_cast<size_t>(expected.size()));
    for (size_t i = 0; i < longest.size(); ++i) {
        const QJsonObject e = expected[static_cast<int>(i)].toObject();
        QVERIFY(near(longest[i].level, e["level"].toDouble()));
        const QJsonArray stamps = e["timeStamps"].toArray();
        QCOMPARE(longest[i].results.size(), static_cast<size_t>(stamps.size()));
        for (size_t k = 0; k < longest[i].results.size(); ++k)
            QCOMPARE(longest[i].results[k].timeStamp, stamps[static_cast<int>(k)].toDouble());
    }

    MutableStreakList list;
    for (const Result &r : results)
        list.append(r);
    const QJsonArray current = fixtures()["current"].toArray();
    QCOMPARE(static_cast<int>(list.streak1().results.size()), current[0].toInt());
    QCOMPARE(static_cast<int>(list.streak2().results.size()), current[1].toInt());
    QCOMPARE(static_cast<int>(list.streak3().results.size()), current[2].toInt());

    // Lesson by lesson, with the lengths upstream reports after each.
    MutableStreakList live;
    const QJsonArray errors = fixtures()["liveErrors"].toArray();
    const QJsonArray lengths = fixtures()["liveLengths"].toArray();
    for (int i = 0; i < errors.size(); ++i) {
        live.append(simple(1700000000000 + i, errors[i].toInt()));
        const QJsonArray e = lengths[i].toArray();
        QCOMPARE(static_cast<int>(live.streak1().results.size()), e[0].toInt());
        QCOMPARE(static_cast<int>(live.streak2().results.size()), e[1].toInt());
        QCOMPARE(static_cast<int>(live.streak3().results.size()), e[2].toInt());
    }
}

void StorageTests::recover() {
    const std::vector<Result> raw = fixtureResults("raw");
    QCOMPARE(raw.size(), size_t(3));
    QVERIFY(raw[0].validate());
    QVERIFY(!raw[1].validate());
    const auto recovered = recoverResults(raw);
    const QJsonArray expected = fixtures()["recovered"].toArray();
    QCOMPARE(recovered.size(), static_cast<size_t>(expected.size()));
    for (size_t i = 0; i < recovered.size(); ++i) {
        QCOMPARE(recovered[i].timeStamp, expected[static_cast<int>(i)].toArray()[0].toDouble());
        QCOMPARE(recovered[i].complexity(), expected[static_cast<int>(i)].toArray()[1].toInt());
        QVERIFY(recovered[i].validate());
    }
}

void StorageTests::learningRate() {
    const QJsonArray cases = fixtures()["learning"].toArray();
    for (const QJsonValue &c : cases) {
        const QJsonObject e = c.toObject();
        std::vector<KeySample> samples;
        for (const QJsonValue &s : e["samples"].toArray()) {
            const QJsonArray a = s.toArray();
            samples.push_back({a[0].toInt(), a[1].toDouble(), a[2].toInt(), a[3].toInt(), a[4].toDouble(), a[5].toDouble()});
        }
        const Target target{e["targetSpeed"].toDouble()};
        const auto rate = LearningRate::from(samples, target);
        QVERIFY(rate.has_value());
        QCOMPARE(static_cast<int>(rate->indices().size()), e["n"].toInt());
        const QJsonArray coef = e["coef"].toArray();
        QCOMPARE(rate->model().coef().size(), static_cast<size_t>(coef.size()));
        for (int i = 0; i < coef.size(); ++i)
            QVERIFY(near(rate->model().coef()[static_cast<size_t>(i)], coef[i].toDouble()));
        QVERIFY(near(rate->certainty(), e["certainty"].toDouble(NAN)));
        QVERIFY(near(rate->learningRate(), e["learningRate"].toDouble(NAN)));
        QVERIFY(near(rate->remainingLessons(), e["remainingLessons"].toDouble(NAN)));
    }
    // Too little data: no rate.
    QVERIFY(!LearningRate::from({}, Target{175}).has_value());

    const QJsonObject example = fixtures()["example"].toObject();
    const LearningRate rate = LearningRate::example(Target{175});
    QVERIFY(near(rate.certainty(), example["certainty"].toDouble()));
    QVERIFY(near(rate.learningRate(), example["learningRate"].toDouble()));
    QVERIFY(near(rate.remainingLessons(), example["remainingLessons"].toDouble()));
    QCOMPARE(rate.model().coef().size(), size_t(3));
}

void StorageTests::dailyGoal() {
    const std::vector<Result> results = fixtures().isEmpty() ? std::vector<Result>() : fixtureResults();
    MutableDailyGoal goal(30, ::today(LocalDate(2024, 3, 14)));
    for (const Result &r : results)
        goal.append(r);
    const QJsonObject e = fixtures()["dailyGoal"].toObject();
    QVERIFY(near(goal.copy().goal, e["goal"].toDouble()));
    QVERIFY(near(goal.copy().value, e["value"].toDouble()));
    QVERIFY(goal.copy().value > 0);
    QCOMPARE(MutableDailyGoal(0).measure(60000), 0.0); // A zero goal turns it off.
    QVERIFY(near(MutableDailyGoal(2).measure(60000), 0.5));
}

void StorageTests::regression() {
    const QJsonObject e = fixtures()["regression"].toObject();
    std::vector<double> x;
    std::vector<double> y;
    for (const QJsonValue &v : e["x"].toArray())
        x.push_back(v.toDouble());
    for (const QJsonValue &v : e["y"].toArray())
        y.push_back(v.toDouble());
    for (const QJsonValue &f : e["fits"].toArray()) {
        const QJsonObject fit = f.toObject();
        const Polynomial model = polynomialRegression(x, y, fit["degree"].toInt());
        const QJsonArray coef = fit["coef"].toArray();
        QCOMPARE(model.coef().size(), static_cast<size_t>(coef.size()));
        for (int i = 0; i < coef.size(); ++i)
            QVERIFY(near(model.coef()[static_cast<size_t>(i)], coef[i].toDouble()));
        QVERIFY(near(r2(x, y, model), fit["r2"].toDouble()));
    }
    const QJsonArray linear = e["linear"].toArray();
    const Polynomial line = linearRegression(x, y);
    QVERIFY(near(line.coef()[0], linear[0].toDouble()));
    QVERIFY(near(line.coef()[1], linear[1].toDouble()));

    // Trailing zeros drop, and the derivative follows.
    const Polynomial p = Polynomial::from({1, 2, 3, 0, 0});
    QCOMPARE(p.degree(), 2);
    QCOMPARE(p.eval(2), 17.0);
    QCOMPARE(p.derivative().eval(2), 14.0);
    QVERIFY_THROWS_EXCEPTION(std::invalid_argument, linearRegression({}, {}));
}

void StorageTests::settingsDefaults() {
    QTemporaryDir dir;
    Settings s(dir.filePath("settings.json"));
    QVERIFY(s.error().isEmpty());
    QCOMPARE(s.get("lesson.type").toString(), QStringLiteral("guided"));
    QCOMPARE(s.get("lesson.targetSpeed").toDouble(), 175.0);
    QCOMPARE(s.get("lesson.dailyGoal").toDouble(), 30.0);
    QCOMPARE(s.get("lesson.guided.naturalWords").toBool(), true);
    QCOMPARE(s.get("lesson.guided.keyboardOrder").toBool(), false);
    QCOMPARE(s.get("lesson.wordList.wordListSize").toDouble(), 1000.0);
    QCOMPARE(s.get("lesson.books.book").toString(), QStringLiteral("en-alice-wonderland"));
    QCOMPARE(s.get("lesson.customText.content").toString(), QStringLiteral("The quick brown fox jumps over the lazy dog."));
    QCOMPARE(s.get("lesson.code.syntax").toString(), QStringLiteral("html"));
    QCOMPARE(s.get("lesson.code.flags").toStringList(),
             (QStringList{"capitals", "comments", "defs", "numbers", "strings", "types"}));
    QCOMPARE(s.get("keyboard.layout").toString(), QStringLiteral("en-us"));
    QCOMPARE(s.get("keyboard.language").toString(), QStringLiteral("en"));
    QCOMPARE(s.get("keyboard.geometry").toString(), QStringLiteral("ansi101"));
    QCOMPARE(s.get("ui.speedUnit").toString(), QStringLiteral("wpm"));
    QCOMPARE(s.get("textInput.soundVolume").toDouble(), 0.5);
    QCOMPARE(s.get("textInput.stopOnError").toBool(), true);
    QCOMPARE(s.get("textInput.spaceSkipsWords").toBool(), false);
    QVERIFY(!s.get("no.such.key").isValid());

    QCOMPARE(s.caretShapeStyle(), Settings::CaretShapeStyle::Underline);
    QCOMPARE(s.caretMovementStyle(), Settings::CaretMovementStyle::Smooth);
    QCOMPARE(s.whitespaceStyle(), Settings::WhitespaceStyle::Bullet);
    QCOMPARE(s.emulation(), Settings::Emulation::Forward);
    QCOMPARE(s.playSounds(), Settings::PlaySounds::None);
    QCOMPARE(s.practiceView(), Settings::View::Normal);
    QVERIFY(near(s.speedUnitFactor(), 0.2));

    const LessonSettings lesson = s.lessonSettings();
    QCOMPARE(lesson.length, 0.0);
    QCOMPARE(lesson.naturalWords, true);
    QCOMPARE(lesson.alphabetSize, 0.0);
    QCOMPARE(lesson.recoverKeys, false);
    QCOMPARE(lesson.capitals, 0.0);
    QCOMPARE(lesson.punctuators, 0.0);
    QCOMPARE(lesson.repeatWords, 1);
    QCOMPARE(lesson.targetSpeed, 175.0);
    QCOMPARE(lesson.dailyGoal, 30);
    const TextInputSettings input = s.textInputSettings();
    QVERIFY(input.stopOnError && input.forgiveErrors && !input.spaceSkipsWords);

    // Every layout id the results format knows is a valid keyboard.layout.
    QCOMPARE(s.choices("keyboard.layout").size(), static_cast<qsizetype>(layoutIds().size()));
    // Nothing is written until something changes.
    QVERIFY(!QFile::exists(dir.filePath("settings.json")));
}

void StorageTests::settingsClamp() {
    QTemporaryDir dir;
    Settings s(dir.filePath("settings.json"));
    const QJsonArray expected = fixtures()["clamp"].toArray();
    for (const QJsonValue &pair : expected) { // Upstream's numberProp for lesson.targetSpeed.
        QVERIFY(s.set("lesson.targetSpeed", pair.toArray()[0].toDouble()));
        QCOMPARE(s.get("lesson.targetSpeed").toDouble(), pair.toArray()[1].toDouble());
    }
    s.set("lesson.dailyGoal", 500);
    QCOMPARE(s.get("lesson.dailyGoal").toDouble(), 120.0);
    s.set("lesson.repeatWords", 0);
    QCOMPARE(s.lessonSettings().repeatWords, 1);
    s.set("lesson.length", 1.5);
    QCOMPARE(s.get("lesson.length").toDouble(), 1.0);
    s.set("lesson.wordList.wordListSize", 3);
    QCOMPARE(s.get("lesson.wordList.wordListSize").toDouble(), 10.0);
    s.set("textInput.soundVolume", -1);
    QCOMPARE(s.get("textInput.soundVolume").toDouble(), 0.0);
    s.set("lesson.customText.content", QString(20000, QLatin1Char('x')));
    QCOMPARE(s.get("lesson.customText.content").toString().size(), 10000);
    s.set("lesson.code.flags", QStringList{"types", "bogus", "defs"});
    QCOMPARE(s.get("lesson.code.flags").toStringList(), (QStringList{"types", "defs"}));
}

void StorageTests::settingsPersist() {
    QTemporaryDir dir;
    const QString path = dir.filePath("config/settings.json");
    {
        Settings s(path);
        QSignalSpy spy(&s, &Settings::changed);
        QVERIFY(s.set("lesson.targetSpeed", 300));
        QVERIFY(s.set("keyboard.layout", "en-dvorak"));
        QVERIFY(s.set("textInput.spaceSkipsWords", true));
        QVERIFY(s.set("textDisplay.caretShapeStyle", "block"));
        QVERIFY(s.set("lesson.guided.naturalWords", true)); // The default, so no change to announce.
        QCOMPARE(spy.count(), 4);
        QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("lesson.targetSpeed"));
        QVERIFY(s.save());
    }
    const QJsonObject file = QJsonDocument::fromJson(readAll(path)).object();
    QCOMPARE(file["lesson.targetSpeed"].toDouble(), 300.0);
    QCOMPARE(file["keyboard.layout"].toString(), QStringLiteral("en-dvorak"));
    QCOMPARE(file["textDisplay.caretShapeStyle"].toString(), QStringLiteral("block"));
    {
        Settings s(path);
        QVERIFY(s.error().isEmpty());
        QCOMPARE(s.lessonSettings().targetSpeed, 300.0);
        QCOMPARE(s.keyboardLayout(), QStringLiteral("en-dvorak"));
        QCOMPARE(s.caretShapeStyle(), Settings::CaretShapeStyle::Block);
        QVERIFY(s.textInputSettings().spaceSkipsWords);
        QSignalSpy spy(&s, &Settings::changed);
        s.reset();
        QCOMPARE(spy.count(), 4);
        QCOMPARE(s.lessonSettings().targetSpeed, 175.0);
    }
    // Reset saved itself when the object went away.
    Settings back(path);
    QCOMPARE(back.lessonSettings().targetSpeed, 175.0);

    // A change saves by itself after a moment.
    const QString later = dir.filePath("later.json");
    Settings timed(later);
    timed.set("ui.speedUnit", "cpm");
    QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(later), 3000);
    QVERIFY(near(timed.speedUnitFactor(), 1));
}

void StorageTests::settingsRejectsBadValues() {
    QTemporaryDir dir;
    const QString path = dir.filePath("settings.json");
    // Stored values of the wrong type or outside the choices read as defaults;
    // keys this version does not know are kept for the next one.
    QVERIFY(writeFile(path, R"({"lesson.targetSpeed":"fast","lesson.type":"nonsense","keyboard.colors":1,
        "lesson.dailyGoal":9999,"future.key":[1,2]})"));
    Settings s(path);
    QVERIFY(s.error().isEmpty());
    QCOMPARE(s.get("lesson.targetSpeed").toDouble(), 175.0);
    QCOMPARE(s.get("lesson.type").toString(), QStringLiteral("guided"));
    QCOMPARE(s.get("keyboard.colors").toBool(), true);
    QCOMPARE(s.get("lesson.dailyGoal").toDouble(), 120.0);

    QVERIFY(!s.set("lesson.targetSpeed", "fast"));
    QVERIFY(!s.set("lesson.type", "nonsense"));
    QVERIFY(!s.set("keyboard.colors", 1));
    QVERIFY(!s.set("keyboard.layout", "klingon"));
    QVERIFY(!s.set("no.such.key", 1));
    QVERIFY(!s.set("lesson.targetSpeed", qQNaN()));
    QVERIFY(s.save());
    QVERIFY(QJsonDocument::fromJson(readAll(path)).object().contains("future.key"));
}

void StorageTests::settingsSurvivesCorruptFile() {
    QTemporaryDir dir;
    const QString path = dir.filePath("settings.json");
    QVERIFY(writeFile(path, "{ not json"));
    Settings s(path);
    QVERIFY(!s.error().isEmpty());
    QCOMPARE(readAll(path + ".corrupt"), QByteArray("{ not json"));
    QCOMPARE(s.get("lesson.targetSpeed").toDouble(), 175.0);
}

QTEST_MAIN(StorageTests)
#include "storage_tests.moc"
