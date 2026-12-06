#include "settingscatalog.h"

#include <unicode/uloc.h>

#include <QLocale>
#include <QRegularExpression>
#include <QSet>
#include <QTextBoundaryFinder>

#include <algorithm>

#include "code.h"
#include "content.h"
#include "keyboard.h"
#include "layout.h"
#include "lessons.h"
#include "textinput.h"
#include "resultio_ids.h"
#include "resultstats.h"
#include "resultstore.h"
#include "rng.h"
#include "phoneticmodel.h"
#include "settings.h"
#include "textfont.h"
#include "translator.h"

namespace {

QVariantMap entry(const QString &id, const QString &name) { return {{"id", id}, {"name", name}}; }

QString capitalized(QString text) {
    if (!text.isEmpty())
        text[0] = text[0].toUpper();
    return text;
}

// The interface language as ICU spells it ("pt_BR"), from the default
// locale the Translator sets on every language switch.
QByteArray displayLocale() { return QLocale().name().toLatin1(); }

// `Intl.DisplayNames` for a region, through ICU, which carries the same CLDR
// names the browser uses, so a layout reads "Deutschland" in German.
QString territoryName(const QString &code) {
    // keybr writes the United Kingdom as UK, which ISO 3166 spells GB.
    const QByteArray region = "und_" + (code == QLatin1String("UK") ? QByteArray("GB") : code.toLatin1());
    UChar buffer[128];
    UErrorCode status = U_ZERO_ERROR;
    const int32_t length = uloc_getDisplayCountry(region.constData(), displayLocale().constData(), buffer, 128, &status);
    if (U_FAILURE(status) || length <= 0)
        return code;
    return QString::fromUtf16(reinterpret_cast<const char16_t *>(buffer), length);
}

// `Intl.DisplayNames` for a language, in the interface language.
QString displayLanguage(const QString &code) {
    UChar buffer[128];
    UErrorCode status = U_ZERO_ERROR;
    const int32_t length = uloc_getDisplayLanguage(code.toLatin1().constData(), displayLocale().constData(), buffer, 128, &status);
    if (U_FAILURE(status) || length <= 0)
        return code;
    return capitalized(QString::fromUtf16(reinterpret_cast<const char16_t *>(buffer), length));
}

} // namespace

QString SettingsCatalog::languageName(const QString &id) {
    const QStringList parts = id.split(QLatin1Char('-'));
    const QLocale::Language language = QLocale::codeToLanguage(parts.first());
    if (language == QLocale::AnyLanguage)
        return id;
    QString name = displayLanguage(parts.first());
    if (parts.size() > 1)
        return QStringLiteral("%1 (%2)").arg(name, territoryName(parts.at(1)));
    return name;
}

QString SettingsCatalog::layoutName(const QString &name) {
    // `formatLayoutName` in use-formatted-names.ts: "{US}" stands for a region.
    static const QRegularExpression region(QStringLiteral("\\{([-A-Z]+)\\}"));
    QString out;
    qsizetype last = 0;
    for (auto it = region.globalMatch(name); it.hasNext();) {
        const QRegularExpressionMatch match = it.next();
        out += name.mid(last, match.capturedStart() - last) + territoryName(match.captured(1));
        last = match.capturedEnd();
    }
    return out + name.mid(last);
}

SettingsCatalog::SettingsCatalog(Settings *settings, Translator *translator, ResultStore *store, QObject *parent)
    : QObject(parent), m_settings(settings), m_store(store) {
    if (m_store)
        connect(m_store, &ResultStore::resultsChanged, this, [this] {
            m_previewValid = false;
            emit previewChanged();
        });
    connect(m_settings, &Settings::changed, this, [this](const QString &key) {
        if (key.startsWith(QLatin1String("keyboard.")) || key.startsWith(QLatin1String("lesson."))) {
            m_previewValid = false;
            emit previewChanged();
        }
        if (key.startsWith(QLatin1String("keyboard.")) || key == QLatin1String("textDisplay.font"))
            emit textFontChanged();
        if (key.startsWith(QLatin1String("keyboard.")))
            emit keyboardChanged();
        else if (key.startsWith(QLatin1String("lesson.books.")) || key == QLatin1String("lesson.code.syntax"))
            emit lessonChanged();
    });
    if (translator)
        connect(translator, &Translator::changed, this, [this] {
            emit namesChanged();
            emit keyboardChanged();
            emit lessonChanged();
            m_previewValid = false;
            emit previewChanged();
        });
}

KeyboardOptions SettingsCatalog::options() const {
    return KeyboardOptions::fromIds(m_settings->text("keyboard.language"), m_settings->text("keyboard.layout"),
                                    m_settings->text("keyboard.geometry"), m_settings->text("keyboard.zones"));
}

QVariantList SettingsCatalog::languages() const {
    QVariantList list;
    for (const Language &language : options().selectableLanguages())
        list << entry(language.id, languageName(language.id));
    return list;
}

QVariantList SettingsCatalog::layouts() const {
    QVariantList list;
    const KeyboardOptions current = options();
    for (const Layout *layout : current.selectableLayouts()) {
        // A layout of another language of the script carries that language's name.
        const QString name = layoutName(layout->name);
        list << entry(layout->id, layout->language == current.language()
                                      ? name
                                      : QStringLiteral("%1/%2").arg(languageName(layout->language.id), name));
    }
    return list;
}

QVariantList SettingsCatalog::geometries() const {
    QVariantList list;
    for (const Geometry *geometry : options().selectableGeometries())
        list << entry(geometry->id, geometry->name);
    return list;
}

QVariantList SettingsCatalog::zones() const {
    QVariantList list;
    for (const ZoneMod *zone : options().selectableZones()) {
        const QString name = zone->id == QLatin1String("standard")    ? tr("Standard")
                             : zone->id == QLatin1String("symmetric") ? tr("Symmetric")
                                                                      : zone->name;
        list << entry(zone->id, name);
    }
    return list;
}

QString SettingsCatalog::languageId() const { return options().language().id; }
QString SettingsCatalog::layoutId() const { return options().layout().id; }
QString SettingsCatalog::geometryId() const { return options().geometry().id; }
QString SettingsCatalog::zonesId() const { return options().zones().id; }

bool SettingsCatalog::layoutEmulates() const { return options().layout().emulate; }

QList<int> SettingsCatalog::exampleLetters() const {
    QList<int> letters;
    for (CodePoint c : options().keyboard().exampleLetters())
        letters << static_cast<int>(c);
    return letters;
}

QString SettingsCatalog::exampleText() const { return options().keyboard().exampleText(); }

QVariantList SettingsCatalog::lessonTypes() const {
    return {entry("guided", tr("Guided lessons")), entry("wordlist", tr("Common words")), entry("books", tr("Books")),
            entry("custom", tr("Custom text")),    entry("code", tr("Source code")),      entry("numbers", tr("Numbers"))};
}

QVariantList SettingsCatalog::fonts() const {
    QVariantList list;
    for (const TextFont *font : TextFonts::select(options().language().script()))
        list << font->toMap();
    return list;
}

QString SettingsCatalog::fontId() const { return textFont().value("id").toString(); }

QVariantMap SettingsCatalog::textFont() const {
    return TextFonts::resolve(m_settings->text("textDisplay.font"), options().language().script()).toMap();
}

QVariantList SettingsCatalog::caretShapes() const {
    return {entry("block", tr("Block cursor")), entry("box", tr("Box cursor")), entry("line", tr("Line cursor")),
            entry("underline", tr("Underline cursor"))};
}

QVariantList SettingsCatalog::caretMovements() const {
    return {entry("jumping", tr("Jumping cursor")), entry("smooth", tr("Smooth cursor"))};
}

QVariantList SettingsCatalog::whitespaceStyles() const {
    return {entry("space", tr("No whitespace")), entry("bar", tr("Bar whitespace")), entry("bullet", tr("Bullet whitespace"))};
}

QVariantList SettingsCatalog::playSoundsModes() const {
    return {entry("none", tr("No sounds")), entry("errorsonly", tr("Error sounds only")),
            entry("keysonly", tr("Key sounds only")), entry("all", tr("All sounds"))};
}

QVariantList SettingsCatalog::soundThemes() const {
    return {entry("default", tr("Default")), entry("mechanical1", tr("Mechanical 1")),
            entry("mechanical2", tr("Mechanical 2")), entry("typewriter1", tr("Typewriter 1")),
            entry("typewriter2", tr("Typewriter 2"))};
}

QVariantList SettingsCatalog::speedUnits() const {
    return {entry("wpm", tr("Words per minute")), entry("wps", tr("Words per second")),
            entry("cpm", tr("Characters per minute")), entry("cps", tr("Characters per second"))};
}

QVariantList SettingsCatalog::books() const {
    QVariantList list;
    for (const Book &book : allBooks()) {
        QVariantMap map = entry(book.id, book.title);
        map.insert("author", book.author);
        map.insert("language", languageName(book.languageId));
        list << map;
    }
    return list;
}

QVariantList SettingsCatalog::syntaxes() const {
    QVariantList list;
    for (const code::Syntax &syntax : code::allSyntaxes())
        list << entry(syntax.id, syntax.name);
    return list;
}

QVariantList SettingsCatalog::customExamples() const {
    // The three texts of example-texts.ts.
    const QString jabberwocky = QStringLiteral(
        "Jabberwocky\n\n"
        "'Twas brillig, and the slithy toves\nDid gyre and gimble in the wabe;\n"
        "All mimsy were the borogoves,\nAnd the mome raths outgrabe.\n\n"
        "\"Beware the Jabberwock, my son!\nThe jaws that bite, the claws that catch!\n"
        "Beware the Jubjub bird, and shun\nThe frumious Bandersnatch!\"\n\n"
        "He took his vorpal sword in hand:\nLong time the manxome foe he sought-\n"
        "So rested he by the Tumtum tree,\nAnd stood awhile in thought.\n\n"
        "And as in uffish thought he stood,\nThe Jabberwock, with eyes of flame,\n"
        "Came whiffling through the tulgey wood,\nAnd burbled as it came!\n\n"
        "One, two! One, two! and through and through\nThe vorpal blade went snicker-snack!\n"
        "He left it dead, and with its head\nHe went galumphing back.\n\n"
        "\"And hast thou slain the Jabberwock?\nCome to my arms, my beamish boy!\n"
        "O frabjous day! Callooh! Callay!\"\nHe chortled in his joy.\n\n"
        "'Twas brillig, and the slithy toves\nDid gyre and gimble in the wabe;\n"
        "All mimsy were the borogoves,\nAnd the mome raths outgrabe.");
    const QString lorem = QStringLiteral(
        "Lorem ipsum dolor sit amet, consectetur adipiscing elit. Ut egestas libero non laoreet scelerisque. "
        "Mauris nec sodales velit. Quisque mattis eu nulla varius accumsan. "
        "Sed interdum erat eu justo sodales, vel hendrerit diam pretium. "
        "Phasellus lacus libero, scelerisque quis enim eget, tempus elementum massa. "
        "Aenean elementum nec magna at fringilla. Nam nisl eros, viverra et luctus eget, placerat non velit. "
        "Cras ante velit, mattis quis porttitor nec, pellentesque eu sem. "
        "Aenean blandit consectetur metus ut bibendum.Aliquam in suscipit erat. "
        "Praesent non vulputate tortor, ac semper diam.");
    const QString story = QStringLiteral(
        "Imagine all human beings swept off the face of the earth, excepting one man. "
        "Imagine this man in some vast city, New York or London. "
        "Imagine him on the third or fourth day of his solitude "
        "sitting in a house and hearing a ring at the door-bell!");
    auto example = [](const QString &title, const QString &content) {
        return QVariantMap{{"title", title}, {"content", content}};
    };
    return {example(QStringLiteral("Jabberwocky"), jabberwocky), example(QStringLiteral("Lorem Ipsum"), lorem),
            example(tr("A Short Story"), story)};
}

QStringList SettingsCatalog::syntaxFlags() const {
    const code::Syntax *syntax = code::findSyntax(m_settings->text("lesson.code.syntax"));
    QStringList flags;
    if (syntax)
        for (const QString &flag : code::allFlags())
            if (syntax->flags.contains(flag))
                flags << flag;
    return flags;
}

const QStringList &SettingsCatalog::paragraphs() const {
    const QString id = m_settings->text("lesson.books.book");
    if (id != m_bookId) {
        m_bookId = id;
        m_paragraphs.clear();
        if (const Book *book = findBook(id))
            if (const auto content = loadBookContent(*book))
                m_paragraphs = flattenContent(*content);
    }
    return m_paragraphs;
}

int SettingsCatalog::paragraphCount() const { return static_cast<int>(paragraphs().size()); }

void SettingsCatalog::buildPreview() const {
    m_previewValid = true;
    m_previewKeys.clear();
    m_previewFocus.clear();
    m_previewText.clear();
    m_previewChars.clear();
    m_wordListText.clear();
    m_wordListStats = {{"count", 0}, {"average", 0.0}};
    const LessonSettings lessonSettings = m_settings->lessonSettings();
    const KeyboardOptions opts = options();
    // As Backend::rebuild: the keyboard's letters, and a book's own language.
    const Keyboard keyboard(opts.keyboard());
    const WeightedCodePointSet codePoints = keyboard.getCodePoints();
    QSet<CodePoint> typeable;
    QHash<CodePoint, int> weights;
    for (CodePoint c : codePoints.codePoints()) {
        typeable.insert(c);
        weights.insert(c, codePoints.weight(c));
    }
    typeable.insert(0x20);
    QString languageId = opts.language().id;
    if (lessonSettings.type == LessonType::Books)
        if (const Book *book = findBook(lessonSettings.book))
            languageId = book->languageId;
    const Language language = Language::find(languageId).value_or(Language{languageId});
    auto model = PhoneticModel::load(language);
    if (!model)
        return;
    const auto lesson = makeLesson(lessonSettings, model, loadWordList(language.id), typeable);
    if (!lesson)
        return;
    if (const auto *words = dynamic_cast<const WordListLesson *>(lesson.get())) {
        m_wordListText = words->wordList().join(QStringLiteral(", "));
        qsizetype length = 0;
        for (const QString &word : words->wordList())
            length += word.size();
        const qsizetype n = words->wordList().size();
        m_wordListStats = {{"count", static_cast<int>(n)}, {"average", n > 0 ? double(length) / n : 0.0}};
    }
    lesson->setKeyWeights(weights);
    // `Lesson.filter` in upstream: the results of this layout family, repaired
    // as Backend::rebuild does, so the preview shows the lesson practice would.
    KeyStatsMap keyStats(lesson->letters());
    if (m_store) {
        const QString family = layoutFamily(opts.layout().id);
        std::vector<Result> sameFamily;
        for (const Result &r : m_store->results())
            if (layoutFamily(r.layout) == family)
                sameFamily.push_back(r);
        for (const Result &r : recoverResults(sameFamily))
            keyStats.append(r);
    }
    const LessonKeys keys = lesson->update(keyStats);
    for (const LessonKey &k : keys.keys())
        m_previewKeys << QVariantMap{{"label", k.letter.label},
                                     {"codePoint", static_cast<int>(k.letter.codePoint)},
                                     {"included", k.included},
                                     {"focused", k.focused},
                                     {"forced", k.forced},
                                     {"confidence", k.confidence.value_or(-1)}};
    if (const LessonKey *focused = keys.focused())
        m_previewFocus = focused->letter.label;
    Lcg rng(123);
    const code::StyledText styled = lesson->generateStyled(keys, rng);
    m_previewText = styled.text;
    const QList<uint> shown = styled.text.toUcs4();
    for (qsizetype i = 0; i < shown.size(); ++i) {
        Char c;
        c.codePoint = shown[i];
        c.cls = styled.classes.empty() ? 0 : static_cast<int>(styled.classes[static_cast<size_t>(i)]);
        m_previewChars << packChar(c);
    }
}

QVariantList SettingsCatalog::previewKeys() const {
    if (!m_previewValid)
        buildPreview();
    return m_previewKeys;
}

QString SettingsCatalog::previewFocus() const {
    if (!m_previewValid)
        buildPreview();
    return m_previewFocus;
}

QString SettingsCatalog::previewText() const {
    if (!m_previewValid)
        buildPreview();
    return m_previewText;
}

QList<int> SettingsCatalog::previewChars() const {
    if (!m_previewValid)
        buildPreview();
    return m_previewChars;
}

QString SettingsCatalog::wordListText() const {
    if (!m_previewValid)
        buildPreview();
    return m_wordListText;
}

QVariantMap SettingsCatalog::wordListStats() const {
    if (!m_previewValid)
        buildPreview();
    return m_wordListStats;
}

namespace {

// `textStatsOf` in textstats.ts: words are the word-like segments, lowercased,
// their length counted in graphemes; characters are the words' graphemes and
// every other code point that is not whitespace.
struct TextStats {
    int words = 0;
    int unique = 0;
    qsizetype characters = 0;
    double average = 0;
};

TextStats textStatsOf(const QLocale &locale, const QStringList &texts) {
    TextStats stats;
    QSet<QString> unique;
    qsizetype letters = 0;
    for (const QString &raw : texts) {
        const QString text = raw.normalized(QString::NormalizationForm_C);
        QTextBoundaryFinder finder(QTextBoundaryFinder::Word, text);
        for (qsizetype start = 0, end; (end = finder.toNextBoundary()) != -1; start = end) {
            const QString segment = text.mid(start, end - start);
            const bool wordLike = std::any_of(segment.cbegin(), segment.cend(), [](QChar c) { return c.isLetterOrNumber(); });
            if (!wordLike) {
                for (const char32_t c : segment.toUcs4())
                    if (!QChar::isSpace(c))
                        ++stats.characters;
                continue;
            }
            ++stats.words;
            const QString word = locale.toLower(segment);
            unique.insert(word);
            QTextBoundaryFinder graphemes(QTextBoundaryFinder::Grapheme, word);
            int length = 0;
            while (graphemes.toNextBoundary() != -1)
                ++length;
            letters += length;
            stats.characters += length;
        }
    }
    stats.unique = static_cast<int>(unique.size());
    stats.average = stats.words > 0 ? double(letters) / stats.words : 0.0;
    return stats;
}

} // namespace

QVariantMap SettingsCatalog::customStats() const {
    const TextStats stats = textStatsOf(QLocale(options().language().id.left(2)),
                                        {m_settings->text("lesson.customText.content")});
    return {{"count", stats.words}, {"unique", stats.unique}, {"average", stats.average}};
}

QVariantMap SettingsCatalog::bookInfo() const {
    const QStringList &all = paragraphs(); // Loads the chosen book once.
    if (!m_bookInfo.isEmpty() && m_bookInfo.value("id").toString() == m_bookId)
        return m_bookInfo;
    m_bookInfo.clear();
    const Book *book = findBook(m_bookId);
    if (!book)
        return m_bookInfo;
    const auto content = loadBookContent(*book);
    const TextStats stats = textStatsOf(QLocale(book->languageId.left(2)), all);
    m_bookInfo = {{"id", m_bookId},
                  {"title", book->title},
                  {"author", book->author},
                  {"chapters", content ? static_cast<int>(content->size()) : 0},
                  {"paragraphs", static_cast<int>(all.size())},
                  {"words", stats.words},
                  {"unique", stats.unique},
                  {"characters", static_cast<double>(stats.characters)},
                  {"average", stats.average}};
    return m_bookInfo;
}

QVariantList SettingsCatalog::paragraphItems() const {
    const QStringList &all = paragraphs();
    const int index = static_cast<int>(m_settings->number("lesson.books.paragraphIndex"));
    QVariantList items;
    if (all.isEmpty())
        return items;
    const int begin = std::max(0, index - 2);
    const int end = std::min(static_cast<int>(all.size()) - 1, index + 2);
    for (int i = begin; i <= end; ++i)
        items.append(QVariantMap{{"index", i}, {"text", all.at(i)}, {"current", i == index}});
    return items;
}

void SettingsCatalog::apply(const KeyboardOptions &options) {
    m_settings->set("keyboard.language", options.language().id);
    m_settings->set("keyboard.layout", options.layout().id);
    m_settings->set("keyboard.geometry", options.geometry().id);
    m_settings->set("keyboard.zones", options.zones().id);
}

void SettingsCatalog::setLanguage(const QString &id) {
    if (const auto language = Language::find(id))
        apply(options().withLanguage(*language));
}

void SettingsCatalog::setLayout(const QString &id) {
    if (const Layout *layout = Layout::find(id))
        apply(options().withLayout(*layout));
}

void SettingsCatalog::setGeometry(const QString &id) {
    if (const Geometry *geometry = Geometry::find(id))
        apply(options().withGeometry(*geometry));
}

void SettingsCatalog::setZones(const QString &id) {
    if (const ZoneMod *zones = ZoneMod::find(id))
        apply(options().withZones(*zones));
}

void SettingsCatalog::setBook(const QString &id) {
    if (!findBook(id))
        return;
    m_settings->set("lesson.books.paragraphIndex", 0);
    m_settings->set("lesson.books.book", id);
}
