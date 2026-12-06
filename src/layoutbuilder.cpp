// keybr-keyboard-io: layoutbuilder.ts, keys.ts, json.ts, parser/parse-keymap.ts,
// parser/diacritics.ts and text.ts.
#include "layoutbuilder.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QStringDecoder>

#include <cmath>

namespace {

const QStringList keyIds = {
    "Backquote", "Digit1", "Digit2", "Digit3", "Digit4", "Digit5", "Digit6", "Digit7", "Digit8", "Digit9",
    "Digit0", "Minus", "Equal", "IntlYen",
    "KeyQ", "KeyW", "KeyE", "KeyR", "KeyT", "KeyY", "KeyU", "KeyI", "KeyO", "KeyP", "BracketLeft",
    "BracketRight", "Backslash",
    "KeyA", "KeyS", "KeyD", "KeyF", "KeyG", "KeyH", "KeyJ", "KeyK", "KeyL", "Semicolon", "Quote",
    "IntlBackslash", "KeyZ", "KeyX", "KeyC", "KeyV", "KeyB", "KeyN", "KeyM", "Comma", "Period", "Slash", "IntlRo",
    "Space", "Tab", "CapsLock",
    // Virtual keys that keyboard firmware maps to physical keys.
    "ThumbClusterLeft1", "ThumbClusterLeft2", "ThumbClusterRight1", "ThumbClusterRight2",
};

// The printable spacing marks that stand for combining marks in a layout file.
struct DeadPair {
    CodePoint printable;
    CodePoint combining;
};
constexpr DeadPair deadPairs[] = {
    {0x0060, 0x0300}, {0x00b4, 0x0301}, {0x005e, 0x0302}, {0x007e, 0x0303}, {0x00af, 0x0304}, {0x02d8, 0x0306},
    {0x02d9, 0x0307}, {0x00a8, 0x0308}, {0x00b0, 0x030a}, {0x02dd, 0x030b}, {0x02c7, 0x030c}, {0x02ce, 0x0316},
    {0x02cf, 0x0317}, {0x00b8, 0x0327}, {0x02db, 0x0328}, {0x0384, 0x0301},
};

Character fix(const Character &character) {
    if (!KeyCharacters::isCodePoint(character))
        return character;
    switch (character.codePoint) {
    case 0x200c: // Zero width non-joiner.
    case 0x200d: // Zero width joiner.
    case 0x200e: // Left-to-right mark.
    case 0x200f: // Right-to-left mark.
    case 0x034f: // Combining grapheme joiner.
        return {Character::Kind::Special, character.codePoint, {}};
    }
    if (Diacritics::isDiacritic(character.codePoint))
        return {Character::Kind::Dead, character.codePoint, {}};
    return character;
}

// What `JSON.stringify` writes for a string: only the quote, the backslash
// and control characters are escaped.
QByteArray jsonString(const QString &text) {
    // Escaped as text and encoded once, so that a surrogate pair stays one
    // character on its way to UTF-8.
    QString out = QStringLiteral("\"");
    for (const QChar ch : text) {
        const ushort u = ch.unicode();
        switch (u) {
        case '"': out += QStringLiteral("\\\""); break;
        case '\\': out += QStringLiteral("\\\\"); break;
        case '\b': out += QStringLiteral("\\b"); break;
        case '\f': out += QStringLiteral("\\f"); break;
        case '\n': out += QStringLiteral("\\n"); break;
        case '\r': out += QStringLiteral("\\r"); break;
        case '\t': out += QStringLiteral("\\t"); break;
        default:
            if (u < 0x20)
                out += QStringLiteral("\\u") + QString::number(u, 16).rightJustified(4, '0');
            else
                out += ch;
        }
    }
    return (out + QLatin1Char('"')).toUtf8();
}

QString fromCodePoint(CodePoint codePoint) { return QString::fromUcs4(&codePoint, 1); }

// `formatDeadCharacter`.
QString deadText(CodePoint dead) {
    if (dead == 0x2a)
        return QStringLiteral("**");
    for (const DeadPair &pair : deadPairs) {
        if (pair.combining == dead)
            return QStringLiteral("*") + fromCodePoint(pair.printable);
    }
    return {};
}

QByteArray decodeText(const QByteArray &data) {
    // `sniffTextEncoding`: a byte order mark, or a text of ASCII in UTF-16.
    const auto at = [&](int i) { return static_cast<unsigned char>(data.at(i)); };
    const int n = static_cast<int>(data.size());
    std::optional<QStringConverter::Encoding> encoding;
    if (n >= 2 && at(0) == 0xfe && at(1) == 0xff)
        encoding = QStringConverter::Utf16BE;
    else if (n >= 2 && at(0) == 0xff && at(1) == 0xfe)
        encoding = QStringConverter::Utf16LE;
    else if (n >= 6 && at(0) == 0 && at(1) != 0 && at(2) == 0 && at(3) != 0 && at(4) == 0 && at(5) != 0)
        encoding = QStringConverter::Utf16BE;
    else if (n >= 6 && at(0) != 0 && at(1) == 0 && at(2) != 0 && at(3) == 0 && at(4) != 0 && at(5) == 0)
        encoding = QStringConverter::Utf16LE;
    if (!encoding) {
        // TextDecoder drops the UTF-8 byte order mark.
        return data.startsWith("\xef\xbb\xbf") ? data.mid(3) : data;
    }
    QStringDecoder decoder(*encoding, QStringConverter::Flag::Default);
    const QString text = decoder(data);
    return text.startsWith(QChar(0xfeff)) ? text.mid(1).toUtf8() : text.toUtf8();
}

bool isValidCodePoint(double value) {
    return value == std::floor(value) && value >= 1 && value <= 0x10ffff;
}

} // namespace

const QStringList &LayoutBuilder::allKeys() { return keyIds; }
bool LayoutBuilder::isKey(const QString &id) { return keyIds.contains(id); }

Character LayoutBuilder::codePoint(CodePoint value) { return {Character::Kind::CodePoint, value, {}}; }

const KeyCharacters *LayoutBuilder::get(const QString &id) const {
    const auto it = m_data.constFind(id);
    return it == m_data.constEnd() ? nullptr : &it.value();
}

void LayoutBuilder::set(const KeyCharacters &characters) {
    if (isKey(characters.id))
        m_data.insert(characters.id, characters);
}

Character LayoutBuilder::getOne(const QString &id, KeyModifier modifier) const {
    const KeyCharacters *k = get(id);
    if (k == nullptr)
        return {};
    switch (modifier) {
    case KeyModifier::None: return k->a;
    case KeyModifier::Shift: return k->b;
    case KeyModifier::Alt: return k->c;
    case KeyModifier::ShiftAlt: return k->d;
    }
    return {};
}

void LayoutBuilder::setOne(const QString &id, KeyModifier modifier, const Character &character) {
    if (!isKey(id))
        return;
    KeyCharacters k = get(id) != nullptr ? *get(id) : KeyCharacters{id, {}, {}, {}, {}};
    const Character fixed = fix(character);
    switch (modifier) {
    case KeyModifier::None: k.a = fixed; break;
    case KeyModifier::Shift: k.b = fixed; break;
    case KeyModifier::Alt: k.c = fixed; break;
    case KeyModifier::ShiftAlt: k.d = fixed; break;
    }
    set(k);
}

void LayoutBuilder::setAll(const QString &id, const Characters &characters) {
    setOne(id, KeyModifier::None, characters[0]);
    setOne(id, KeyModifier::Shift, characters[1]);
    setOne(id, KeyModifier::Alt, characters[2]);
    setOne(id, KeyModifier::ShiftAlt, characters[3]);
}

std::vector<KeyCharacters> LayoutBuilder::keys() const {
    std::vector<KeyCharacters> out;
    for (const QString &id : keyIds) {
        const KeyCharacters *k = get(id);
        if (k != nullptr && k->valid())
            out.push_back(*k);
    }
    return out;
}

CharacterDict LayoutBuilder::dict() const {
    CharacterDict out;
    for (const KeyCharacters &k : keys())
        out.emplace_back(k.id, Characters{k.a, k.b, k.c, k.d});
    return out;
}

QByteArray LayoutBuilder::toJson() const {
    QList<QByteArray> entries;
    for (const KeyCharacters &k : keys()) {
        std::vector<Character> list = {k.a, k.b, k.c, k.d};
        while (!list.empty() && list.back().kind == Character::Kind::None)
            list.pop_back();
        bool plain = true;
        for (const Character &c : list)
            plain = plain && KeyCharacters::isCodePoint(c);
        QByteArray value;
        if (plain) {
            QString text;
            for (const Character &c : list)
                text += fromCodePoint(c.codePoint);
            value = jsonString(text);
        } else {
            QList<QByteArray> items;
            for (const Character &c : list) {
                switch (c.kind) {
                case Character::Kind::CodePoint: items << "    " + jsonString(fromCodePoint(c.codePoint)); break;
                case Character::Kind::Dead: {
                    const QString text = deadText(c.codePoint);
                    items << "    " + (text.isEmpty() ? QByteArray::number(c.codePoint) : jsonString(text));
                    break;
                }
                case Character::Kind::Special: items << "    " + QByteArray::number(c.codePoint); break;
                case Character::Kind::Ligature:
                    items << "    {\n      \"ligature\": " + jsonString(c.ligature) + "\n    }";
                    break;
                case Character::Kind::None: items << "    null"; break;
                }
            }
            value = "[\n" + items.join(",\n") + "\n  ]";
        }
        entries << "  " + jsonString(k.id) + ": " + value;
    }
    return entries.isEmpty() ? QByteArray("{}") : "{\n" + entries.join(",\n") + "\n}";
}

std::optional<LayoutParseResult> LayoutBuilder::fromJson(const QByteArray &bytes) {
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(decodeText(bytes), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return std::nullopt;

    LayoutParseResult result;
    const auto parseCharacter = [&](const QString &key, const QJsonValue &value) -> Character {
        if (value.isNull() || value.isUndefined())
            return {};
        if (value.isString()) {
            const Word word = toWord(value.toString());
            if (word.empty())
                return {};
            if (word.size() == 1)
                return codePoint(word[0]);
            if (word.size() == 2 && word[0] == 0x2a) {
                // `makeDeadCharacter`.
                if (word[1] == 0x2a)
                    return {Character::Kind::Dead, 0x2a, {}};
                for (const DeadPair &pair : deadPairs) {
                    if (pair.printable == word[1])
                        return {Character::Kind::Dead, pair.combining, {}};
                }
                result.warnings << QStringLiteral("[%1] Invalid dead character: U+%2")
                                       .arg(key, QString::number(word[1], 16).rightJustified(4, '0'));
                return {};
            }
        } else if (value.isDouble()) {
            if (value.toDouble() == 0)
                return {};
            if (isValidCodePoint(value.toDouble()))
                return codePoint(static_cast<CodePoint>(value.toDouble()));
        } else if (value.isObject()) {
            const QJsonObject o = value.toObject();
            if (o.contains("dead") && isValidCodePoint(o["dead"].toDouble(-1)))
                return {Character::Kind::Dead, static_cast<CodePoint>(o["dead"].toDouble()), {}};
            if (o.contains("special") && isValidCodePoint(o["special"].toDouble(-1)))
                return {Character::Kind::Special, static_cast<CodePoint>(o["special"].toDouble()), {}};
            if (o.contains("ligature") && o["ligature"].isString())
                return {Character::Kind::Ligature, 0, o["ligature"].toString()};
        }
        const QJsonDocument shown = value.isObject() ? QJsonDocument(value.toObject()) : QJsonDocument();
        result.warnings << QStringLiteral("[%1] Invalid character: %2")
                               .arg(key, value.isString() ? value.toString()
                                         : value.isDouble() ? QString::number(value.toDouble())
                                         : value.isBool()   ? (value.toBool() ? "true" : "false")
                                                            : QString::fromUtf8(shown.toJson(QJsonDocument::Compact)));
        return {};
    };

    const QJsonObject root = document.object();
    for (auto it = root.begin(); it != root.end(); ++it) {
        const QString key = it.key();
        if (!isKey(key)) {
            result.warnings << QStringLiteral("Unknown key: %1").arg(key);
            continue;
        }
        QJsonArray list;
        if (it.value().isString()) {
            for (const CodePoint c : toWord(it.value().toString()))
                list.append(static_cast<double>(c));
        } else if (it.value().isArray()) {
            list = it.value().toArray();
        } else {
            result.warnings << QStringLiteral("[%1] Invalid character list: %2").arg(key, it.value().toVariant().toString());
            continue;
        }
        result.layout.setOne(key, KeyModifier::None, parseCharacter(key, list.at(0)));
        result.layout.setOne(key, KeyModifier::Shift, parseCharacter(key, list.at(1)));
        result.layout.setOne(key, KeyModifier::Alt, parseCharacter(key, list.at(2)));
        result.layout.setOne(key, KeyModifier::ShiftAlt, parseCharacter(key, list.at(3)));
    }
    if (result.layout.size() == 0)
        return std::nullopt;
    return result;
}
