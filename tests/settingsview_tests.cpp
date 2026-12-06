#include <QDir>
#include <QFontDatabase>
#include <QTextLayout>
#include <QGlyphRun>
#include <QFontMetricsF>
#include <QSignalSpy>
#include <QFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

#include "appcontext.h"

#include <functional>

#include "backend.h"
#include "code.h"
#include "content.h"
#include "chartitem.h"
#include "datatransfer.h"
#include "filepicker.h"
#include "keyboardview.h"
#include "phoneticmodel.h"
#include "resultstore.h"
#include "settings.h"
#include "settingscatalog.h"
#include "textboard.h"
#include "textfont.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

// The window's item with this objectName, looking through what a Repeater,
// Loader or Flickable makes, which findChild never finds.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// Answers at once with the file the test names, as a portal would after
// the user chose it.
class FakePicker : public FilePicker {
public:
    QUrl chosen;
    bool fail = false;
    int opened = 0;
    int saved = 0;
    QString suggested;

    void openResults() override {
        ++opened;
        if (fail)
            emit failed(QStringLiteral("no portal"));
        else
            emit openSelected(chosen);
    }
    void saveResults(const QString &suggestedName) override {
        ++saved;
        suggested = suggestedName;
        if (fail)
            emit failed(QStringLiteral("no portal"));
        else
            emit saveSelected(chosen);
    }
    // Layout files are the designer's; designer_tests.cpp covers them.
    void openLayout() override {}
    void saveLayout(const QString &) override {}
};

QVariantMap entryWith(const QVariantList &list, const QString &id) {
    for (const QVariant &v : list)
        if (v.toMap().value("id") == id)
            return v.toMap();
    return {};
}

QStringList idsOf(const QVariantList &list) {
    QStringList ids;
    for (const QVariant &v : list)
        ids << v.toMap().value("id").toString();
    return ids;
}

// Everything the real window needs, over files in a temp directory.
struct App {
    // Runs before the store reads its file, for a test that starts from a damaged one.
    static QString prepared(const QString &dir, const std::function<void(const QString &)> &prepare) {
        if (prepare)
            prepare(dir);
        return dir + "/results.bin";
    }

    QTemporaryDir dir;
    FakePicker picker;
    AppContext app;
    Settings &settings = app.settings;
    ResultStore &store = app.store;
    Backend &backend = app.backend;
    SettingsCatalog &catalog = app.catalog;
    DataTransfer &transfer = app.transfer;
    QQmlApplicationEngine engine;
    QStringList warnings;
    QQuickWindow *window = nullptr;

    static AppContext::Options options(const QString &dir, FilePicker *picker) {
        AppContext::Options options;
        options.configDirectory = options.dataDirectory = options.themeDirectory = dir;
        options.languageFile = dir + "/language";
        options.seed = 9.0;
        options.picker = picker;
        return options;
    }

    explicit App(const std::function<void(const QString &)> &prepare = {})
        : app((prepared(dir.path(), prepare), options(dir.path(), &picker))) {
        QObject::connect(&engine, &QQmlEngine::warnings, [this](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        app.expose(engine);
        engine.load(QUrl("qrc:/Main.qml"));
        if (!engine.rootObjects().isEmpty())
            window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    }

    // A tall window shows the whole page, so every control can be clicked
    // without scrolling to it.
    bool show() {
        if (!window)
            return false;
        window->resize(1100, 6000);
        window->show();
        window->requestActivate();
        return QTest::qWaitForWindowActive(window);
    }
    // Ctrl+4, then a moment for the page to be laid out: positions are only
    // right once the layouts have polished.
    bool openSettings() {
        QTest::keyClick(window, Qt::Key_4, Qt::ControlModifier);
        QTest::qWait(300);
        return window->property("currentView").toInt() == 3;
    }
    QQuickItem *find(const QString &name) const { return item(window->contentItem(), name); }
    void click(const QString &name) {
        QQuickItem *target = find(name);
        QVERIFY2(target, qPrintable("no item " + name));
        const QPoint at = target->mapToScene(QPointF(target->width() / 2, target->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, {}, at);
    }
    // What a ComboBox says when the user picks entry `index`.
    void pick(const QString &name, int index) {
        QQuickItem *combo = find(name);
        QVERIFY2(combo, qPrintable("no item " + name));
        QVERIFY(QMetaObject::invokeMethod(combo, "activated", Q_ARG(int, index)));
    }
};

} // namespace

class SettingsViewTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QQuickStyle::setStyle("Material");
        AppContext::registerQmlTypes();
    }

    void catalogListsTheOptions() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        SettingsCatalog catalog(&settings);

        QCOMPARE(catalog.languages().size(), static_cast<qsizetype>(Language::all().size()));
        QVERIFY(idsOf(catalog.languages()).contains("de"));
        QVERIFY(entryWith(catalog.languages(), "en").value("name").toString().startsWith("English"));
        QCOMPARE(catalog.languageId(), QString("en"));
        QCOMPARE(catalog.layoutId(), QString("en-us"));
        QCOMPARE(entryWith(catalog.layouts(), "en-us").value("name").toString(), QString("United States"));
        QVERIFY(idsOf(catalog.layouts()).contains("en-dvorak"));
        QCOMPARE(entryWith(catalog.geometries(), "ansi101").value("name").toString(), QString("ANSI 101"));
        QVERIFY(idsOf(catalog.zones()).contains("standard"));

        QCOMPARE(idsOf(catalog.lessonTypes()), (QStringList{"guided", "wordlist", "books", "custom", "code", "numbers"}));
        QCOMPARE(idsOf(catalog.speedUnits()), (QStringList{"wpm", "wps", "cpm", "cps"}));
        QCOMPARE(idsOf(catalog.soundThemes()).size(), 5);
        QCOMPARE(idsOf(catalog.playSoundsModes()).size(), 4);
        QCOMPARE(idsOf(catalog.caretShapes()).size(), 4);
        QCOMPARE(idsOf(catalog.whitespaceStyles()), (QStringList{"space", "bar", "bullet"}));
        QCOMPARE(catalog.books().size(), static_cast<qsizetype>(allBooks().size()));
        QCOMPARE(catalog.syntaxes().size(), static_cast<qsizetype>(code::allSyntaxes().size()));
        QCOMPARE(catalog.customExamples().size(), 3);
        // Every id a list offers is one the setting takes.
        const QList<QPair<QString, QVariantList>> lists = {
            {"lesson.type", catalog.lessonTypes()},
            {"textDisplay.caretShapeStyle", catalog.caretShapes()},
            {"textDisplay.caretMovementStyle", catalog.caretMovements()},
            {"textDisplay.whitespaceStyle", catalog.whitespaceStyles()},
            {"textInput.playSounds", catalog.playSoundsModes()},
            {"textInput.soundTheme", catalog.soundThemes()},
            {"ui.speedUnit", catalog.speedUnits()},
        };
        for (const auto &[key, list] : lists) {
            QStringList ids = idsOf(list);
            QStringList choices = settings.choices(key);
            ids.sort();
            choices.sort();
            QCOMPARE(ids, choices);
        }
    }

    void lessonPreviewUsesTheStoredResults() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        SettingsCatalog catalog(&settings, nullptr, &store);
        QSignalSpy spy(&catalog, &SettingsCatalog::previewChanged);
        const QVariantList empty = catalog.previewKeys();
        QVERIFY(!empty.isEmpty());
        // Without results nothing has a confidence yet.
        QCOMPARE(empty.first().toMap()["confidence"].toDouble(), -1.0);

        Result r;
        r.layout = catalog.layoutId();
        r.length = 100;
        std::vector<Sample> samples;
        for (const QVariant &k : empty) {
            Sample sample;
            sample.codePoint = static_cast<CodePoint>(k.toMap()["codePoint"].toInt());
            sample.hitCount = 10;
            sample.timeToType = 150;
            samples.push_back(sample);
        }
        r.histogram = Histogram(samples);
        r.time = 150 * 10 * static_cast<int>(samples.size());
        for (int i = 0; i < 3; ++i) {
            r.timeStamp = 1.7e12 + i * 60000;
            QVERIFY(store.append(r));
        }
        QCOMPARE(spy.count(), 3); // Each stored result rebuilds the preview.
        const QVariantMap first = catalog.previewKeys().first().toMap();
        QVERIFY(first["confidence"].toDouble() > 0);

        // Results of another layout family leave the preview alone.
        const QVariantList before = catalog.previewKeys();
        r.layout = "ru-ru";
        r.timeStamp += 60000;
        QVERIFY(store.append(r));
        QCOMPARE(catalog.previewKeys(), before);
        store.waitForWrites();
    }

    void lessonPreviewFollowsTheSettings() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        SettingsCatalog catalog(&settings);
        QSignalSpy spy(&catalog, &SettingsCatalog::previewChanged);

        // Guided: the first letters in lesson, one focused, and a text.
        const QString guided = catalog.previewText();
        QVERIFY(guided.size() > 20);
        QVERIFY(!catalog.previewKeys().isEmpty());
        QVERIFY(!catalog.previewFocus().isEmpty());
        QCOMPARE(catalog.previewText(), guided); // A fixed seed.

        // A lesson setting changes the text, and says so.
        QVERIFY(settings.set("lesson.guided.naturalWords", false));
        QVERIFY(spy.count() >= 1);
        QVERIFY(catalog.previewText() != guided);
        QVERIFY(settings.set("lesson.guided.naturalWords", true));
        QCOMPARE(catalog.previewText(), guided);
        const QString before = catalog.previewText();
        QVERIFY(settings.set("lesson.length", 1.0));
        QVERIFY(catalog.previewText().size() > before.size());
        QVERIFY(settings.set("lesson.length", 0.0));
        QVERIFY(settings.set("lesson.capitals", 1.0));
        QVERIFY(catalog.previewText() != before);
        QVERIFY(settings.set("lesson.capitals", 0.0));

        // Another lesson type, another text and key set.
        QVERIFY(settings.set("lesson.type", "numbers"));
        QVERIFY(catalog.previewText() != guided);
        QVERIFY(catalog.previewText().at(0).isDigit());
        QVERIFY(settings.set("lesson.type", "wordlist"));
        QVERIFY(catalog.wordListStats().value("count").toInt() > 100);
        QVERIFY(catalog.wordListText().contains(", "));
        QVERIFY(settings.set("lesson.wordList.wordListSize", 50));
        QCOMPARE(catalog.wordListStats().value("count").toInt(), 50);

        // The custom text's statistics.
        QVERIFY(settings.set("lesson.customText.content", "The cat and the hat."));
        const QVariantMap stats = catalog.customStats();
        QCOMPARE(stats.value("count").toInt(), 5);
        QCOMPARE(stats.value("unique").toInt(), 4);
        QCOMPARE(stats.value("average").toDouble(), 3.0 + 0.0);
    }

    void catalogKnowsBooksAndCode() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        SettingsCatalog catalog(&settings);
        QSignalSpy lessonSpy(&catalog, &SettingsCatalog::lessonChanged);

        QVERIFY(catalog.paragraphCount() > 100);
        // keybr's BookPreview of the default book shows these counts.
        const QVariantMap info = catalog.bookInfo();
        QCOMPARE(info["title"].toString(), QString::fromUtf8("Alice\u2019s Adventures in Wonderland"));
        QCOMPARE(info["chapters"].toInt(), 12);
        QCOMPARE(info["paragraphs"].toInt(), 788);
        QCOMPARE(info["words"].toInt(), 26478);
        QCOMPARE(info["unique"].toInt(), 2596);
        QCOMPARE(info["characters"].toInt(), 114741);
        QCOMPARE(QString::number(info["average"].toDouble(), 'f', 2), QString("4.06"));
        // The chosen paragraph and two after it, at the start of the book.
        QVariantList items = catalog.paragraphItems();
        QCOMPARE(items.size(), 3);
        QVERIFY(items[0].toMap()["current"].toBool());
        QVERIFY(settings.set("lesson.books.paragraphIndex", 3));
        QCOMPARE(lessonSpy.count(), 1);
        // Two on either side.
        items = catalog.paragraphItems();
        QCOMPARE(items.size(), 5);
        QCOMPARE(items[2].toMap()["index"].toInt(), 3);
        QVERIFY(items[2].toMap()["current"].toBool());
        // A book starts at its first paragraph.
        catalog.setBook("en-jekyll-hyde");
        QCOMPARE(settings.text("lesson.books.book"), QString("en-jekyll-hyde"));
        QCOMPARE(settings.number("lesson.books.paragraphIndex"), 0.0);
        catalog.setBook("no-such-book");
        QCOMPARE(settings.text("lesson.books.book"), QString("en-jekyll-hyde"));

        // Only the flags of the syntax's grammar are offered.
        QVERIFY(settings.set("lesson.code.syntax", "python"));
        const QStringList flags = catalog.syntaxFlags();
        QVERIFY(!flags.isEmpty());
        for (const QString &flag : flags)
            QVERIFY(code::allFlags().contains(flag));
        QVERIFY(settings.set("lesson.code.syntax", "regex"));
        QVERIFY(catalog.syntaxFlags().size() < code::allFlags().size());
    }

    void catalogNamesLayoutsFromRegions() {
        QCOMPARE(SettingsCatalog::layoutName("{US}"), QString("United States"));
        QCOMPARE(SettingsCatalog::layoutName("{UK}"), QString("United Kingdom"));
        QCOMPARE(SettingsCatalog::layoutName("{BR} (ABNT2)"), QString("Brazil (ABNT2)"));
        QCOMPARE(SettingsCatalog::layoutName("Dvorak"), QString("Dvorak"));
        QVERIFY(SettingsCatalog::layoutName("{IL} (ארקן)").startsWith("Israel ("));
        QVERIFY(!SettingsCatalog::layoutName("{DE}").contains('{'));
        // Every layout gets a name without braces.
        for (const Layout &layout : Layout::all())
            QVERIFY2(!SettingsCatalog::layoutName(layout.name).contains('{'), qPrintable(layout.id));

        QVERIFY(SettingsCatalog::languageName("de").startsWith("German"));
        QCOMPARE(SettingsCatalog::languageName("en-GB"), QString("English (United Kingdom)"));
        QCOMPARE(SettingsCatalog::languageName("zz"), QString("zz"));
        for (const Language &language : Language::all())
            QVERIFY2(SettingsCatalog::languageName(language.id) != language.id, qPrintable(language.id));
    }

    void catalogKeepsKeyboardCombinationsValid() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        SettingsCatalog catalog(&settings);
        QSignalSpy keyboardSpy(&catalog, &SettingsCatalog::keyboardChanged);

        // A language brings a layout of its own, with a geometry and zones that fit it.
        catalog.setLanguage("de");
        QVERIFY(keyboardSpy.count() > 0);
        QCOMPARE(settings.text("keyboard.language"), QString("de"));
        QCOMPARE(settings.text("keyboard.layout"), QString("de-de"));
        QCOMPARE(catalog.layoutId(), QString("de-de"));
        QVERIFY(idsOf(catalog.geometries()).contains(settings.text("keyboard.geometry")));
        QCOMPARE(settings.text("keyboard.geometry"), catalog.geometryId());
        QCOMPARE(settings.text("keyboard.zones"), catalog.zonesId());
        QCOMPARE(entryWith(catalog.layouts(), "de-de").value("name").toString(), QString("Germany"));
        // Layouts of other languages of the script carry that language's name.
        QVERIFY(entryWith(catalog.layouts(), "en-us").value("name").toString().startsWith("English/"));

        catalog.setLayout("de-neo-2");
        QCOMPARE(settings.text("keyboard.layout"), QString("de-neo-2"));
        QCOMPARE(settings.text("keyboard.language"), QString("de"));

        // A layout of another script does not fit German, so nothing changes.
        catalog.setLayout("ru-ru");
        QCOMPARE(settings.text("keyboard.layout"), QString("de-neo-2"));
        QCOMPARE(settings.text("keyboard.language"), QString("de"));

        catalog.setLanguage("ru");
        QCOMPARE(settings.text("keyboard.layout"), QString("ru-ru"));
        QVERIFY(!idsOf(catalog.layouts()).contains("de-de"));

        // Unknown ids change nothing.
        catalog.setLanguage("zz");
        catalog.setLayout("zz");
        catalog.setGeometry("zz");
        catalog.setZones("zz");
        QCOMPARE(settings.text("keyboard.language"), QString("ru"));
        QCOMPARE(settings.text("keyboard.layout"), QString("ru-ru"));

        // A geometry, then zones that fit it; a new geometry starts at its first zones.
        catalog.setLanguage("en");
        QCOMPARE(settings.text("keyboard.layout"), QString("en-us"));
        catalog.setZones("symmetric");
        QCOMPARE(settings.text("keyboard.zones"), QString("symmetric"));
        catalog.setGeometry("iso102");
        QCOMPARE(settings.text("keyboard.geometry"), QString("iso102"));
        QCOMPARE(settings.text("keyboard.zones"), QString("standard"));
        // A geometry the layout lacks is refused.
        QVERIFY(!idsOf(catalog.geometries()).contains("jp106"));
        catalog.setGeometry("jp106");
        QCOMPARE(settings.text("keyboard.geometry"), QString("iso102"));
    }

    void catalogFitsAStoredCombination() {
        // A settings file can name a layout that its language cannot use.
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        QVERIFY(settings.set("keyboard.language", "ru"));
        QVERIFY(settings.set("keyboard.layout", "en-us"));
        SettingsCatalog catalog(&settings);
        QCOMPARE(catalog.languageId(), QString("ru"));
        QCOMPARE(catalog.layoutId(), QString("ru-ru"));
        QVERIFY(idsOf(catalog.layouts()).contains("ru-ru"));
        QVERIFY(!idsOf(catalog.layouts()).contains("en-us"));
    }

    void catalogFollowsTheLanguage() {
        QTemporaryDir dir;
        QVERIFY(write(dir.filePath("da.json"), R"({"Standard": "Normalt"})"));
        Translator translator(dir.filePath("language"), dir.path());
        QCoreApplication::installTranslator(&translator);
        Settings settings(dir.filePath("settings.json"));
        SettingsCatalog catalog(&settings, &translator);
        QCOMPARE(entryWith(catalog.zones(), "standard").value("name").toString(), QString("Standard"));
        QSignalSpy namesSpy(&catalog, &SettingsCatalog::namesChanged);

        QVERIFY(write(dir.filePath("language"), "da\n"));
        QTRY_VERIFY(namesSpy.count() > 0);
        QCOMPARE(entryWith(catalog.zones(), "standard").value("name").toString(), QString("Normalt"));
        QCoreApplication::removeTranslator(&translator);
    }

    void fontsLoadFromResources() {
        int files = 0;
        for (const TextFont &font : TextFonts::all())
            files += font.files.size();
        QVERIFY(files > 50);
        QVERIFY(TextFonts::load() > 50);
        QVERIFY(QFontDatabase::families().contains("Ubuntu Mono"));
        QVERIFY(QFontDatabase::families().contains("Open Sans"));
        QVERIFY(QFontDatabase::families().contains("Whitespace"));
        // The subsets of a face merge, so one family covers Latin, Cyrillic and Greek.
        // Each face is one file, so Qt draws every script it covers in the
        // face itself rather than in a system fallback.
        for (const char *family : {"Ubuntu Mono", "Open Sans", "Roboto Mono"}) {
            QFont font(family);
            font.setPixelSize(20);
            QTextLayout layout(QStringLiteral("a\u0431"), font);
            layout.beginLayout();
            layout.createLine();
            layout.endLayout();
            const QList<QGlyphRun> runs = layout.glyphRuns();
            QCOMPARE(runs.size(), 1);
            QCOMPARE(runs.front().rawFont().familyName(), QString(family));
        }
        const QFontMetricsF metrics{QFont("Ubuntu Mono")};
        for (const char16_t c : {u'a', u'\u0101', u'\u0431', u'\u03b1'})
            QVERIFY(metrics.inFont(QChar(c)));
        QCOMPARE(TextFonts::all().size(), size_t(72));
        QCOMPARE(TextFonts::all().front().name, QString("Arad"));
        QCOMPARE(TextFonts::byId("Ubuntu Mono-700-italic")->name, QString("Ubuntu Mono (Bold Italic)"));
    }

    void textFontDefaultsToUbuntuMono() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        SettingsCatalog catalog(&settings);
        QCOMPARE(settings.text("textDisplay.font"), QString("Ubuntu Mono-400-normal"));
        QCOMPARE(catalog.fontId(), QString("Ubuntu Mono-400-normal"));
        const QVariantMap font = catalog.textFont();
        QCOMPARE(font.value("family").toString(), QString("Ubuntu Mono"));
        QCOMPARE(font.value("weight").toInt(), 400);
        QCOMPARE(font.value("italic").toBool(), false);
        QCOMPARE(font.value("families").toStringList(), (QStringList{"Ubuntu Mono", "monospace"}));

        QSignalSpy spy(&catalog, &SettingsCatalog::textFontChanged);
        QVERIFY(settings.set("textDisplay.font", "Roboto Mono-700-italic"));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(catalog.textFont().value("family").toString(), QString("Roboto Mono"));
        QCOMPARE(catalog.textFont().value("weight").toInt(), 700);
        QCOMPARE(catalog.textFont().value("italic").toBool(), true);
        QVERIFY(!settings.set("textDisplay.font", "Comic Sans-400-normal"));
    }

    void textFontFallsBackByScript() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        SettingsCatalog catalog(&settings);

        // Font.select keeps the fonts of the script, in Font.ALL order.
        QVERIFY(idsOf(catalog.fonts()).contains("Ubuntu Mono-400-normal"));
        QVERIFY(!idsOf(catalog.fonts()).contains("Arad-400-normal"));

        // Ubuntu Mono has no Arabic, so Font.find takes the first Arabic font.
        QVERIFY(settings.set("keyboard.language", "ar"));
        QCOMPARE(catalog.fontId(), QString("Arad-400-normal"));
        QCOMPARE(catalog.textFont().value("families").toStringList(), (QStringList{"Arad", "whitespace"}));
        QVERIFY(!idsOf(catalog.fonts()).contains("Ubuntu Mono-400-normal"));
        QCOMPARE(settings.text("textDisplay.font"), QString("Ubuntu Mono-400-normal")); // Not rewritten.

        // The Japanese fonts cover hiragana, and Armenian only the system's.
        QVERIFY(settings.set("keyboard.language", "ja"));
        QCOMPARE(catalog.fontId(), QString("Noto Sans JP-400-normal"));
        QVERIFY(settings.set("keyboard.language", "hy"));
        QCOMPARE(catalog.fontId(), QString("serif-400-normal"));

        // A stored font of another script yields to the first of the language's.
        QVERIFY(settings.set("keyboard.language", "en"));
        QVERIFY(settings.set("textDisplay.font", "Arad-400-normal"));
        QCOMPARE(catalog.fontId(), QString("Cormorant-400-normal"));
        QVERIFY(settings.set("keyboard.language", "ar"));
        QCOMPARE(catalog.fontId(), QString("Arad-400-normal"));

        QCOMPARE(TextFonts::resolve("nonsense", "latin").id, QString("Ubuntu Mono-400-normal"));
    }

    void windowUsesTheFonts() {
        App app;
        QVERIFY(app.window);
        QCOMPARE(app.window->property("font").value<QFont>().family(), QString("Open Sans"));
        QVERIFY(app.show());
        auto *board = app.find("board");
        QVERIFY(board);
        QCOMPARE(board->property("font").value<QFont>().family(), QString("Ubuntu Mono"));
        QVERIFY(app.settings.set("textDisplay.font", "Ubuntu Mono-700-normal"));
        QTRY_COMPARE(board->property("font").value<QFont>().weight(), QFont::Bold);
        QVERIFY(app.openSettings());
        QVERIFY(app.find("textDisplay.font"));
        QVERIFY2(app.warnings.isEmpty(), qPrintable(app.warnings.join('\n')));
    }

    void transferImportsAndSkips() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        Backend backend(&settings, &store, nullptr, 9.0);
        FakePicker picker;
        DataTransfer transfer(&store, &picker, &backend);
        QSignalSpy outcomeSpy(&transfer, &DataTransfer::outcomeChanged);
        QVERIFY(transfer.outcome().isEmpty());
        picker.chosen = QUrl::fromLocalFile(QFINDTESTDATA("fixtures/upstream_results.bin"));

        transfer.importResults();
        QCOMPARE(picker.opened, 1);
        QVariantMap outcome = transfer.outcome();
        QCOMPARE(outcome.value("kind").toString(), QString("import"));
        QCOMPARE(outcome.value("added").toInt(), 60);
        QCOMPARE(outcome.value("skipped").toInt(), 0);
        QVERIFY(outcome.value("error").toString().isEmpty());
        QCOMPARE(store.count(), 60);
        QVERIFY(!transfer.busy());
        // The lesson is built from the stored results again.
        QVERIFY(backend.resultCount() > 0);

        transfer.importResults();
        outcome = transfer.outcome();
        QCOMPARE(outcome.value("added").toInt(), 0);
        QCOMPARE(outcome.value("skipped").toInt(), 60);
        QCOMPARE(store.count(), 60);
        QCOMPARE(outcomeSpy.count(), 2);
        store.waitForWrites();
    }

    void transferReportsFailures() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        Backend backend(&settings, &store, nullptr, 9.0);
        FakePicker picker;
        DataTransfer transfer(&store, &picker, &backend);

        // A file that is no results file is reported, and nothing is stored.
        QVERIFY(write(dir.filePath("junk"), "not results"));
        picker.chosen = QUrl::fromLocalFile(dir.filePath("junk"));
        transfer.importResults();
        QCOMPARE(transfer.outcome().value("kind").toString(), QString("import"));
        QVERIFY(!transfer.outcome().value("error").toString().isEmpty());
        QCOMPARE(store.count(), 0);

        // A picker that cannot answer is reported too, and the next try is allowed.
        picker.fail = true;
        transfer.importResults();
        QCOMPARE(transfer.outcome().value("kind").toString(), QString("failure"));
        QCOMPARE(transfer.outcome().value("error").toString(), QString("no portal"));
        QVERIFY(!transfer.busy());
        transfer.exportResults();
        QCOMPARE(transfer.outcome().value("kind").toString(), QString("failure"));
        QCOMPARE(picker.saved, 1);
        QVERIFY(!transfer.busy());

        // Only local files can be read or written.
        picker.fail = false;
        picker.chosen = QUrl("https://example.org/results.data");
        transfer.importResults();
        QCOMPARE(transfer.outcome().value("kind").toString(), QString("failure"));
        QVERIFY(!transfer.busy());
    }

    void transferExportsWhatKeybrImports() {
        QTemporaryDir dir;
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        Backend backend(&settings, &store, nullptr, 9.0);
        FakePicker picker;
        DataTransfer transfer(&store, &picker, &backend);
        picker.chosen = QUrl::fromLocalFile(QFINDTESTDATA("fixtures/upstream_results.bin"));
        transfer.importResults();
        QCOMPARE(store.count(), 60);

        const QString target = dir.filePath("out.data");
        picker.chosen = QUrl::fromLocalFile(target);
        transfer.exportResults();
        QVERIFY(!picker.suggested.isEmpty());
        QVERIFY(!picker.suggested.contains('/'));
        QTRY_VERIFY(!transfer.busy());
        QCOMPARE(transfer.outcome().value("kind").toString(), QString("export"));
        QCOMPARE(transfer.outcome().value("count").toInt(), 60);
        QCOMPARE(transfer.outcome().value("path").toString(), target);
        QVERIFY(transfer.outcome().value("error").toString().isEmpty());

        // The file reads back as the same results.
        ResultStore other(dir.filePath("other.bin"));
        QCOMPARE(other.importFile(target).added, 60);
        other.waitForWrites();
        store.waitForWrites();
    }

    void transferRefusesToExportADamagedStore() {
        QTemporaryDir dir;
        QVERIFY(write(dir.filePath("results.bin"), "damaged"));
        Settings settings(dir.filePath("settings.json"));
        ResultStore store(dir.filePath("results.bin"));
        QVERIFY(!store.error().isEmpty());
        Backend backend(&settings, &store, nullptr, 9.0);
        FakePicker picker;
        DataTransfer transfer(&store, &picker, &backend);

        // An empty export would overwrite the file the user picked with nothing.
        const QString target = dir.filePath("out.data");
        picker.chosen = QUrl::fromLocalFile(target);
        transfer.exportResults();
        QCOMPARE(transfer.outcome().value("kind").toString(), QString("export"));
        QVERIFY(!transfer.outcome().value("error").toString().isEmpty());
        QVERIFY(!QFile::exists(target));
        QVERIFY(!transfer.busy());

        // Moving the file aside gives a store that works again.
        QVERIFY(transfer.discardCorrupt());
        QVERIFY(store.error().isEmpty());
        QVERIFY(QFile::exists(dir.filePath("results.bin.corrupt")));
        QVERIFY(!transfer.discardCorrupt()); // Nothing is damaged now.
    }

    void windowChangesSettingsFromTheControls() {
        App app;
        QVERIFY(app.window);
        QVERIFY(app.show());
        QVERIFY(app.openSettings());
        QVERIFY(app.find("settingsPage"));

        // A check box.
        QVERIFY(app.settings.boolean("textInput.stopOnError"));
        app.click("textInput.stopOnError");
        QTRY_VERIFY(!app.settings.boolean("textInput.stopOnError"));
        app.click("textInput.stopOnError");
        QTRY_VERIFY(app.settings.boolean("textInput.stopOnError"));

        // A radio button, and the options of the lesson type it shows.
        QVERIFY(!app.find("lesson.books.book")->isVisible());
        app.click("lesson.type:books");
        QTRY_COMPARE(app.settings.text("lesson.type"), QString("books"));
        QVERIFY(app.find("lesson.books.book")->isVisible());
        QVERIFY(app.find("paragraphPreview")->isVisible());
        QVERIFY(app.find("bookPreview")->isVisible());
        app.click("textDisplay.caretShapeStyle:block");
        QTRY_COMPARE(app.settings.text("textDisplay.caretShapeStyle"), QString("block"));

        // A syntax and one of its flags.
        app.click("lesson.type:code");
        QTRY_COMPARE(app.settings.text("lesson.type"), QString("code"));
        app.pick("lesson.code.syntax", idsOf(app.catalog.syntaxes()).indexOf("python"));
        QTRY_COMPARE(app.settings.text("lesson.code.syntax"), QString("python"));
        const QStringList flags = app.catalog.syntaxFlags();
        QVERIFY(!flags.isEmpty());
        QTRY_VERIFY(app.find("flag:" + flags.first()));
        QTest::qWait(100); // The new check boxes find their places.
        QVERIFY(app.settings.get("lesson.code.flags").toStringList().contains(flags.first()));
        app.click("flag:" + flags.first());
        QTRY_VERIFY(!app.settings.get("lesson.code.flags").toStringList().contains(flags.first()));

        // A slider, by the keyboard.
        app.click("lesson.type:guided");
        QTRY_COMPARE(app.settings.text("lesson.type"), QString("guided"));
        QQuickItem *slider = app.find("lesson.targetSpeed");
        QVERIFY(slider && slider->isVisible());
        QCOMPARE(app.settings.number("lesson.targetSpeed"), 175.0);
        slider->forceActiveFocus();
        QTest::keyClick(app.window, Qt::Key_Right);
        QTRY_COMPARE(app.settings.number("lesson.targetSpeed"), 176.0);
        // The step button goes to the next multiple of five.
        app.click("targetSpeedUp");
        QTRY_COMPARE(app.settings.number("lesson.targetSpeed"), 180.0);

        // A drop-down, in the user's units: the speed unit changes what the window shows.
        app.pick("ui.speedUnit", 2);
        QTRY_COMPARE(app.settings.text("ui.speedUnit"), QString("cpm"));
        QCOMPARE(app.window->property("speedUnitLabel").toString(), QString("cpm"));

        // Changing the language moves the layout with it, and the layout list follows.
        const int german = idsOf(app.catalog.languages()).indexOf("de");
        app.pick("keyboard.language", german);
        QTRY_COMPARE(app.settings.text("keyboard.layout"), QString("de-de"));
        QTRY_COMPARE(app.find("keyboard.layout")->property("currentText").toString(), QString("Germany"));
        QCOMPARE(app.backend.layoutId(), QString("de-de"));

        // Free text is kept after a pause in typing.
        app.click("lesson.type:custom");
        QTRY_COMPARE(app.settings.text("lesson.type"), QString("custom"));
        QQuickItem *area = app.find("lesson.customText.content");
        QVERIFY(area);
        area->forceActiveFocus();
        QTest::keyClick(app.window, Qt::Key_A, Qt::ControlModifier);
        for (const char c : QByteArray("hello there"))
            QTest::keyClick(app.window, c);
        QTRY_COMPARE(app.settings.text("lesson.customText.content"), QString("hello there"));

        // The preview follows the lesson options.
        app.click("lesson.type:guided");
        QTRY_COMPARE(app.settings.text("lesson.type"), QString("guided"));
        QQuickItem *previewText = app.find("previewText");
        QVERIFY(previewText);
        const QList<int> shown = previewText->property("chars").value<QList<int>>();
        QVERIFY(!shown.isEmpty());
        QVERIFY(app.settings.set("lesson.guided.naturalWords", false));
        QTRY_VERIFY(previewText->property("chars").value<QList<int>>() != shown);

        // The explanations can be hidden.
        QVERIFY(app.settings.boolean("prefs.settings.explain"));
        app.click("explain");
        QTRY_VERIFY(!app.settings.boolean("prefs.settings.explain"));

        QVERIFY2(app.warnings.isEmpty(), qPrintable(app.warnings.join('\n')));
    }

    void windowAsksBeforeResetting() {
        App app;
        QVERIFY(app.show());
        QVERIFY(app.openSettings());
        QVERIFY(app.settings.set("textInput.forgiveErrors", false));
        auto *dialog = app.window->findChild<QObject *>("resetDialog");
        QVERIFY(dialog);

        // Escape answers no.
        app.click("resetSettings");
        QTRY_VERIFY(dialog->property("opened").toBool());
        QTest::keyClick(app.window, Qt::Key_Escape);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(!app.settings.boolean("textInput.forgiveErrors"));

        app.click("resetSettings");
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
        QTRY_VERIFY(app.settings.boolean("textInput.forgiveErrors"));
        QVERIFY2(app.warnings.isEmpty(), qPrintable(app.warnings.join('\n')));
    }

    void windowImportsAndCounts() {
        App app;
        QVERIFY(app.show());
        QVERIFY(app.openSettings());
        QCOMPARE(app.find("resultCount")->property("text").toString(), QString("0 results stored"));
        QVERIFY(!app.find("exportResults")->isEnabled());
        QVERIFY(!app.find("corruptNotice")->isVisible());

        app.picker.chosen = QUrl::fromLocalFile(QFINDTESTDATA("fixtures/upstream_results.bin"));
        app.click("importResults");
        QTRY_COMPARE(app.find("resultCount")->property("text").toString(), QString("60 results stored"));
        QCOMPARE(app.find("transferOutcome")->property("text").toString(), QString("60 results added."));
        QVERIFY(app.find("exportResults")->isEnabled());

        app.click("importResults");
        QTRY_VERIFY(app.find("transferOutcome")->property("text").toString().startsWith("Nothing new"));
        app.store.waitForWrites();
        QVERIFY2(app.warnings.isEmpty(), qPrintable(app.warnings.join('\n')));
    }

    void windowOffersToDiscardADamagedFile() {
        App app([](const QString &dir) { write(dir + "/results.bin", "damaged"); });
        QVERIFY(app.show());
        QVERIFY(app.openSettings());
        QVERIFY(app.find("corruptNotice")->isVisible());
        QVERIFY(!app.find("exportResults")->isEnabled());

        // The question first; the file is only moved once it is accepted.
        app.click("discardCorrupt");
        auto *dialog = app.window->findChild<QObject *>("discardDialog");
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QTest::keyClick(app.window, Qt::Key_Escape);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(QFile::exists(app.dir.filePath("results.bin")));
        QVERIFY(app.find("corruptNotice")->isVisible());

        app.click("discardCorrupt");
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
        QTRY_VERIFY(!app.find("corruptNotice")->isVisible());
        QVERIFY(QFile::exists(app.dir.filePath("results.bin.corrupt")));
        QVERIFY2(app.warnings.isEmpty(), qPrintable(app.warnings.join('\n')));
    }
};

QTEST_MAIN(SettingsViewTests)
#include "settingsview_tests.moc"
