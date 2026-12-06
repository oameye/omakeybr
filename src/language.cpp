// Language in keybr-keyboard/lib/language.ts.
#include "keyboarddata.h"
#include "phoneticmodel.h"

#include <QJsonArray>

#include <algorithm>

namespace {

struct LanguageInfo {
    Language language;
    QString script = QStringLiteral("latin");
    QString direction = QStringLiteral("ltr");
    std::vector<CodePoint> alphabet;
};

struct LanguageTable {
    std::vector<LanguageInfo> infos;
    std::vector<Language> known;
    std::vector<Language> selectable;
};

const LanguageTable &table() {
    static const LanguageTable t = [] {
        LanguageTable out;
        const QJsonObject root = KeyboardData::root();
        for (const QJsonValue &value : root["languages"].toArray()) {
            const QJsonObject o = value.toObject();
            LanguageInfo info;
            info.language = Language{o["id"].toString()};
            info.script = o["script"].toString();
            info.direction = o["direction"].toString();
            const Word alphabet = toWord(o["alphabet"].toString());
            info.alphabet.assign(alphabet.begin(), alphabet.end());
            out.known.push_back(info.language);
            out.infos.push_back(std::move(info));
        }
        for (const QJsonValue &id : root["selectableLanguages"].toArray())
            out.selectable.push_back(Language{id.toString()});
        return out;
    }();
    return t;
}

const LanguageInfo &infoOf(const Language &language) {
    static const LanguageInfo unknown;
    for (const LanguageInfo &info : table().infos) {
        if (info.language == language)
            return info;
    }
    return unknown;
}

} // namespace

QString Language::script() const { return infoOf(*this).script; }
QString Language::direction() const { return infoOf(*this).direction; }
const std::vector<CodePoint> &Language::alphabet() const { return infoOf(*this).alphabet; }

const std::vector<Language> &Language::all() { return table().selectable; }
const std::vector<Language> &Language::known() { return table().known; }

std::optional<Language> Language::find(const QString &id) {
    for (const Language &language : table().known) {
        if (language.id == id)
            return language;
    }
    return std::nullopt;
}

bool Language::includes(CodePoint c) const {
    // The ranges are upstream's own, built by hand from the Unicode tables.
    const QString s = script();
    if (s == "arabic")
        return c >= 0x0600 && c <= 0x06ff;
    if (s == "armenian")
        return c >= 0x0530 && c <= 0x058f;
    if (s == "cyrillic")
        return c >= 0x0400 && c <= 0x04ff;
    if (s == "greek")
        return c >= 0x0370 && c <= 0x03ff;
    if (s == "hebrew")
        return c >= 0x0590 && c <= 0x05ff;
    if (s == "thai")
        return c >= 0x0e00 && c <= 0x0e7f;
    if (s == "latin") {
        return (c >= 0x41 && c <= 0x5a) || (c >= 0x61 && c <= 0x7a) || (c >= 0xc0 && c <= 0xd6) ||
               (c >= 0xd8 && c <= 0xf6) || (c >= 0xf8 && c <= 0xff) || (c >= 0x100 && c <= 0x17f) ||
               (c >= 0x180 && c <= 0x24f);
    }
    return false;
}

bool Language::test(const QString &text) const {
    const std::vector<CodePoint> &letters = alphabet();
    for (const CodePoint c : toWord(lowerCase(text))) {
        if (std::find(letters.begin(), letters.end(), c) == letters.end())
            return false;
    }
    return true;
}

QString Language::exampleText() const {
    const QString s = script();
    if (s == "arabic")
        return QString::fromUtf8("تناول المزيد من التفاح والبرتقال.");
    if (s == "armenian")
        return QString::fromUtf8("Կերեք ավելի շատ խնձոր և նարինջ։");
    if (s == "cyrillic")
        return QString::fromUtf8("Яжте повече ябълки и портокали.");
    if (s == "greek")
        return QString::fromUtf8("Τρώτε περισσότερα μήλα και πορτοκάλια.");
    if (s == "hebrew")
        return QString::fromUtf8("תאכל יותר תפוחים ותפוזים.");
    if (s == "hiragana")
        return QString::fromUtf8("リンゴとオレンジをもっと食べましょう。");
    if (s == "thai")
        return QString::fromUtf8("กินส้มกับแอปเปิลเยอะ ๆ");
    return QStringLiteral("Eat more apples and oranges.");
}

std::vector<CodePoint> Language::exampleLetters() const {
    const QString s = script();
    if (s == "arabic")
        return {0x0627, 0x0628, 0x067e, 0x062a, 0x062b, 0x062c};
    if (s == "armenian")
        return {0x0561, 0x0562, 0x0563, 0x0564, 0x0565, 0x0566};
    if (s == "cyrillic")
        return {0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435};
    if (s == "greek")
        return {0x03b1, 0x03b2, 0x03b3, 0x03b4, 0x03b5, 0x03b6};
    if (s == "hebrew")
        return {0x05d0, 0x05d1, 0x05d2, 0x05d3, 0x05d4, 0x05d5};
    if (s == "hiragana")
        return {0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x304b};
    if (s == "thai")
        return {0x0e01, 0x0e02, 0x0e04, 0x0e06, 0x0e07, 0x0e08};
    return {0x61, 0x62, 0x63, 0x64, 0x65, 0x66};
}

QString Language::lowerCase(const QString &text) const { return QLocale(id).toLower(text); }

QString Language::capitalCase(const QString &text) const {
    const QLocale locale(id);
    const Word word = toWord(text);
    if (word.empty())
        return text;
    return locale.toUpper(toQString(word.substr(0, 1))) + locale.toLower(toQString(word.substr(1)));
}

QString Language::letterName(CodePoint c) const {
    if (c == 0x00df)
        return QString::fromUtf8("ẞ"); // German uppercase Eszett.
    if (c == 0x0587)
        return QString::fromUtf8("ԵՎ"); // Armenian ech-yiwn, uppercased as in the reformed orthography.
    if (c >= 0x0590 && c <= 0x05ff)
        return toQString(Word(1, c)); // Hebrew has no case.
    if (c >= 0x0600 && c <= 0x06ff) {
        // Arabic is cursive and letters change shape when joined, so each is
        // detached with a leading zero width non-joiner.
        return toQString(Word{0x200c, c});
    }
    if (c >= 0x0e00 && c <= 0x0e7f) {
        // Thai combining marks sit on a dotted circle to be visible alone.
        if (c == 0x0e31 || (c >= 0x0e34 && c <= 0x0e3a) || (c >= 0x0e47 && c <= 0x0e4e))
            return toQString(Word{0x25cc, c});
    }
    // The locale's own uppercase, so Turkish dotted and dotless i stay apart.
    return QLocale(id).toUpper(toQString(Word(1, c)));
}
