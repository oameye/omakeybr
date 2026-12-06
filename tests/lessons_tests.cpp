#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

#include "code.h"
#include "content.h"
#include "filtertext.h"
#include "lessons.h"
#include "typingtest.h"

namespace {

QJsonObject fixtures() {
    QFile file(QFINDTESTDATA("fixtures/lessons.json"));
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The keyboard of the fixtures: printable ASCII, and any extra characters.
QSet<CodePoint> keyboard(const QString &extra = {}) {
    QSet<CodePoint> set;
    for (CodePoint c = 0x20; c <= 0x7e; ++c)
        set.insert(c);
    for (uint c : extra.toUcs4())
        set.insert(c);
    return set;
}

LessonSettings settingsFrom(const QJsonObject &o) {
    LessonSettings s;
    auto number = [&](const char *key, auto &field) {
        if (o.contains(key))
            field = static_cast<std::remove_reference_t<decltype(field)>>(o[key].toDouble());
    };
    auto flag = [&](const char *key, bool &field) {
        if (o.contains(key))
            field = o[key].toBool();
    };
    auto text = [&](const char *key, QString &field) {
        if (o.contains(key))
            field = o[key].toString();
    };
    number("length", s.length);
    number("capitals", s.capitals);
    number("punctuators", s.punctuators);
    number("repeatWords", s.repeatWords);
    number("wordListSize", s.wordListSize);
    flag("longWordsOnly", s.longWordsOnly);
    text("book", s.book);
    number("paragraphIndex", s.paragraphIndex);
    flag("booksLettersOnly", s.booksLettersOnly);
    flag("booksLowercase", s.booksLowercase);
    text("customContent", s.customContent);
    flag("customLettersOnly", s.customLettersOnly);
    flag("customLowercase", s.customLowercase);
    flag("randomize", s.randomize);
    flag("benford", s.benford);
    text("codeSyntax", s.codeSyntax);
    if (o.contains("codeFlags")) {
        s.codeFlags.clear();
        for (const QJsonValue &v : o["codeFlags"].toArray())
            s.codeFlags << v.toString();
    }
    return s;
}

QStringList strings(const QJsonValue &value) {
    QStringList list;
    for (const QJsonValue &v : value.toArray())
        list << v.toString();
    return list;
}

std::shared_ptr<PhoneticModel> model(const QString &language) {
    return PhoneticModel::load(Language{language});
}

// What the lesson generates `texts` times in a row, which compares equal to
// upstream's when the settings, the seed and the keyboard are the same.
QStringList generated(const Lesson &lesson, double seed, int count) {
    Lcg rng(seed);
    QStringList texts;
    for (int i = 0; i < count; ++i)
        texts << lesson.generate(LessonKeys(), rng);
    return texts;
}

QStringList take(TextGenerator &generator, int count) {
    QStringList words;
    for (int i = 0; i < count; ++i)
        words << generator.nextWord();
    return words;
}

} // namespace

class LessonsTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY2(!fixtures().isEmpty(), "run scripts/make-fixtures"); }

    void filterTextMatchesUpstream() {
        for (const QJsonValue &v : fixtures()["filterText"].toArray()) {
            const QJsonObject c = v.toObject();
            QCOMPARE(filterText(c["input"].toString(), keyboard(c["extra"].toString())), c["output"].toString());
        }
    }

    void wordListLessonMatchesUpstream() {
        for (const QJsonValue &v : fixtures()["wordlist"].toArray()) {
            const QJsonObject c = v.toObject();
            const WordListLesson lesson(settingsFrom(c["settings"].toObject()), model(c["language"].toString()),
                                        loadWordList(c["language"].toString()), keyboard());
            QCOMPARE(generated(lesson, c["seed"].toDouble(), 3), strings(c["texts"]));
        }
    }

    void booksLessonMatchesUpstream() {
        for (const QJsonValue &v : fixtures()["books"].toArray()) {
            const QJsonObject c = v.toObject();
            LessonSettings settings = settingsFrom(c["settings"].toObject());
            const Book *book = findBook(c["book"].toString());
            QVERIFY(book);
            const auto content = loadBookContent(*book);
            QVERIFY(content);
            const BooksLesson lesson(settings, model(book->languageId), *book, *content, keyboard(c["extra"].toString()));
            // The books lesson reads on from where it stopped, so the texts differ.
            QCOMPARE(generated(lesson, 0, 4), strings(c["texts"]));
        }
    }

    void customTextLessonMatchesUpstream() {
        for (const QJsonValue &v : fixtures()["customtext"].toArray()) {
            const QJsonObject c = v.toObject();
            const CustomTextLesson lesson(settingsFrom(c["settings"].toObject()), model("en"), keyboard(c["extra"].toString()));
            QCOMPARE(generated(lesson, c["seed"].toDouble(), 3), strings(c["texts"]));
        }
    }

    void numbersLessonMatchesUpstream() {
        for (const QJsonValue &v : fixtures()["numbers"].toArray()) {
            const QJsonObject c = v.toObject();
            LessonSettings settings;
            settings.benford = c["benford"].toBool();
            const NumbersLesson lesson(settings, model("en"), keyboard());
            QCOMPARE(generated(lesson, c["seed"].toDouble(), 4), strings(c["texts"]));
        }
    }

    void codeLessonMatchesUpstream() {
        const QJsonArray cases = fixtures()["code"].toArray();
        QCOMPARE(static_cast<int>(cases.size()), static_cast<int>(code::allSyntaxes().size()) * 3);
        for (const QJsonValue &v : cases) {
            const QJsonObject c = v.toObject();
            LessonSettings settings;
            settings.codeSyntax = c["syntax"].toString();
            settings.codeFlags = strings(c["flags"]);
            const CodeLesson lesson(settings, model("en"), keyboard());
            QCOMPARE(generated(lesson, c["seed"].toDouble(), 2), strings(c["texts"]));
        }
    }

    void codeSyntaxesHaveTheirFlags() {
        QCOMPARE(code::allFlags().size(), 6);
        QVERIFY(code::findSyntax("python")->flags.contains("defs"));
        QVERIFY(!code::findSyntax("regex")->flags.contains("defs"));
        QVERIFY(!code::findSyntax("nope"));
    }

    void commonWordsGeneratorMatchesUpstream() {
        const QJsonObject c = fixtures()["commonWords"].toObject();
        CommonWordsGenerator generator(c["wordListSize"].toInt(), loadWordList("en"), Lcg(c["seed"].toDouble()));
        QCOMPARE(take(generator, 10), strings(c["first"]));
        const GeneratorMark mark = generator.mark();
        QCOMPARE(take(generator, 5), strings(c["next"]));
        generator.reset(mark);
        QCOMPARE(take(generator, 5), strings(c["again"]));
    }

    void pseudoWordsGeneratorMatchesUpstream() {
        const QJsonObject c = fixtures()["pseudoWords"].toObject();
        PseudoWordsGenerator generator(model("en"), Lcg(c["seed"].toDouble()));
        QCOMPARE(take(generator, 30), strings(c["words"]));
        QCOMPARE(generateExample(generator, 12), c["example"].toString());
        QCOMPARE(take(generator, 3), strings(c["after"]));
    }

    void bookParagraphsGeneratorMatchesUpstream() {
        const QJsonObject c = fixtures()["bookWords"].toObject();
        const auto content = loadBookContent(*findBook(c["book"].toString()));
        QVERIFY(content);
        BookParagraphsGenerator generator(c["paragraphIndex"].toInt(), *content);
        QCOMPARE(take(generator, 40), strings(c["first"]));
        const GeneratorMark mark = generator.mark();
        QCOMPARE(mark.paragraphIndex, c["mark"].toObject()["paragraphIndex"].toInt());
        QCOMPARE(mark.wordIndex, c["mark"].toObject()["wordIndex"].toInt());
        QCOMPARE(take(generator, 3), strings(c["next"]));
        generator.reset(mark);
        QCOMPARE(take(generator, 3), strings(c["again"]));
    }

    void bookGeneratorWrapsAroundAndSurvivesALateParagraph() {
        const auto content = loadBookContent(defaultBook());
        QVERIFY(content);
        BookParagraphsGenerator last(100000, *content);
        QVERIFY(!last.nextWord().isEmpty());
        // The last paragraph ends, and the book starts over with its first words.
        BookParagraphsGenerator first(0, *content);
        const QString firstWord = first.nextWord();
        const int paragraphs = static_cast<int>(flattenContent(*content).size());
        BookParagraphsGenerator end(paragraphs - 1, *content);
        QString word;
        do {
            word = end.nextWord();
        } while (end.mark().paragraphIndex != 0);
        QCOMPARE(word, firstWord);
    }

    void typingTestLinesMatchUpstream() {
        const QJsonObject c = fixtures()["lines"].toObject();
        CommonWordsGenerator generator(1000, loadWordList("en"), Lcg(c["seed"].toDouble()));
        QStringList lines;
        for (int i = 0; i < 5; ++i)
            lines << generateLine(generator, c["numCols"].toInt());
        QCOMPARE(lines, strings(c["lines"]));
    }

    void randomSamplesMatchUpstream() {
        const QJsonObject c = fixtures()["randomSamples"].toObject();
        std::vector<int> list;
        for (const QJsonValue &v : c["list"].toArray())
            list.push_back(v.toInt());
        Lcg rng(c["seed"].toDouble());
        const std::vector<int> sample = randomSamples(list, static_cast<size_t>(c["size"].toInt()), rng);
        QJsonArray got;
        for (int v : sample)
            got.append(v);
        QCOMPARE(got, c["sample"].toArray());
        QCOMPARE(rng(), c["next"].toDouble());
    }

    void quotesMatchUpstream() {
        const QJsonObject c = fixtures()["quotes"].toObject();
        QCOMPARE(static_cast<int>(allQuotes().size()), c["count"].toInt());
        Lcg rng(c["seed"].toDouble());
        QStringList texts;
        for (int i = 0; i < 4; ++i)
            texts << nextQuote(rng);
        QCOMPARE(texts, strings(c["texts"]));
    }

    void quotesGeneratorReadsQuotesWordByWord() {
        QuotesGenerator generator(Lcg(5));
        const GeneratorMark start = generator.mark();
        const QStringList words = take(generator, 40);
        generator.reset(start);
        QCOMPARE(take(generator, 40), words);
        QVERIFY(words.first().size() > 0);
    }

    void lessonTypesHaveUpstreamIds() {
        QStringList ids;
        for (LessonType type : allLessonTypes())
            ids << lessonTypeId(type);
        QCOMPARE(ids, QStringList({"guided", "wordlist", "books", "custom", "code", "numbers"}));
        QCOMPARE(lessonTypeFromId("books"), LessonType::Books);
        QCOMPARE(lessonTypeFromId("nope"), LessonType::Guided);
        QCOMPARE(textTypeOf(LessonType::Guided), QString("generated"));
        QCOMPARE(textTypeOf(LessonType::Custom), QString("natural"));
        QCOMPARE(textTypeOf(LessonType::Code), QString("code"));
        QCOMPARE(textTypeOf(LessonType::Numbers), QString("numbers"));
    }

    void factoryBuildsEveryLessonType() {
        for (LessonType type : allLessonTypes()) {
            LessonSettings settings;
            settings.type = type;
            const auto lesson = makeLesson(settings, model("en"), loadWordList("en"), keyboard());
            QVERIFY2(lesson, qPrintable(lessonTypeId(type)));
            QCOMPARE(lesson->textType(), textTypeOf(type));
            KeyStatsMap stats(lesson->letters());
            const LessonKeys keys = lesson->update(stats);
            QVERIFY(!keys.included().empty());
            Lcg rng(1);
            QVERIFY2(lesson->generate(keys, rng).length() >= 50, qPrintable(lessonTypeId(type)));
        }
    }

    void codeLessonCarriesClasses() {
        LessonSettings settings;
        settings.type = LessonType::Code;
        settings.codeSyntax = "python";
        settings.codeFlags = code::allFlags();
        const auto lesson = makeLesson(settings, model("en"), loadWordList("en"), keyboard());
        QVERIFY(lesson);
        Lcg rng(1);
        const code::StyledText styled = lesson->generateStyled(LessonKeys(), rng);
        QCOMPARE(static_cast<qsizetype>(styled.classes.size()), styled.text.toUcs4().size());
        QVERIFY(std::count(styled.classes.begin(), styled.classes.end(), code::Cls::Keyword) > 0);
        QVERIFY(std::count(styled.classes.begin(), styled.classes.end(), code::Cls::String) > 0);
        // The class changes nothing about the text, which is seeded.
        Lcg again(1);
        QCOMPARE(lesson->generate(LessonKeys(), again), styled.text);
        // A keyword is one run: "def" in a snippet with a def keyword.
        const qsizetype at = styled.text.indexOf("def ");
        if (at >= 0)
            for (qsizetype i = 0; i < 3; ++i)
                QCOMPARE(styled.classes[static_cast<size_t>(at + i)], code::Cls::Keyword);
    }

    void otherLessonsHaveNoClasses() {
        for (LessonType type : allLessonTypes()) {
            if (type == LessonType::Code)
                continue;
            LessonSettings settings;
            settings.type = type;
            const auto lesson = makeLesson(settings, model("en"), loadWordList("en"), keyboard());
            QVERIFY2(lesson, qPrintable(lessonTypeId(type)));
            KeyStatsMap stats(lesson->letters());
            Lcg rng(1);
            const code::StyledText styled = lesson->generateStyled(lesson->update(stats), rng);
            QVERIFY2(!styled.text.isEmpty(), qPrintable(lessonTypeId(type)));
            QVERIFY2(styled.classes.empty(), qPrintable(lessonTypeId(type)));
        }
    }

    void nonGuidedLessonsIncludeEveryLetter() {
        LessonSettings settings;
        const NumbersLesson numbers(settings, model("en"), keyboard());
        QCOMPARE(static_cast<int>(numbers.letters().size()), 10);
        const LessonKeys keys = numbers.update(KeyStatsMap(numbers.letters()));
        QCOMPARE(keys.included().size(), keys.keys().size());
        QVERIFY(!keys.focused());
        const CodeLesson code(settings, model("en"), keyboard());
        QCOMPARE(static_cast<int>(code.letters().size()), 32);
    }

    void typingTestDurations() {
        TypingTestSettings settings;
        QCOMPARE(toDuration(settings).value, 15000.0);
        settings.durationType = DurationType::Length;
        QCOMPARE(toDuration(settings).type, DurationType::Time); // No value set: the default.
        settings.durationValue = 500;
        QCOMPARE(toDuration(settings).type, DurationType::Length);
        QCOMPARE(static_cast<int>(namedDurations().size()), 6);

        const std::vector<Step> steps = {{1000, 'a', 0, false}, {1500, 'b', 500, false}, {2000, 'c', 500, false}};
        const ProgressUpdate time = computeProgress({DurationType::Time, 2000}, steps);
        QCOMPARE(time.progress.time, 1000.0);
        QCOMPARE(time.progress.speed, 180.0);
        QCOMPARE(time.progress.progress, 0.5);
        QVERIFY(!time.completed);
        const ProgressUpdate length = computeProgress({DurationType::Length, 3}, steps);
        QVERIFY(length.completed);
        QVERIFY(!computeProgress({DurationType::Length, 3}, {}).completed);
    }

    void textGeneratorFactoryBuildsEverySource() {
        for (TextSourceType type : {TextSourceType::CommonWords, TextSourceType::PseudoWords, TextSourceType::Book,
                                    TextSourceType::Quotes}) {
            TypingTestSettings settings;
            settings.type = type;
            const auto generator = makeTextGenerator(settings, 1);
            QVERIFY(generator);
            QVERIFY(generateLine(*generator, 60).length() > 10);
        }
    }
};

QTEST_MAIN(LessonsTests)
#include "lessons_tests.moc"
