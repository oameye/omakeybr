#include "filtertext.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <unordered_map>

namespace {

const std::unordered_map<CodePoint, std::vector<CodePoint>> &expandMap() {
    static const std::unordered_map<CodePoint, std::vector<CodePoint>> map = [] {
        std::unordered_map<CodePoint, std::vector<CodePoint>> m;
        QFile file(":/data/unicode.json");
        if (file.open(QIODevice::ReadOnly)) {
            const QJsonObject expand = QJsonDocument::fromJson(file.readAll()).object().value("expand").toObject();
            for (auto it = expand.begin(); it != expand.end(); ++it) {
                std::vector<CodePoint> to;
                for (const QJsonValue &v : it.value().toArray())
                    to.push_back(static_cast<CodePoint>(v.toInt()));
                m[static_cast<CodePoint>(it.key().toUInt())] = std::move(to);
            }
        }
        return m;
    }();
    return map;
}

// The script of each language, `script` in language.ts.
const QHash<QString, QString> &scripts() {
    static const QHash<QString, QString> map = {
        {"ar", "arabic"},   {"be", "cyrillic"}, {"br", "latin"},    {"cs", "latin"},    {"da", "latin"},
        {"de", "latin"},    {"el", "greek"},    {"en", "latin"},    {"en-GB", "latin"}, {"es", "latin"},
        {"et", "latin"},    {"fa", "arabic"},   {"fi", "latin"},    {"fr", "latin"},    {"he", "hebrew"},
        {"hr", "latin"},    {"hu", "latin"},    {"hy", "armenian"}, {"it", "latin"},    {"ja", "hiragana"},
        {"lt", "latin"},    {"lv", "latin"},    {"nb", "latin"},    {"nl", "latin"},    {"pl", "latin"},
        {"pt", "latin"},    {"ro", "latin"},    {"ru", "cyrillic"}, {"sl", "latin"},    {"sv", "latin"},
        {"th", "thai"},     {"tr", "latin"},    {"uk", "cyrillic"}, {"vi", "latin"},
    };
    return map;
}

bool between(CodePoint c, CodePoint lo, CodePoint hi) { return c >= lo && c <= hi; }

} // namespace

bool isControl(CodePoint codePoint) { return codePoint < 0x0020; }

bool isLinebreak(CodePoint c) {
    return (c >= 0x000a && c <= 0x000d) || c == 0x2028 || c == 0x2029;
}

bool isWhitespace(CodePoint c) {
    return (c >= 0x0009 && c <= 0x000d) || c == 0x0020 || c == 0x00a0 || between(c, 0x2000, 0x200a) || c == 0x2028
        || c == 0x2029;
}

bool isDiacritic(CodePoint codePoint) { return between(codePoint, 0x0300, 0x036f); }

std::vector<CodePoint> expandCodePoint(CodePoint codePoint) {
    const auto it = expandMap().find(codePoint);
    return it == expandMap().end() ? std::vector<CodePoint>() : it->second;
}

QString filterText(const QString &text, const QSet<CodePoint> &allowed) {
    QString result;
    QString ws;

    // Appends a character when the keyboard has it, after any pending space.
    auto append = [&](CodePoint codePoint, const QString &shown) {
        if (!allowed.contains(codePoint))
            return false;
        if (!ws.isEmpty()) {
            result += ws;
            ws.clear();
        }
        result += shown;
        return true;
    };
    auto glyph = [](CodePoint c) { return toQString(Word(1, c)); };
    auto space = [&](const QString &ch) {
        if (!result.isEmpty() && ws != "\n")
            ws = ch;
    };

    for (const CodePoint codePoint : text.normalized(QString::NormalizationForm_C).toUcs4()) {
        if (isLinebreak(codePoint)) {
            space("\n");
            continue;
        }
        if (isWhitespace(codePoint) || isControl(codePoint)) {
            space(" ");
            continue;
        }
        if (isDiacritic(codePoint))
            continue;
        if (append(codePoint, glyph(codePoint)))
            continue;
        const std::vector<CodePoint> expanded = expandCodePoint(codePoint);
        if (!expanded.empty()) {
            for (const CodePoint letter : expanded)
                append(letter, glyph(letter));
            continue;
        }
        const CodePoint replacement = normalizeCodePoint(codePoint);
        if (replacement != codePoint) {
            // The replacement decides whether the keyboard has the character,
            // but the text keeps the original, which the typing input folds.
            if (!append(replacement, glyph(codePoint)))
                space(" ");
            continue;
        }
        space(" ");
    }
    return result;
}

bool languageIncludes(const Language &language, CodePoint c) {
    const auto it = scripts().find(language.id);
    const QString script = it == scripts().end() ? QString() : it.value();
    if (script == "arabic")
        return between(c, 0x0600, 0x06ff);
    if (script == "armenian")
        return between(c, 0x0530, 0x058f);
    if (script == "cyrillic")
        return between(c, 0x0400, 0x04ff);
    if (script == "greek")
        return between(c, 0x0370, 0x03ff);
    if (script == "hebrew")
        return between(c, 0x0590, 0x05ff);
    if (script == "latin") {
        return between(c, 0x41, 0x5a) || between(c, 0x61, 0x7a) || between(c, 0xc0, 0xd6) || between(c, 0xd8, 0xf6)
            || between(c, 0xf8, 0xff) || between(c, 0x100, 0x17f) || between(c, 0x180, 0x24f);
    }
    if (script == "thai")
        return between(c, 0x0e00, 0x0e7f);
    return false;
}

QStringList splitWhitespace(const QString &text) {
    // JavaScript's \s, spelled out: PCRE's differs (it has U+0085, not U+FEFF).
    static const QRegularExpression whitespace(
        QString::fromUtf8("[\\t\\n\\x{0b}\\f\\r \\x{a0}\\x{1680}\\x{2000}-\\x{200a}\\x{2028}\\x{2029}\\x{202f}\\x{205f}\\x{3000}\\x{feff}]+"));
    return text.split(whitespace, Qt::KeepEmptyParts);
}
