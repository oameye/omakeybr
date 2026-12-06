#include <QDir>
#include <QFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

#include "appcontext.h"
#include "backend.h"
#include "chartitem.h"
#include "keyboardview.h"
#include "resultstore.h"
#include "settings.h"
#include "textboard.h"
#include "theme.h"
#include "translator.h"
#include "typingtestsession.h"

namespace {

QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A session whose clock is a number the test sets.
struct Fixture {
    QTemporaryDir dir;
    Settings settings{dir.filePath("settings.json")};
    double now = 1000;
    TypingTestSession session{&settings, nullptr, 7.0, [this] { return now; }};

    // Types the next character, `interval` milliseconds after the last.
    bool type(double interval, std::optional<uint> code = std::nullopt) {
        now += interval;
        const auto c = static_cast<char32_t>(code.value_or(static_cast<uint>(session.nextCodePoint())));
        return session.keyPressed(0, QString::fromUcs4(&c, 1), 0);
    }
    void typeAll(int count, double interval) {
        for (int i = 0; i < count && session.state() != "finished"; ++i)
            type(interval);
    }
};

} // namespace

class TypingTestTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QQuickStyle::setStyle("Material");
        AppContext::registerQmlTypes();
    }

    void settingsDefaultToUpstream() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        const TypingTestSettings s = settings.typingTestSettings();
        QCOMPARE(s.type, TextSourceType::CommonWords);
        QCOMPARE(s.language, QString("en"));
        QCOMPARE(s.wordListSize, 1000);
        QCOMPARE(s.book, QString("en-alice-wonderland"));
        QCOMPARE(toDuration(s).type, DurationType::Time);
        QCOMPARE(toDuration(s).value, 15000.0);
        QVERIFY(settings.set("typingTest.wordList.wordListSize", 5));
        QCOMPARE(settings.typingTestSettings().wordListSize, 10); // Clamped as upstream.
        QVERIFY(!settings.set("typingTest.textSource.type", "nonsense"));
    }

    void startsOnTheFirstKey() {
        Fixture f;
        QCOMPARE(f.session.state(), QString("ready"));
        QCOMPARE(f.session.lines().size(), TypingTestSession::numLines);
        QVERIFY(f.session.nextCodePoint() > 0);
        QCOMPARE(f.session.remaining(), 15000.0);
        // Time stands still until a key arrives, however long the wait.
        f.now += 60000;
        f.session.tick();
        QCOMPARE(f.session.state(), QString("ready"));
        f.type(0);
        QCOMPARE(f.session.state(), QString("running"));
        QCOMPARE(f.session.length(), 1);
        QCOMPARE(f.session.elapsed(), 0.0);
    }

    void lengthModeEndsAfterTheCharacters() {
        Fixture f;
        QVERIFY(f.settings.set("typingTest.duration.type", "length"));
        QVERIFY(f.settings.set("typingTest.duration.value", 100));
        QCOMPARE(f.session.durationType(), QString("length"));
        QCOMPARE(f.session.remaining(), 100.0);
        f.typeAll(99, 100);
        QCOMPARE(f.session.state(), QString("running"));
        QCOMPARE(f.session.remaining(), 1.0);
        QVERIFY(f.session.progress() > 0.98 && f.session.progress() < 1);
        f.type(100);
        QCOMPARE(f.session.state(), QString("finished"));

        const QVariantMap report = f.session.report();
        QCOMPARE(report["length"].toInt(), 100);
        QCOMPARE(report["errors"].toInt(), 0);
        QCOMPARE(report["accuracy"].toDouble(), 1.0);
        QCOMPARE(report["time"].toInt(), 9900); // The first key starts the clock.
        QVERIFY(std::abs(report["speed"].toDouble() - 100 / 9.9 * 60) < 1e-6);
        // One rolling-speed point per key after the first, as [x, y] pairs.
        QCOMPARE(report["rollingChart"].toMap()["points"].toList().size(), 2 * 99);
        QVERIFY(report["rollingChart"].toMap()["bumps"].toList().isEmpty());
        // Typing is over, and only Enter moves on.
        QVERIFY(!f.session.keyPressed(0, "a", 0));
        QVERIFY(f.session.keyPressed(Qt::Key_Return, "\r", 0));
        QCOMPARE(f.session.state(), QString("ready"));
        QVERIFY(f.session.report().isEmpty());
    }

    void deletedWordsStayCounted() {
        // Steps are append-only, as upstream collects them through `onStep`.
        Fixture f;
        f.type(100);
        f.type(100);
        QCOMPARE(f.session.steps().size(), size_t(2));
        QVERIFY(f.session.keyPressed(Qt::Key_Backspace, QString(), Qt::ControlModifier));
        QCOMPARE(f.session.steps().size(), size_t(2));
        f.type(100);
        f.type(100);
        QCOMPARE(f.session.steps().size(), size_t(4));
        QCOMPARE(f.session.length(), 4);
    }

    void timeModeEndsWhenTheTimeIsUp() {
        Fixture f; // 15 seconds by default.
        f.type(0);
        f.typeAll(10, 200);
        QCOMPARE(f.session.state(), QString("running"));
        QCOMPARE(f.session.elapsed(), 2000.0);
        // Between keys the clock runs on.
        f.now += 5000;
        f.session.tick();
        QCOMPARE(f.session.elapsed(), 7000.0);
        QCOMPARE(f.session.remaining(), 8000.0);
        QCOMPARE(f.session.state(), QString("running"));
        f.now += 8000;
        f.session.tick();
        QCOMPARE(f.session.state(), QString("finished"));
        QCOMPARE(f.session.remaining(), 0.0);
        QCOMPARE(f.session.report()["length"].toInt(), 11);
        QCOMPARE(f.session.report()["time"].toInt(), 2000);
    }

    void timeModeEndsOnTheKeyThatPassesTheTime() {
        Fixture f;
        f.type(0);
        // Upstream completes on the key at which the time has passed.
        f.typeAll(1000, 200);
        QCOMPARE(f.session.state(), QString("finished"));
        QCOMPARE(f.session.report()["length"].toInt(), 76); // 75 steps of 200 ms is 15 s.
        QCOMPARE(f.session.report()["time"].toInt(), 15000);
    }

    void mistakesCountAgainstAccuracy() {
        Fixture f;
        QVERIFY(f.settings.set("typingTest.duration.type", "length"));
        QVERIFY(f.settings.set("typingTest.duration.value", 50));
        QSignalSpy feedback(&f.session, &TypingTestSession::feedback);
        f.typeAll(10, 150);
        const uint wrong = f.session.nextCodePoint() == 'x' ? 'y' : 'x';
        f.type(150, wrong);
        QCOMPARE(feedback.last().first().toInt(), 2); // Failed.
        f.typeAll(100, 150);
        QCOMPARE(f.session.state(), QString("finished"));
        const QVariantMap report = f.session.report();
        QVERIFY(report["errors"].toInt() >= 1);
        QVERIFY(report["accuracy"].toDouble() < 1);
        QCOMPARE(report["rollingChart"].toMap()["bumps"].toList().size(), report["errors"].toInt());
    }

    void linesScrollAsTheyAreTyped() {
        Fixture f;
        const QVariantList before = f.session.lines();
        QCOMPARE(f.session.activeLine(), 0);
        // Fill the first line.
        int guard = 0;
        while (f.session.activeLine() == 0 && guard++ < 100)
            f.type(100);
        QCOMPARE(f.session.activeLine(), 1);
        QVERIFY(f.session.lines() != before);
        // The caret stays on the third line, and the lines move up past it.
        while (f.session.activeLine() < 2 && guard++ < 300)
            f.type(100);
        const QVariantList third = f.session.lines();
        while (f.session.lines().at(1) == third.at(1) && guard++ < 500)
            f.type(100);
        QCOMPARE(f.session.activeLine(), 2);
        QCOMPARE(f.session.lines().size(), TypingTestSession::numLines);
    }

    void restartKeepsTheTextAndNewTestChangesIt() {
        Fixture f;
        const QVariantList first = f.session.lines();
        f.typeAll(20, 100);
        QCOMPARE(f.session.state(), QString("running"));
        f.session.restart();
        QCOMPARE(f.session.state(), QString("ready"));
        QCOMPARE(f.session.length(), 0);
        QCOMPARE(f.session.lines(), first);
        f.session.newTest();
        QVERIFY(f.session.lines() != first);
        // The next text goes on from where the last one ended.
        f.session.restart();
        QVERIFY(f.session.lines() != first);
    }

    void everySourceMakesLines() {
        for (const QString source : {"commonwords", "pseudowords", "book", "quotes"}) {
            Fixture f;
            QVERIFY(f.settings.set("typingTest.textSource.type", source));
            QVERIFY2(f.session.error().isEmpty(), qPrintable(source));
            QVERIFY2(f.session.nextCodePoint() > 0, qPrintable(source));
            f.typeAll(30, 100);
            QCOMPARE(f.session.length(), 30);
        }
    }

    void liveProgressFollowsTheTyping() {
        Fixture f;
        QVERIFY(f.settings.set("typingTest.duration.type", "length"));
        QVERIFY(f.settings.set("typingTest.duration.value", 100));
        f.type(100);
        f.type(100);
        QCOMPARE(f.session.progress(), 0.02);
        const uint wrong = f.session.nextCodePoint() == 'x' ? 'y' : 'x';
        f.type(100, wrong);
        f.type(100);
        QCOMPARE(f.session.length(), 3);
        QCOMPARE(f.session.progress(), 0.03);
    }

    void reportHoldsEveryChart() {
        Fixture f;
        QVERIFY(f.settings.set("typingTest.duration.type", "length"));
        QVERIFY(f.settings.set("typingTest.duration.value", 100));
        f.typeAll(200, 120);
        QCOMPARE(f.session.state(), QString("finished"));
        const QVariantMap r = f.session.report();
        const QVariantMap speed = r["speedChart"].toMap(), acc = r["accuracyChart"].toMap();
        QCOMPARE(speed["bars"].toList().size(), 751);
        QCOMPARE(acc["bars"].toList().size(), 201); // 80% to 100% in steps of 0.1%.
        // 100 characters in 11.88 s is 505 cpm: far into the crowd's tail.
        QVERIFY(r["speedBeats"].toDouble() > 0.9 && r["speedBeats"].toDouble() <= 1);
        QVERIFY(speed["x"].toDouble() > 0.6 && speed["x"].toDouble() < 0.7);
        // Perfect typing is in the top of the accuracy chart.
        QCOMPARE(r["accuracy"].toDouble(), 1.0);
        QCOMPARE(acc["x"].toDouble(), 1.0);
        QVERIFY(r["accuracyBeats"].toDouble() > 0.9);
        const QVariantMap tt = r["timeToTypeChart"].toMap();
        QCOMPARE(tt["bars"].toList().size(), 1501);
        QVERIFY(tt["bars"].toList().contains(QVariantMap{{"value", 1.0}}));
        const QVariantMap rolling = r["rollingChart"].toMap();
        QCOMPARE(rolling["points"].toList().size(), 2 * 99);
        QVERIFY(rolling["bumps"].toList().isEmpty());
        QVERIFY(rolling["xMax"].toDouble() > rolling["xMin"].toDouble());
    }

    void replayTypesTheTestAgain() {
        Fixture f;
        QVERIFY(f.settings.set("typingTest.duration.type", "length"));
        QVERIFY(f.settings.set("typingTest.duration.value", 100));
        f.typeAll(100, 120);
        QCOMPARE(f.session.state(), QString("finished"));
        TypingTestReplay *replay = f.session.replay();
        replay->stop(); // Stepped by hand.
        QCOMPARE(replay->length(), 100);
        QCOMPARE(replay->state(), QString("starting"));
        QCOMPARE(replay->delay(), 3000.0);
        replay->step();
        QCOMPARE(replay->state(), QString("running"));
        QCOMPARE(replay->progress(), 0);
        int guard = 0;
        while (replay->state() == "running" && guard++ < 1000)
            replay->step();
        QCOMPARE(replay->state(), QString("finished"));
        QCOMPARE(replay->progress(), 100);
        QVERIFY(replay->speed() > 0);
        QCOMPARE(replay->lines().join(QString()).size(), 100);
        // And round again.
        replay->step();
        QCOMPARE(replay->state(), QString("starting"));
        QCOMPARE(replay->progress(), 0);
        // A new test forgets it.
        f.session.newTest();
        QCOMPARE(replay->length(), 0);
    }

    void replayClockWaitsWhileStarting() {
        Fixture f;
        QVERIFY(f.settings.set("typingTest.duration.type", "length"));
        QVERIFY(f.settings.set("typingTest.duration.value", 100));
        f.typeAll(100, 100);
        TypingTestReplay *replay = f.session.replay();
        replay->stop();
        QCOMPARE(replay->state(), QString("starting"));
        QTest::qWait(30);
        QCOMPARE(replay->time(), 0.0);
        replay->step();
        QCOMPARE(replay->state(), QString("running"));
        // A reset to running with nothing to replay finishes at once.
        replay->clear();
        replay->reset("running");
        replay->step();
        QCOMPARE(replay->state(), QString("finished"));
        QCOMPARE(replay->time(), 0.0);
    }

    void replayShowsHeldKeys() {
        Fixture f;
        f.now += 100;
        f.session.keyPressed(Qt::Key_A, "a", 0, 38);
        f.type(100);
        f.session.keyReleased(Qt::Key_A, 38);
        TypingTestReplay *replay = f.session.replay();
        replay->stop();
        QVERIFY(f.session.events().size() >= 2);
        QVERIFY(std::any_of(f.session.events().begin(), f.session.events().end(),
                            [](const ReplayEvent &e) { return e.kind == ReplayEvent::Kind::KeyDown; }));
    }

    void sourceInfoPreviewsTheSource() {
        Fixture f;
        QVariantMap info = f.session.sourceInfo();
        QCOMPARE(info["wordCount"].toInt(), 1000);
        QVERIFY(info["avgWordLength"].toDouble() > 3);
        QVERIFY(f.settings.set("typingTest.textSource.type", "book"));
        info = f.session.sourceInfo();
        QVERIFY(info["paragraphCount"].toInt() > 10);
        QVERIFY(!info["text"].toString().isEmpty());
        QVERIFY(f.settings.set("typingTest.textSource.type", "pseudowords"));
        QVERIFY(!f.session.sourceInfo()["alphabet"].toString().isEmpty());
    }

    void windowSwitchesToTheTest() {
        QTemporaryDir dir;
        AppContext::Options options;
        options.configDirectory = options.dataDirectory = options.themeDirectory = dir.path();
        options.languageFile = dir.path() + "/language";
        options.seed = 9.0;
        // scripts/compare-keybr sets these to picture the report beside
        // keybr's: a theme to draw it in, the window size, and the file.
        const QString shot = qEnvironmentVariable("OMAKEYBR_REPORT_SHOT");
        if (const QString colors = qEnvironmentVariable("OMAKEYBR_REPORT_THEME"); !colors.isEmpty()) {
            QDir(dir.path()).mkpath("theme");
            QVERIFY(QFile::copy(colors, dir.path() + "/theme/colors.toml"));
        }
        AppContext app(options);
        Settings &settings = app.settings;
        Backend &backend = app.backend;
        TypingTestSession &typingTest = app.typingTest;
        QVERIFY(settings.set("typingTest.duration.type", "length"));
        QVERIFY(settings.set("typingTest.duration.value", 100));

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

        QTest::keyClick(window, Qt::Key_2, Qt::ControlModifier);
        QTRY_VERIFY(item(window->contentItem(), "testScreen")->isVisible());
        QVERIFY(!item(window->contentItem(), "report")->isVisible());

        // Typing reaches the test, not the practice lesson.
        const QString lesson = backend.text();
        QCOMPARE(typingTest.state(), QString("ready"));
        QTest::keyClick(window, QChar(typingTest.nextCodePoint()).toLatin1());
        QCOMPARE(typingTest.state(), QString("running"));
        QCOMPARE(typingTest.length(), 1);
        QVERIFY(!backend.typing());

        // Ctrl+R and Ctrl+N belong to the test here, and to the lesson on the first tab.
        QTest::keyClick(window, Qt::Key_R, Qt::ControlModifier);
        QCOMPARE(typingTest.state(), QString("ready"));
        const QVariantList text = typingTest.lines();
        QTest::keyClick(window, Qt::Key_N, Qt::ControlModifier);
        QVERIFY(typingTest.lines() != text);
        QCOMPARE(backend.text(), lesson);

        for (int i = 0; i < 100; ++i) {
            QTest::keyClick(window, QChar(typingTest.nextCodePoint()).toLatin1());
            // A picture of the report types at keybr's comparison pace.
            QTest::qWait(qEnvironmentVariableIsSet("OMAKEYBR_REPORT_SHOT") ? 60 : 1);
        }
        QCOMPARE(typingTest.state(), QString("finished"));
        QTRY_VERIFY(item(window->contentItem(), "report")->isVisible());
        QVERIFY(!item(window->contentItem(), "testScreen")->isVisible());
        QCOMPARE(typingTest.report()["length"].toInt(), 100);

        // The report draws, and the window shows something.
        QVERIFY(item(window->contentItem(), "chart"));
        for (const char *name : {"speedHistogram", "accuracyHistogram", "timeToTypeHistogram", "replay", "replayText",
                                 "replayKeyboard", "speedBeats", "accuracyBeats", "enterHint", "speedIndicator"})
            QVERIFY2(item(window->contentItem(), name), name);
        QVERIFY(item(window->contentItem(), "progressBar"));
        QVERIFY(!window->grabWindow().isNull());
        if (!shot.isEmpty()) {
            const QStringList size = qEnvironmentVariable("OMAKEYBR_REPORT_SIZE", "1400x1000").split('x');
            window->resize(size.value(0).toInt(), size.value(1).toInt());
            QTest::qWait(3700); // As long as keybr is given before its picture, so the replays are as far along.
            QVERIFY(window->grabWindow().save(shot));
        }

        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(typingTest.state(), QString("ready"));
        QTRY_VERIFY(item(window->contentItem(), "testScreen")->isVisible());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }
};

QTEST_MAIN(TypingTestTests)
#include "typingtest_tests.moc"
