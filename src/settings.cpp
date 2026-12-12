#include "settings.h"

#include "textfont.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <algorithm>
#include <cmath>

#include "resultio_ids.h"

struct Settings::Prop {
    enum class Type { Boolean, Number, String, Choice, Flags };

    QString key;
    Type type = Type::Boolean;
    QVariant defaultValue;
    double min = NAN; // Number props; NaN leaves a side open.
    double max = NAN;
    int maxLength = -1; // String props.
    QStringList choices; // Choice and Flags props.
};

const std::vector<Settings::Prop> &Settings::props() {
    static const std::vector<Prop> table = [] {
        std::vector<Prop> t;
        auto boolean = [&](const char *key, bool value) { t.push_back({key, Prop::Type::Boolean, value, NAN, NAN, -1, {}}); };
        auto number = [&](const char *key, double value, double min = NAN, double max = NAN) {
            t.push_back({key, Prop::Type::Number, value, min, max, -1, {}});
        };
        auto string = [&](const char *key, const QString &value, int maxLength) {
            t.push_back({key, Prop::Type::String, value, NAN, NAN, maxLength, {}});
        };
        // `itemProp`, `xitemProp` and `enumProp` all store one name from a list.
        auto choice = [&](const char *key, const char *value, const QStringList &all) {
            t.push_back({key, Prop::Type::Choice, QString::fromLatin1(value), NAN, NAN, -1, all});
        };
        auto flags = [&](const char *key, const QStringList &all) {
            t.push_back({key, Prop::Type::Flags, all, NAN, NAN, -1, all});
        };

        QStringList layouts;
        for (const LayoutId &l : layoutIds())
            layouts << QString::fromLatin1(l.id);

        const QStringList languages = {"ar", "be", "br", "cs", "da", "de", "el", "en", "en-GB", "es", "et", "fa",
                                       "fi", "fr", "he", "hr", "hu", "hy", "it", "ja", "lt", "lv", "nb", "nl",
                                       "pl", "pt", "ro", "ru", "sl", "sv", "th", "tr", "uk", "vi"};
        const QStringList books = {"en-alice-wonderland", "en-jekyll-hyde", "en-call-wild", "es-marianela",
                                   "de-alice-wonderland", "fr-alice-wonderland"};

        // keybr-lesson/lib/settings.ts
        choice("lesson.type", "guided", {"guided", "wordlist", "books", "custom", "code", "numbers"});
        number("lesson.length", 0, 0, 1);
        boolean("lesson.guided.naturalWords", true);
        boolean("lesson.guided.keyboardOrder", false);
        number("lesson.guided.alphabetSize", 0, 0, 1);
        boolean("lesson.guided.recoverKeys", false);
        number("lesson.wordList.wordListSize", 1000, 10, 1000);
        boolean("lesson.wordList.longWordsOnly", false);
        choice("lesson.books.book", "en-alice-wonderland", books);
        number("lesson.books.paragraphIndex", 0, 0, 1000);
        boolean("lesson.books.lettersOnly", false);
        boolean("lesson.books.lowercase", false);
        string("lesson.customText.content", QStringLiteral("The quick brown fox jumps over the lazy dog."), 10000);
        boolean("lesson.customText.lettersOnly", true);
        boolean("lesson.customText.lowercase", true);
        boolean("lesson.customText.randomize", false);
        boolean("lesson.numbers.benford", true);
        choice("lesson.code.syntax", "html",
               {"cpp", "cpp_fproto", "cpp_stmt", "csharp", "css", "go", "html", "java", "javascript_exp", "php",
                "php_laravel", "python", "regex", "rust", "shell", "typescript"});
        flags("lesson.code.flags", {"capitals", "comments", "defs", "numbers", "strings", "types"});
        number("lesson.capitals", 0, 0, 1);
        number("lesson.punctuators", 0, 0, 1);
        number("lesson.repeatWords", 1, 1, 10);
        number("lesson.targetSpeed", 175, 75, 750);
        number("lesson.dailyGoal", 30, 0, 120);

        // keybr-textinput/lib/settings.ts
        boolean("textInput.stopOnError", true);
        boolean("textInput.forgiveErrors", true);
        boolean("textInput.spaceSkipsWords", false);
        QStringList fontIds;
        for (const TextFont &font : TextFonts::all())
            fontIds << font.id;
        choice("textDisplay.font", TextFonts::defaultFont().id.toLatin1().constData(), fontIds);
        choice("textDisplay.caretShapeStyle", "underline", {"block", "box", "line", "underline"});
        choice("textDisplay.caretMovementStyle", "smooth", {"jumping", "smooth"});
        choice("textDisplay.whitespaceStyle", "bullet", {"space", "bar", "bullet"});

        // keybr-keyboard/lib/settings.ts
        choice("keyboard.language", "en", languages);
        choice("keyboard.layout", "en-us", layouts);
        choice("keyboard.geometry", "ansi101",
               {"ansi101", "ansi101full", "iso102", "iso102full", "kr103", "kr103full", "br104", "br104full", "jp106",
                "jp106full", "matrix"});
        choice("keyboard.zones", "standard", {"standard", "symmetric"});
        choice("keyboard.emulation", "forward", {"none", "forward", "reverse"});
        boolean("keyboard.colors", true);
        boolean("keyboard.pointers", true);

        // keybr-result/lib/settings.ts
        choice("ui.speedUnit", "wpm", {"wpm", "wps", "cpm", "cps"});
        // Omakeybr's own: scales the whole page, like a browser's zoom.
        number("ui.zoom", 1, 0.5, 2);

        // keybr-textinput-sounds/lib/settings.ts
        choice("textInput.playSounds", "none", {"none", "errorsonly", "all", "keysonly"});
        number("textInput.soundVolume", 0.5, 0, 1);
        choice("textInput.soundTheme", "default", {"default", "mechanical1", "mechanical2", "typewriter1", "typewriter2"});

        // page-typing-test/lib/settings.ts. The text source also offers quotes,
        // which upstream has the data for but does not list.
        choice("typingTest.textSource.type", "commonwords", {"commonwords", "pseudowords", "book", "quotes"});
        choice("typingTest.textSource.language", "en", languages);
        number("typingTest.wordList.wordListSize", 1000, 10, 1000);
        choice("typingTest.book", "en-alice-wonderland", books);
        number("typingTest.book.paragraphIndex", 0, 0, 1000);
        choice("typingTest.duration.type", "time", {"time", "length"});
        number("typingTest.duration.value", 0);

        // page-practice and page-profile
        boolean("prefs.settings.explain", true);
        boolean("prefs.profile.explain", true);
        choice("prefs.practice.view", "normal", {"normal", "compact", "bare"});
        return t;
    }();
    return table;
}

const Settings::Prop *Settings::find(const QString &key) {
    static const QHash<QString, size_t> index = [] {
        QHash<QString, size_t> h;
        const auto &all = props();
        for (size_t i = 0; i < all.size(); ++i)
            h.insert(all[i].key, i);
        return h;
    }();
    const auto it = index.constFind(key);
    return it == index.constEnd() ? nullptr : &props()[it.value()];
}

namespace {

bool isNumber(const QVariant &v) {
    switch (v.metaType().id()) {
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::LongLong:
    case QMetaType::ULongLong:
    case QMetaType::Float:
    case QMetaType::Double:
        return true;
    default:
        return false;
    }
}

double clampTo(double value, double min, double max) {
    if (!std::isnan(min))
        value = std::max(min, value);
    if (!std::isnan(max))
        value = std::min(max, value);
    return value;
}

} // namespace

// The prop's `fromJson`: what a reader sees for a stored value.
QVariant Settings::read(const Prop &prop, const QVariant &stored) const {
    switch (prop.type) {
    case Prop::Type::Boolean:
        return stored.metaType().id() == QMetaType::Bool ? stored : prop.defaultValue;
    case Prop::Type::Number:
        return isNumber(stored) ? QVariant(clampTo(stored.toDouble(), prop.min, prop.max)) : prop.defaultValue;
    case Prop::Type::String:
        if (stored.metaType().id() != QMetaType::QString)
            return prop.defaultValue;
        return prop.maxLength >= 0 ? QVariant(stored.toString().left(prop.maxLength)) : stored;
    case Prop::Type::Choice:
        return stored.metaType().id() == QMetaType::QString && prop.choices.contains(stored.toString())
                   ? stored
                   : prop.defaultValue;
    case Prop::Type::Flags: {
        if (stored.metaType().id() != QMetaType::QString)
            return prop.defaultValue;
        QStringList kept;
        for (const QString &flag : stored.toString().split(QLatin1Char(',')))
            if (prop.choices.contains(flag))
                kept << flag;
        return kept;
    }
    }
    return prop.defaultValue;
}

Settings::Settings(const QString &path, QObject *parent) : QObject(parent), m_path(path) {
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(250);
    connect(&m_saveTimer, &QTimer::timeout, this, [this] { save(); });
    connect(this, &Settings::changed, this, &Settings::valuesChanged);

    QFile file(path);
    if (!file.exists())
        return;
    if (!file.open(QIODevice::ReadOnly)) {
        m_error = QStringLiteral("Cannot read %1: %2").arg(path, file.errorString());
        return;
    }
    const QByteArray data = file.readAll();
    file.close();
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        // Keep the unreadable file for the user and start fresh.
        const QString aside = path + QStringLiteral(".corrupt");
        QFile::remove(aside);
        QFile::copy(path, aside);
        m_error = QStringLiteral("%1 is damaged, kept as %2").arg(path, aside);
        return;
    }
    m_stored = document.object().toVariantMap();
}

Settings::~Settings() {
    if (m_dirty)
        save();
}

QVariant Settings::get(const QString &key) const {
    const Prop *prop = find(key);
    if (!prop)
        return {};
    return read(*prop, m_stored.value(key));
}

QVariant Settings::defaultValue(const QString &key) const {
    const Prop *prop = find(key);
    return prop ? prop->defaultValue : QVariant();
}

QStringList Settings::choices(const QString &key) const {
    const Prop *prop = find(key);
    return prop ? prop->choices : QStringList();
}

QStringList Settings::keys() const {
    QStringList all;
    for (const Prop &prop : props())
        all << prop.key;
    return all;
}

bool Settings::set(const QString &key, const QVariant &value) {
    const Prop *prop = find(key);
    if (!prop)
        return false;
    QVariant stored; // The prop's `toJson`.
    switch (prop->type) {
    case Prop::Type::Boolean:
        if (value.metaType().id() != QMetaType::Bool)
            return false;
        stored = value;
        break;
    case Prop::Type::Number:
        if (!isNumber(value) || !std::isfinite(value.toDouble()))
            return false;
        stored = clampTo(value.toDouble(), prop->min, prop->max);
        break;
    case Prop::Type::String:
        if (value.metaType().id() != QMetaType::QString)
            return false;
        stored = prop->maxLength >= 0 ? value.toString().left(prop->maxLength) : value.toString();
        break;
    case Prop::Type::Choice:
        if (value.metaType().id() != QMetaType::QString || !prop->choices.contains(value.toString()))
            return false;
        stored = value;
        break;
    case Prop::Type::Flags: {
        QStringList list;
        if (value.metaType().id() == QMetaType::QString)
            list = value.toString().split(QLatin1Char(','));
        else if (value.canConvert<QStringList>())
            list = value.toStringList();
        else
            return false;
        QStringList kept;
        for (const QString &flag : list)
            if (prop->choices.contains(flag))
                kept << flag;
        stored = kept.join(QLatin1Char(','));
        break;
    }
    }
    const QVariant before = get(key);
    if (m_stored.contains(key) && m_stored.value(key) == stored)
        return true;
    m_stored.insert(key, stored);
    m_dirty = true;
    m_saveTimer.start();
    if (get(key) != before)
        emit changed(key);
    return true;
}

void Settings::reset() {
    const QVariantMap before = m_stored;
    m_stored.clear();
    m_dirty = true;
    m_saveTimer.start();
    for (const Prop &prop : props())
        if (read(prop, before.value(prop.key)) != prop.defaultValue)
            emit changed(prop.key);
}

bool Settings::save() {
    m_saveTimer.stop();
    const QDir parent = QFileInfo(m_path).dir();
    if (!parent.exists() && !QDir().mkpath(parent.absolutePath())) {
        emit saveFailed(QStringLiteral("Cannot create %1").arg(parent.absolutePath()));
        return false;
    }
    // QJsonObject keeps its keys sorted, like `Settings.toJSON` upstream.
    const QByteArray data = QJsonDocument(QJsonObject::fromVariantMap(m_stored)).toJson(QJsonDocument::Indented);
    QSaveFile file(m_path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        emit saveFailed(QStringLiteral("Cannot write %1: %2").arg(m_path, file.errorString()));
        return false;
    }
    m_dirty = false;
    return true;
}

int Settings::enumValue(const QString &key) const {
    const Prop *prop = find(key);
    return prop ? static_cast<int>(prop->choices.indexOf(get(key).toString())) : 0;
}

LessonSettings Settings::lessonSettings() const {
    LessonSettings s;
    s.length = number(QStringLiteral("lesson.length"));
    s.naturalWords = boolean(QStringLiteral("lesson.guided.naturalWords"));
    s.alphabetSize = number(QStringLiteral("lesson.guided.alphabetSize"));
    s.recoverKeys = boolean(QStringLiteral("lesson.guided.recoverKeys"));
    s.capitals = number(QStringLiteral("lesson.capitals"));
    s.punctuators = number(QStringLiteral("lesson.punctuators"));
    s.repeatWords = static_cast<int>(std::lround(number(QStringLiteral("lesson.repeatWords"))));
    s.targetSpeed = number(QStringLiteral("lesson.targetSpeed"));
    s.dailyGoal = static_cast<int>(std::lround(number(QStringLiteral("lesson.dailyGoal"))));
    s.type = lessonTypeFromId(text(QStringLiteral("lesson.type")), LessonType::Guided);
    s.keyboardOrder = boolean(QStringLiteral("lesson.guided.keyboardOrder"));
    s.wordListSize = static_cast<int>(std::lround(number(QStringLiteral("lesson.wordList.wordListSize"))));
    s.longWordsOnly = boolean(QStringLiteral("lesson.wordList.longWordsOnly"));
    s.book = text(QStringLiteral("lesson.books.book"));
    s.paragraphIndex = static_cast<int>(std::lround(number(QStringLiteral("lesson.books.paragraphIndex"))));
    s.booksLettersOnly = boolean(QStringLiteral("lesson.books.lettersOnly"));
    s.booksLowercase = boolean(QStringLiteral("lesson.books.lowercase"));
    s.customContent = text(QStringLiteral("lesson.customText.content"));
    s.customLettersOnly = boolean(QStringLiteral("lesson.customText.lettersOnly"));
    s.customLowercase = boolean(QStringLiteral("lesson.customText.lowercase"));
    s.randomize = boolean(QStringLiteral("lesson.customText.randomize"));
    s.benford = boolean(QStringLiteral("lesson.numbers.benford"));
    s.codeSyntax = text(QStringLiteral("lesson.code.syntax"));
    s.codeFlags = get(QStringLiteral("lesson.code.flags")).toStringList();
    return s;
}

TextInputSettings Settings::textInputSettings() const {
    return {boolean(QStringLiteral("textInput.stopOnError")), boolean(QStringLiteral("textInput.forgiveErrors")),
            boolean(QStringLiteral("textInput.spaceSkipsWords"))};
}

TypingTestSettings Settings::typingTestSettings() const {
    TypingTestSettings s;
    const QString type = text(QStringLiteral("typingTest.textSource.type"));
    s.type = type == QLatin1String("pseudowords") ? TextSourceType::PseudoWords
           : type == QLatin1String("book")        ? TextSourceType::Book
           : type == QLatin1String("quotes")      ? TextSourceType::Quotes
                                                  : TextSourceType::CommonWords;
    s.language = text(QStringLiteral("typingTest.textSource.language"));
    s.wordListSize = static_cast<int>(std::lround(number(QStringLiteral("typingTest.wordList.wordListSize"))));
    s.book = text(QStringLiteral("typingTest.book"));
    s.bookParagraphIndex = static_cast<int>(std::lround(number(QStringLiteral("typingTest.book.paragraphIndex"))));
    s.durationType = text(QStringLiteral("typingTest.duration.type")) == QLatin1String("length") ? DurationType::Length
                                                                                                 : DurationType::Time;
    s.durationValue = number(QStringLiteral("typingTest.duration.value"));
    return s;
}

// The enums count from the first choice: shape and the others start at 1,
// emulation at 0, matching the upstream TypeScript enums.
Settings::CaretShapeStyle Settings::caretShapeStyle() const {
    return static_cast<CaretShapeStyle>(enumValue(QStringLiteral("textDisplay.caretShapeStyle")) + 1);
}
Settings::CaretMovementStyle Settings::caretMovementStyle() const {
    return static_cast<CaretMovementStyle>(enumValue(QStringLiteral("textDisplay.caretMovementStyle")) + 1);
}
Settings::WhitespaceStyle Settings::whitespaceStyle() const {
    return static_cast<WhitespaceStyle>(enumValue(QStringLiteral("textDisplay.whitespaceStyle")) + 1);
}
Settings::Emulation Settings::emulation() const {
    return static_cast<Emulation>(enumValue(QStringLiteral("keyboard.emulation")));
}
Settings::PlaySounds Settings::playSounds() const {
    return static_cast<PlaySounds>(enumValue(QStringLiteral("textInput.playSounds")) + 1);
}
Settings::View Settings::practiceView() const {
    return static_cast<View>(enumValue(QStringLiteral("prefs.practice.view")) + 1);
}

double Settings::speedUnitFactor() const {
    const QString unit = speedUnit();
    if (unit == QLatin1String("wps"))
        return 1.0 / 300;
    if (unit == QLatin1String("cpm"))
        return 1;
    if (unit == QLatin1String("cps"))
        return 1.0 / 60;
    return 1.0 / 5; // wpm
}

QVariantMap Settings::values() const {
    QVariantMap out;
    for (const Prop &prop : props())
        out.insert(prop.key, get(prop.key));
    return out;
}
