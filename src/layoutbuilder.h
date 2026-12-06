#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

#include "keyboard.h"

// `LayoutBuilder` in keybr-keyboard-io/lib/layoutbuilder.ts, with the JSON
// reader and writer of keybr-keyboard-io (parse-keymap.ts, json.ts): a
// custom layout as the keys the user has assigned characters to.
class LayoutBuilder {
public:
    // The physical keys a layout can assign, in upstream's order (keys.ts).
    static const QStringList &allKeys();
    static bool isKey(const QString &id);

    // The characters of a key, or null if nothing was set on it.
    const KeyCharacters *get(const QString &id) const;
    void set(const KeyCharacters &characters);
    Character getOne(const QString &id, KeyModifier modifier) const;
    // Applies upstream's `fix`: a joiner becomes a special character and a
    // combining mark becomes a dead key.
    void setOne(const QString &id, KeyModifier modifier, const Character &character);
    void setAll(const QString &id, const Characters &characters);

    // How many keys were ever set, which is what decides that an imported
    // file held a layout.
    int size() const { return static_cast<int>(m_data.size()); }
    // The keys that have a character, in `allKeys()` order.
    std::vector<KeyCharacters> keys() const;
    CharacterDict dict() const;

    // `JSON.stringify(layout.toJSON(), null, 2)`: a key's string of code
    // points, or an array when it has dead keys, ligatures or gaps.
    QByteArray toJson() const;
    // `parseKeymap` after `decodeText`; null when the text is not a layout.
    static std::optional<struct LayoutParseResult> fromJson(const QByteArray &bytes);

    static Character codePoint(CodePoint codePoint);

private:
    QHash<QString, KeyCharacters> m_data;
};

// A layout read from a file, with what was wrong in it.
struct LayoutParseResult {
    LayoutBuilder layout;
    QStringList warnings;
};
