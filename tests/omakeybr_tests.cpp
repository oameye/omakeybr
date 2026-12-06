#include <QDir>
#include <QFile>
#include <QInputMethodEvent>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "appcontext.h"
#include "backend.h"
#include "datatransfer.h"
#include "filepicker.h"
#include "resultstore.h"
#include "settings.h"
#include "settingscatalog.h"
#include "textboard.h"
#include "learning.h"
#include "lesson.h"
#include "phoneticmodel.h"
#include "rng.h"
#include "calendaritem.h"
#include "chartitem.h"
#include "profilemodel.h"
#include "keyboardview.h"
#include "layoutsmodel.h"
#include "textboard.h"
#include "textinput.h"
#include "theme.h"
#include "translator.h"
#include "typingtestsession.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject fixtures() {
    QFile file(QFINDTESTDATA("fixtures/upstream.json"));
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// A lesson of 100 characters with this many mistakes.
Result lessonWithErrors(int errors) {
    Result r;
    r.length = 100;
    r.errors = errors;
    r.time = 10000;
    r.histogram = Histogram({Sample{'a', 100, errors, 400}});
    return r;
}

QSet<CodePoint> codePointsOf(const QString &text) {
    QSet<CodePoint> set;
    for (uint c : text.toUcs4())
        set.insert(c);
    return set;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class OmakeybrTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QQuickStyle::setStyle("Material");
        AppContext::registerQmlTypes();
        QVERIFY2(!fixtures().isEmpty(), "tests/fixtures/upstream.json is missing; run scripts/make-fixtures");
    }

    void rngsMatchUpstream() {
        // Upstream computes these in JavaScript doubles; the port must agree
        // to the last bit, or the same seed gives other lessons.
        const QJsonObject f = fixtures();
        const auto check = [](Rng &&rng, const QJsonArray &expected) {
            for (const QJsonValue &v : expected)
                QCOMPARE(rng(), v.toDouble());
        };
        check(Lcg(0), f["lcg0"].toArray());
        check(Lcg(123456789), f["lcg123456789"].toArray());
        check(XorShift128Plus(0), f["xorshift0"].toArray());
        check(XorShift128Plus(987), f["xorshift987"].toArray());
    }

    void everyLanguageModelLoads() {
        const QStringList models = QDir(":/data/models").entryList();
        QCOMPARE(models.size(), 34);
        for (const QString &name : models) {
            QFile file(":/data/models/" + name);
            QVERIFY(file.open(QIODevice::ReadOnly));
            const auto table = TransitionTable::load(file.readAll());
            QVERIFY2(table.has_value(), qPrintable(name));
            QVERIFY(!table->letters(Language{}).empty());
        }
        QVERIFY(!TransitionTable::load("keybr.co").has_value());
    }

    void lettersMatchUpstream() {
        const auto model = PhoneticModel::load(Language{"en"});
        QVERIFY(model);
        const std::vector<Letter> letters = Letters::frequencyOrder(model->letters());
        const QJsonArray expected = fixtures()["letters"].toArray();
        QCOMPARE(static_cast<qsizetype>(letters.size()), expected.size());
        for (qsizetype i = 0; i < expected.size(); ++i) {
            QCOMPARE(letters[static_cast<size_t>(i)].codePoint, static_cast<CodePoint>(expected[i][0].toInt()));
            QCOMPARE(letters[static_cast<size_t>(i)].f, expected[i][1].toDouble());
        }
        QCOMPARE(letters.front().label, QString("E"));
    }

    void ngram2SumsEachPairOnce() {
        const auto model = PhoneticModel::load(Language{"en"});
        QVERIFY(model);
        const auto pairs = model->table().ngram2();
        QVERIFY(!pairs.empty());
        // One entry per pair, as the cells of Ngram2 are.
        QSet<QPair<CodePoint, CodePoint>> seen;
        QMap<CodePoint, double> bySecond;
        for (const auto &pair : pairs) {
            QVERIFY(pair.frequency > 0);
            QVERIFY(!seen.contains({pair.first, pair.second}));
            seen.insert({pair.first, pair.second});
            bySecond[pair.second] += pair.frequency;
        }
        // Summed over the first letter, a column is the letter's own count.
        for (const auto &[codePoint, f] : model->table().ngram1())
            QCOMPARE(bySecond.value(codePoint), f);
    }

    void pseudoWordsMatchUpstream() {
        const auto model = PhoneticModel::load(Language{"en"});
        const QJsonObject focused = fixtures()["focusedWords"].toObject();
        Lcg rng(focused["seed"].toDouble());
        Filter filter{codePointsOf(focused["letters"].toString()), focused["focused"].toString().toUcs4().first()};
        for (const QJsonValue &word : focused["words"].toArray())
            QCOMPARE(model->nextWord(filter, rng), word.toString());

        const QJsonObject free = fixtures()["freeWords"].toObject();
        Lcg rng2(free["seed"].toDouble());
        for (const QJsonValue &word : free["words"].toArray())
            QCOMPARE(model->nextWord(Filter{}, rng2), word.toString());
    }

    void naturalWordsMatchUpstream() {
        const QJsonObject guided = fixtures()["guided"].toObject();
        QStringList typeable;
        for (const QString &w : loadWordList("en"))
            if (w.length() > 2 && std::all_of(w.begin(), w.end(), [](QChar c) { return c.unicode() >= 0x20 && c.unicode() <= 0x7e; }))
                typeable << w;
        const Dictionary dictionary(typeable);
        const Filter filter{codePointsOf(guided["letters"].toString()), guided["focused"].toString().toUcs4().first()};
        const QStringList found = dictionary.find(filter).mid(0, 1000);
        auto list = std::make_shared<std::vector<QString>>(found.begin(), found.end());
        Lcg rng(guided["seed"].toDouble());
        const WordGenerator words = mangledWords(uniqueWords([&] { return randomSample(*list, rng); }), Language{"en"},
                                                 Letters::punctuators(), 0.3, 0.3, rng);
        QStringList fragment;
        qsizetype length = 0;
        while (length < 150) {
            fragment << words();
            length += fragment.last().length();
        }
        QCOMPARE(fragment.join(' '), guided["text"].toString());
    }

    void guidedLessonUnlocksLettersAtTargetSpeed() {
        auto model = PhoneticModel::load(Language{"en"});
        QSet<CodePoint> ascii;
        for (CodePoint c = 0x20; c <= 0x7e; ++c)
            ascii.insert(c);
        const GuidedLesson lesson(LessonSettings{}, model, loadWordList("en"), ascii);
        KeyStatsMap stats(lesson.letters());

        // A fresh start: the six most frequent letters, the first in focus.
        LessonKeys keys = lesson.update(stats);
        QCOMPARE(static_cast<int>(keys.included().size()), 6);
        QCOMPARE(keys.focused()->letter.label, QString("E"));
        Lcg rng(1);
        const QString text = lesson.generate(keys, rng);
        QVERIFY(text.length() >= 100);
        for (const QString &word : text.split(' '))
            for (uint c : word.toUcs4())
                QVERIFY2(keys.find(c) && keys.find(c)->included, qPrintable(word));

        // Every included letter at twice the target speed unlocks the next.
        std::vector<Sample> samples;
        for (const LessonKey &k : keys.included())
            samples.push_back({k.letter.codePoint, 10, 0, static_cast<int>(speedToTime(175) / 2)});
        Result fast;
        fast.length = 100;
        fast.time = 20000;
        fast.histogram = Histogram(samples);
        stats.append(fast);
        keys = lesson.update(stats);
        QCOMPARE(static_cast<int>(keys.included().size()), 7);
        QCOMPARE(keys.focused()->letter.codePoint, keys.included().back().letter.codePoint);
    }

    void textInputForgivesASlip() {
        TextInput input("abcde fgh", TextInputSettings{});
        input.appendChar(0, 'a', 0);
        // "x" for "b", then "cde": the slip is forgiven once the next three match.
        for (CodePoint c : {U'x', U'c', U'd'})
            QCOMPARE(input.appendChar(0, c, 100), Feedback::Failed);
        QCOMPARE(input.appendChar(0, 'e', 100), Feedback::Recovered);
        QCOMPARE(input.pos(), 5);
        QVERIFY(input.steps()[1].typo);
        QCOMPARE(input.chars()[1].attr, CharAttr::Miss);
    }

    void textInputStopsOnError() {
        TextInput input("ab cd", TextInputSettings{true, false, false});
        input.appendChar(0, 'a', 0);
        QCOMPARE(input.appendChar(0, 'x', 100), Feedback::Failed);
        QCOMPARE(input.pos(), 1);
        QCOMPARE(input.appendChar(0, 'b', 100), Feedback::Recovered);
        QVERIFY(input.steps()[1].typo);
    }

    void spaceSkipsAWord() {
        TextInput input("abc def", TextInputSettings{true, true, true});
        input.appendChar(0, 'a', 0);
        QCOMPARE(input.appendChar(0, ' ', 100), Feedback::Recovered);
        QCOMPARE(input.pos(), 4);
    }

    void statsAndResultFollowUpstream() {
        // Upstream's own example: 100 characters in 40 s is 150 CPM.
        std::vector<Step> steps;
        for (int i = 0; i < 100; ++i)
            steps.push_back({i * 404.04, static_cast<CodePoint>('a' + i % 5), 404.04, i == 50});
        const Stats stats = makeStats(steps);
        QCOMPARE(stats.length, 100);
        QCOMPARE(stats.time, 40000);
        QCOMPARE(stats.errors, 1);
        const Result result = Result::fromStats("en-us", "generated", 0, stats);
        QCOMPARE(result.speed(), 150.0);
        QCOMPARE(result.accuracy(), 0.99);
        QVERIFY(result.validate());
        QCOMPARE(stats.histogram.get('a')->timeToType, 404);
    }

    void autoRepeatIsNotTyped() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        Backend backend(&settings, &store, nullptr, 5.0);
        const auto c = static_cast<char32_t>(backend.nextCodePoint());
        const QString text = QString::fromUcs4(&c, 1);
        QVERIFY(backend.keyPressed(0, text, 0));
        QVERIFY(backend.typing());
        const QList<int> before = backend.chars();
        // The repeat is swallowed, so it is not propagated, but nothing is typed.
        QVERIFY(backend.keyPressed(0, text, 0, 0, true));
        QCOMPARE(backend.chars(), before);
    }

    void codeLessonCharsCarryClassesUntilTyped() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        QVERIFY(settings.set("lesson.type", "code"));
        QVERIFY(settings.set("lesson.code.syntax", "python"));
        ResultStore store(dir.filePath("results.bin"));
        Backend backend(&settings, &store, nullptr, 5.0);
        const auto classOf = [](int packed) { return (packed >> 3) & 7; };
        const QList<int> chars = backend.chars();
        QVERIFY(std::any_of(chars.begin(), chars.end(), [&](int c) { return classOf(c) == int(code::Cls::Keyword); }));
        // The first character is typed, so it is a hit and no longer has a class.
        const auto c = static_cast<char32_t>(backend.nextCodePoint());
        QVERIFY(backend.keyPressed(0, QString::fromUcs4(&c, 1), 0));
        QCOMPARE(classOf(backend.chars().first()), 0);
    }

    void textBoardPaintsAClassInItsColor() {
        TextBoard board;
        board.setFont(QFont(QStringLiteral("DejaVu Sans Mono"), 40));
        board.setProperty("textColor", QColor(Qt::white));
        board.setProperty("keywordColor", QColor(Qt::blue));
        board.setProperty("hitColor", QColor(Qt::gray));
        board.setProperty("caretShape", 4);
        // "I" as a keyword, "I" as plain text, "I" as a hit keyword: a code
        // point << 6 | class << 3 | attribute, with the Normal, Normal, Hit.
        const int keyword = int(code::Cls::Keyword);
        board.setChars({int(U'I') << 6 | keyword << 3, int(U'I') << 6, int(U'I') << 6 | keyword << 3 | 1});
        QImage image(400, 200, QImage::Format_ARGB32);
        image.fill(Qt::black);
        QPainter painter(&image);
        board.paint(&painter);
        painter.end();
        // Count the pixels near a color in a glyph's band, since text is antialiased.
        const auto count = [&](QColor color, int from, int to) {
            int n = 0;
            for (int y = 0; y < image.height(); ++y)
                for (int x = from; x < to; ++x) {
                    const QColor p = image.pixelColor(x, y);
                    n += qAbs(p.red() - color.red()) < 40 && qAbs(p.green() - color.green()) < 40
                         && qAbs(p.blue() - color.blue()) < 40;
                }
            return n;
        };
        const int w = static_cast<int>(QFontMetricsF(board.font()).horizontalAdvance(QLatin1Char('I')));
        QVERIFY(count(Qt::blue, 0, w) > 20);
        QCOMPARE(count(Qt::blue, w, 2 * w), 0);
        QVERIFY(count(Qt::white, w, 2 * w) > 20);
        // Typed characters keep the hit color whatever their class.
        QCOMPARE(count(Qt::blue, 2 * w, 3 * w), 0);
        QVERIFY(count(Qt::gray, 2 * w, 3 * w) > 20);
    }

    void committedTextIsTyped() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        Backend backend(&settings, &store, nullptr, 5.0);
        const auto c = static_cast<char32_t>(backend.nextCodePoint());
        backend.inputText(QString::fromUcs4(&c, 1));
        QVERIFY(backend.typing());
        QCOMPARE(backend.chars().size() > 0, true);
    }

    void backendCountsAFinishedLesson() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        Backend backend(&settings, &store, nullptr, 5.0);
        QVERIFY(backend.error().isEmpty());
        QCOMPARE(backend.includedCount(), 6);
        QSignalSpy stats(&backend, &Backend::statsChanged);
        backend.typeForTest(backend.text(), 150);
        QCOMPARE(stats.count(), 1);
        QCOMPARE(backend.resultCount(), 1);
        QVERIFY(qAbs(backend.lastSpeed() - 400) < 5);
        QCOMPARE(backend.lastAccuracy(), 1.0);
        QVERIFY(!backend.typing());

        // The result is stored, and a new session counts it again.
        store.waitForWrites();
        ResultStore reopened(dir.filePath("results.bin"));
        QCOMPARE(reopened.count(), 1);
        Backend again(&settings, &reopened, nullptr, 6.0);
        QCOMPARE(again.resultCount(), 1);

        // Changing the lesson type rebuilds the lesson.
        QVERIFY(settings.set("lesson.type", "numbers"));
        QVERIFY(!backend.guided());
        QVERIFY(backend.text().contains(QRegularExpression("[0-9]")));
    }

    void streakListReadsLikeUpstream() {
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        const auto text = [](const MutableStreakList &streaks) {
            return streakListText({streaks.streak1(), streaks.streak2(), streaks.streak3()});
        };
        MutableStreakList streaks;
        QCOMPARE(text(streaks), QString("No accuracy streaks."));
        streaks.append(lessonWithErrors(0));
        // No translator here, so Qt shows the source text with %Ln filled in;
        // the catalogs hold the singular.
        QCOMPARE(text(streaks), QString("1 lessons with 100% accuracy."));
        streaks.append(lessonWithErrors(0));
        QCOMPARE(text(streaks), QString("2 lessons with 100% accuracy."));
        // A lesson at 97% ends the perfect streak, which the next level takes over.
        streaks.append(lessonWithErrors(3));
        QCOMPARE(text(streaks), QString("3 lessons with 97% accuracy."));
        streaks.append(lessonWithErrors(4));
        QCOMPARE(text(streaks), QString("4 lessons with 95% accuracy."));
        streaks.append(lessonWithErrors(10));
        QCOMPARE(text(streaks), QString("No accuracy streaks."));
        QLocale::setDefault(QLocale::c());
    }

    void countedIndicatorTextsTakeThePluralForm() {
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/ru.json",
                      R"({"%Ln lessons with %1 accuracy.": {"one": "%Ln урок, точность %1.", "few": "%Ln урока, точность %1.",
                                                             "many": "%Ln уроков, точность %1.", "other": "%Ln урока, точность %1."}})"));
        Translator translator(dir.path() + "/language", dir.path());
        QCoreApplication::installTranslator(&translator);
        MutableStreakList streaks;
        for (int i = 0; i < 21; ++i)
            streaks.append(lessonWithErrors(0));
        const QString text = streakListText({streaks.streak1(), streaks.streak2(), streaks.streak3()});
        QCOMPARE(text, QString("21 урок, точность 100%."));
        QCoreApplication::removeTranslator(&translator);
        QLocale::setDefault(QLocale::c());
    }

    void percentsNeverRoundUpToAll() {
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        QCOMPARE(formatPercents(1.0), QString("100%"));
        QCOMPARE(formatPercents(0.9), QString("90%"));
        QCOMPARE(formatPercents(0.99123456), QString("99.12%"));
        QCOMPARE(formatPercents(0.99999), QString("99.999%"));
        QCOMPARE(formatPercents(0.5, 0), QString("50%"));
        QLocale::setDefault(QLocale::c());
    }

    void keyDetailsTextFollowsUpstream() {
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        QCOMPARE(formatSpeed(175, 0.2, "wpm"), QString("35.0wpm"));
        QCOMPARE(formatSpeed(150, 1.0 / 60, "cps"), QString("2.50cps"));
        QCOMPARE(formatLearningRate(2.5, 0.2, "wpm"), QString("+0.5wpm/lesson"));
        QCOMPARE(formatLearningRate(-5, 0.2, "wpm"), QString("-1.0wpm/lesson"));
        QCOMPARE(formatLearningRate(NAN, 0.2, "wpm"), QString("Uncertain"));
        QCOMPARE(formatLearningRate(std::nullopt, 0.2, "wpm"), QString("Uncertain"));

        QCOMPARE(learningRateDescription(1.0, std::nullopt), QString("This letter is already unlocked."));
        QCOMPARE(learningRateDescription(0.4, std::nullopt),
                 QString("Need more data to compute the remaining lessons to unlock this letter."));
        const LearningRate rate = LearningRate::example(Target{175});
        QVERIFY(rate.remainingLessons() > 0);
        QCOMPARE(learningRateDescription(0.4, rate),
                 QString("Approximately %1 lessons remaining to unlock the next letter (%2 certainty).")
                     .arg(static_cast<int>(std::ceil(rate.remainingLessons())))
                     .arg(formatPercents(rate.certainty())));
        QLocale::setDefault(QLocale::c());
    }

    void backendDescribesCalibratedKeys() {
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        Backend backend(&settings, &store, nullptr, 5.0);
        QCOMPARE(backend.streakText(), QString("No accuracy streaks."));
        for (int i = 0; i < 3; ++i)
            backend.typeForTest(backend.text(), 150);
        QCOMPARE(backend.streakText(), QString("3 lessons with 100% accuracy."));
        bool found = false;
        for (const QVariant &v : backend.lessonKeys()) {
            const QVariantMap key = v.toMap();
            const QVariantMap d = backend.keyDetails(key["codePoint"].toInt(), 0.2, "wpm");
            if (!d["calibrated"].toBool()) {
                QCOMPARE(d["uncalibrated"].toString(), QString("Not calibrated, need more samples."));
                continue;
            }
            found = true;
            const QRegularExpression speed("^\\d+\\.\\dwpm \\(\\d+%\\)$");
            QVERIFY2(speed.match(d["lastSpeed"].toString()).hasMatch(), qPrintable(d["lastSpeed"].toString()));
            QVERIFY2(speed.match(d["topSpeed"].toString()).hasMatch(), qPrintable(d["topSpeed"].toString()));
            QVERIFY(d["learningRate"].toString() == "Uncertain" || d["learningRate"].toString().endsWith("wpm/lesson"));
            QVERIFY(!d["description"].toString().isEmpty());
        }
        QVERIFY(found);
        QLocale::setDefault(QLocale::c());
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeFollowsTheTextSize() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(QDir(dir.path()).mkpath("config"));
        Theme fallback(dir.path());
        QCOMPARE(fallback.textSize(), 12);
        // The theme's size, unless the user's own shell.toml sets one.
        QVERIFY(write(dir.path() + "/theme/shell.toml", "[bar]\nbase-size = 30\n[font]\nbase-size = 14 # theme\n"));
        Theme themed(dir.path());
        QCOMPARE(themed.textSize(), 14);
        QVERIFY(write(dir.path() + "/config/shell.toml", "[font]\nbase-size = 16\n"));
        QTRY_COMPARE(themed.textSize(), 16);
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            // A catalog left out of resources.qrc is never loaded.
            if (!QFile::exists(":/i18n/" + file.fileName()))
                problems << code + ": not compiled in by resources.qrc";
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        AppContext::Options options;
        options.configDirectory = options.dataDirectory = options.themeDirectory = dir.path();
        options.languageFile = dir.path() + "/language";
        options.seed = 9.0;
        AppContext app(options);
        Backend &backend = app.backend;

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

        // Typing the lesson's text through the window finishes the lesson.
        QVERIFY(item(window->contentItem(), "board"));
        QVERIFY(item(window->contentItem(), "keyStrip"));
        QCOMPARE(backend.resultCount(), 0);
        const QString text = backend.text();
        QTest::keyClick(window, text.at(0).toLatin1());
        QVERIFY(backend.typing());
        QTest::keyClick(window, Qt::Key_R, Qt::ControlModifier);
        QVERIFY(!backend.typing());
        // A character an input method composes (a dead key and a letter)
        // reaches the lesson through the focused typing surface.
        QCOMPARE(window->activeFocusItem() ? window->activeFocusItem()->objectName() : QString(), QString("typingSurface"));
        {
            QInputMethodEvent commit;
            commit.setCommitString(text.left(1));
            QCoreApplication::sendEvent(window->activeFocusItem(), &commit);
        }
        QVERIFY(backend.typing());
        QTest::keyClick(window, Qt::Key_R, Qt::ControlModifier);
        QVERIFY(!backend.typing());
        for (QChar c : text) {
            QTest::keyClick(window, c.toLatin1());
            QTest::qWait(1);
        }
        QVERIFY(backend.text() != text);

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, Qt::Key_F1);
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        // Help and Layouts open on Ctrl+5 and Ctrl+6 and keep the other pages' indexes.
        QCOMPARE(window->property("currentView").toInt(), 0);
        QTest::keyClick(window, Qt::Key_5, Qt::ControlModifier);
        QCOMPARE(window->property("currentView").toInt(), 4);
        QVERIFY(item(window->contentItem(), "helpPage"));
        QTest::keyClick(window, Qt::Key_6, Qt::ControlModifier);
        QCOMPARE(window->property("currentView").toInt(), 5);
        auto *alphabet = item(window->contentItem(), "layouts.alphabet");
        QVERIFY(alphabet);
        QCOMPARE(alphabet->property("text").toString(), QString("ABCDEFGHIJKLMNOPQRSTUVWXYZ"));
        QTest::keyClick(window, Qt::Key_4, Qt::ControlModifier);
        QCOMPARE(window->property("currentView").toInt(), 3);

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }

    void layoutStatsFollowTheKeyboard() {
        // QWERTY keeps 30% of English on its home row and Dvorak 68%; the
        // hand and finger shares are those of keyboard stats.ts.
        LayoutsModel model;
        const QVariantMap qwerty = model.stats("en-us", "en");
        const QVariantMap dvorak = model.stats("en-dvorak", "en");
        QVERIFY(!qwerty.isEmpty() && !dvorak.isEmpty());
        QVERIFY(qwerty.value("homeRow").toDouble() < 0.35);
        QVERIFY(dvorak.value("homeRow").toDouble() > 0.6);
        QVERIFY(dvorak.value("sameHand").toDouble() < qwerty.value("sameHand").toDouble());
        QCOMPARE(model.layouts("en").first().toMap().value("id").toString(), QString("en-us"));
        QVERIFY(model.stats("nope", "en").isEmpty());
    }
};

QTEST_MAIN(OmakeybrTests)
#include "omakeybr_tests.moc"
