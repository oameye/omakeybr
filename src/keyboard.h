#pragma once

#include <QHash>
#include <QSet>
#include <QString>

#include <memory>
#include <optional>
#include <vector>

#include "layout.h"

// keybr-unicode/lib/diacritics.ts, from the table in data/keyboard.json.
namespace Diacritics {
// Combining diacritical marks, U+0300 to U+036F.
bool isDiacritic(CodePoint codePoint);
// The precomposed letter, or `base` itself if there is none.
CodePoint combine(CodePoint base, CodePoint combining);
} // namespace Diacritics

// `KeyModifier` in keymodifier.ts.
enum class KeyModifier { None, Shift, Alt, ShiftAlt };

KeyModifier keyModifierFrom(bool shift, bool alt);
bool hasShift(KeyModifier modifier);
bool hasAlt(KeyModifier modifier);
// 0 for none, 1 for one modifier, 2 for both.
int complexity(KeyModifier modifier);

// `KeyCombo` in keycombo.ts: the keys to press for a code point. `prefix` is
// the dead key that comes first, if any.
struct KeyCombo {
    KeyCombo() = default;
    KeyCombo(CodePoint codePoint, QString id, KeyModifier modifier, std::shared_ptr<const KeyCombo> prefix = nullptr);

    CodePoint codePoint = 0;
    QString id;
    KeyModifier modifier = KeyModifier::None;
    std::shared_ptr<const KeyCombo> prefix;
    int complexity = 0;
    bool shift = false;
    bool alt = false;
};

// `KeyCharacters` in keycharacters.ts.
struct KeyCharacters {
    static bool isCodePoint(const Character &ch) { return ch.kind == Character::Kind::CodePoint; }
    static bool isDead(const Character &ch) { return ch.kind == Character::Kind::Dead; }
    static bool isSpecial(const Character &ch) { return ch.kind == Character::Kind::Special; }
    static bool isLigature(const Character &ch) { return ch.kind == Character::Kind::Ligature; }

    QString id;
    Character a, b, c, d;

    // The code point typed at a modifier level; a missing level falls back to
    // the lower ones, and a dead or special key gives none.
    std::optional<CodePoint> codePoint(KeyModifier modifier) const;
    bool valid() const;
};

// `KeyShape` in keyshape.ts: a key's place on the board and its characters.
struct KeyShape {
    KeyShape() = default;
    KeyShape(const KeyGeometry &geometry, const KeyCharacters *characters);

    QString id;
    double x = 0, y = 0, w = 1, h = 1;
    std::vector<LabelShape> labels;
    QString shape;
    std::vector<Zone> zones;
    bool homing = false;
    Character a, b, c, d;
    std::optional<Zone> finger, hand, row;

    bool inZone(Zone zone) const;
    bool inAnyZone(const std::vector<Zone> &ids) const;
};

// `ZoneFilter` in types.ts: which code points `getCodePoints` offers.
struct ZoneFilter {
    std::optional<std::vector<Zone>> zones;
    bool dead = true;
    bool shift = true;
    bool alt = true;
};

// `WeightedCodePointSet`: sorted code points, home row keys weighted 1, top row
// keys 2 and everything else 1000, so lessons favor the easy keys.
class WeightedCodePointSet {
public:
    const std::vector<CodePoint> &codePoints() const { return m_codePoints; }
    size_t size() const { return m_codePoints.size(); }
    bool has(CodePoint codePoint) const { return m_set.contains(codePoint); }
    int weight(CodePoint codePoint) const { return m_weights.value(codePoint, 1000); }

private:
    friend class Keyboard;
    std::vector<CodePoint> m_codePoints;
    QSet<CodePoint> m_set;
    QHash<CodePoint, int> m_weights;
};

// `Keyboard` in keyboard.ts.
class Keyboard {
public:
    // The layout and geometry must outlive the keyboard; the registries in
    // layout.h do. `geometryDict` is taken as is, mods included.
    Keyboard(const Layout *layout, const Geometry *geometry, const CharacterDict &characterDict,
             const GeometryDict &geometryDict);

    // `loadKeyboard` in load.ts: the layout on the geometry (the layout's first
    // by default) with the zone mod (the geometry's first by default).
    static Keyboard load(const Layout &layout, const Geometry *geometry = nullptr, const ZoneMod *zones = nullptr);

    const Layout &layout() const { return *m_layout; }
    const Geometry &geometry() const { return *m_geometry; }
    const std::vector<KeyCharacters> &characters() const { return m_characters; }
    const std::vector<KeyShape> &shapes() const { return m_shapes; }
    // Every code point the board types, in upstream's order of insertion.
    const std::vector<KeyCombo> &combos() const { return m_combos; }

    const KeyCharacters *getCharacters(const QString &id) const;
    const KeyCombo *getCombo(CodePoint codePoint) const;
    const KeyShape *getShape(const QString &id) const;
    std::vector<const KeyShape *> shapesInZone(Zone zone) const;

    WeightedCodePointSet getCodePoints(const ZoneFilter &filter = {}) const;
    QString exampleText() const;
    // The language's example letters that the board can type.
    std::vector<CodePoint> exampleLetters() const;

private:
    void setCombo(KeyCombo combo);
    void addCombo(CodePoint codePoint, const QString &id, KeyModifier modifier);
    void addDeadCombo(CodePoint dead, const QString &id, KeyModifier modifier);

    const Layout *m_layout;
    const Geometry *m_geometry;
    std::vector<KeyCharacters> m_characters;
    QHash<QString, int> m_charactersIndex;
    // Ordered like a JS Map: replacing keeps the slot, adding appends.
    std::vector<KeyCombo> m_combos;
    QHash<CodePoint, int> m_comboIndex;
    std::vector<KeyShape> m_shapes;
    QHash<QString, int> m_shapeIndex;
};
