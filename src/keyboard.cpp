// keyboard.ts, keycharacters.ts, keycombo.ts, keymodifier.ts, keyshape.ts and
// load.ts of keybr-keyboard, and keybr-unicode's diacritics.
#include "keyboard.h"

#include "keyboarddata.h"

#include <QJsonArray>

#include <algorithm>

namespace {

const QHash<quint64, CodePoint> &diacriticTable() {
    static const QHash<quint64, CodePoint> table = [] {
        QHash<quint64, CodePoint> out;
        for (const QJsonValue &row : KeyboardData::root()["diacritics"].toArray()) {
            const QJsonArray entry = row.toArray();
            const quint64 combining = static_cast<quint64>(entry.at(0).toInt());
            const Word bases = toWord(entry.at(1).toString());
            const Word combined = toWord(entry.at(2).toString());
            for (size_t i = 0; i < bases.size() && i < combined.size(); ++i)
                out.insert((combining << 32) | bases[i], combined[i]);
        }
        return out;
    }();
    return table;
}

std::optional<CodePoint> select(std::initializer_list<const Character *> characters) {
    for (const Character *character : characters) {
        if (character->kind != Character::Kind::None)
            return KeyCharacters::isCodePoint(*character) ? std::optional<CodePoint>(character->codePoint) : std::nullopt;
    }
    return std::nullopt;
}

} // namespace

bool Diacritics::isDiacritic(CodePoint c) { return c >= 0x0300 && c <= 0x036f; }

CodePoint Diacritics::combine(CodePoint base, CodePoint combining) {
    return diacriticTable().value((static_cast<quint64>(combining) << 32) | base, base);
}

KeyModifier keyModifierFrom(bool shift, bool alt) {
    if (shift && alt)
        return KeyModifier::ShiftAlt;
    if (shift)
        return KeyModifier::Shift;
    return alt ? KeyModifier::Alt : KeyModifier::None;
}

bool hasShift(KeyModifier m) { return m == KeyModifier::Shift || m == KeyModifier::ShiftAlt; }
bool hasAlt(KeyModifier m) { return m == KeyModifier::Alt || m == KeyModifier::ShiftAlt; }
int complexity(KeyModifier m) { return (hasShift(m) ? 1 : 0) + (hasAlt(m) ? 1 : 0); }

KeyCombo::KeyCombo(CodePoint codePoint_, QString id_, KeyModifier modifier_, std::shared_ptr<const KeyCombo> prefix_)
    : codePoint(codePoint_), id(std::move(id_)), modifier(modifier_), prefix(std::move(prefix_)) {
    for (const KeyCombo *combo = this; combo != nullptr; combo = combo->prefix.get()) {
        complexity += 1 + ::complexity(combo->modifier);
        shift = shift || hasShift(combo->modifier);
        alt = alt || hasAlt(combo->modifier);
    }
}

std::optional<CodePoint> KeyCharacters::codePoint(KeyModifier modifier) const {
    switch (modifier) {
    case KeyModifier::None:
        return select({&a});
    case KeyModifier::Shift:
        return select({&b, &a});
    case KeyModifier::Alt:
        return select({&c, &b, &a});
    case KeyModifier::ShiftAlt:
        return select({&d, &c, &b, &a});
    }
    return std::nullopt;
}

bool KeyCharacters::valid() const {
    return a.kind != Character::Kind::None || b.kind != Character::Kind::None || c.kind != Character::Kind::None ||
           d.kind != Character::Kind::None;
}

KeyShape::KeyShape(const KeyGeometry &geometry, const KeyCharacters *characters)
    : id(geometry.id), x(geometry.x), y(geometry.y), w(geometry.w), h(geometry.h), labels(geometry.labels),
      shape(geometry.shape), zones(geometry.zones), homing(geometry.homing) {
    if (characters != nullptr) {
        a = characters->a;
        b = characters->b;
        c = characters->c;
        d = characters->d;
    }
    // The first listed zone of each group wins, as `selectZone` does.
    const auto pick = [this](std::initializer_list<Zone> group) -> std::optional<Zone> {
        for (const Zone zone : group) {
            if (inZone(zone))
                return zone;
        }
        return std::nullopt;
    };
    finger = pick({Zone::Pinky, Zone::Ring, Zone::Middle, Zone::LeftIndex, Zone::RightIndex, Zone::Thumb});
    hand = pick({Zone::Left, Zone::Right});
    row = pick({Zone::Digit, Zone::Top, Zone::Home, Zone::Bottom});
}

bool KeyShape::inZone(Zone zone) const { return std::find(zones.begin(), zones.end(), zone) != zones.end(); }

bool KeyShape::inAnyZone(const std::vector<Zone> &ids) const {
    return std::any_of(ids.begin(), ids.end(), [this](Zone zone) { return inZone(zone); });
}

Keyboard::Keyboard(const Layout *layout, const Geometry *geometry, const CharacterDict &characterDict,
                   const GeometryDict &geometryDict)
    : m_layout(layout), m_geometry(geometry) {
    for (const auto &[id, chars] : characterDict) {
        m_charactersIndex.insert(id, static_cast<int>(m_characters.size()));
        m_characters.push_back({id, chars[0], chars[1], chars[2], chars[3]});
    }
    // Plain code points first, so dead keys only ever combine with those.
    for (const KeyCharacters &k : m_characters) {
        if (KeyCharacters::isCodePoint(k.a))
            addCombo(k.a.codePoint, k.id, KeyModifier::None);
        if (KeyCharacters::isCodePoint(k.b))
            addCombo(k.b.codePoint, k.id, KeyModifier::Shift);
        if (KeyCharacters::isCodePoint(k.c))
            addCombo(k.c.codePoint, k.id, KeyModifier::Alt);
        if (KeyCharacters::isCodePoint(k.d))
            addCombo(k.d.codePoint, k.id, KeyModifier::ShiftAlt);
    }
    for (const KeyCharacters &k : m_characters) {
        if (KeyCharacters::isDead(k.a))
            addDeadCombo(k.a.codePoint, k.id, KeyModifier::None);
        if (KeyCharacters::isDead(k.b))
            addDeadCombo(k.b.codePoint, k.id, KeyModifier::Shift);
        if (KeyCharacters::isDead(k.c))
            addDeadCombo(k.c.codePoint, k.id, KeyModifier::Alt);
        if (KeyCharacters::isDead(k.d))
            addDeadCombo(k.d.codePoint, k.id, KeyModifier::ShiftAlt);
    }
    for (const KeyGeometry &key : geometryDict) {
        m_shapeIndex.insert(key.id, static_cast<int>(m_shapes.size()));
        m_shapes.emplace_back(key, getCharacters(key.id));
    }
}

Keyboard Keyboard::load(const Layout &layout, const Geometry *geometry, const ZoneMod *zones) {
    const Geometry &g = geometry != nullptr ? *geometry : Geometry::first(layout.geometries);
    const ZoneMod &z = zones != nullptr ? *zones : (g.zones.empty() ? ZoneMod::standard() : *g.zones.front());
    // The standard mod changes nothing, and a layout with its own mod keeps it.
    GeometryDict dict = layout.mod == Layout::Mod::None ? g.dict : layout.applyMod(g, g.dict);
    if (layout.mod == Layout::Mod::None && z.id != ZoneMod::standard().id)
        dict = remapZones(dict, z.mod);
    return Keyboard(&layout, &g, layout.characters, dict);
}

const KeyCharacters *Keyboard::getCharacters(const QString &id) const {
    const auto it = m_charactersIndex.constFind(id);
    return it == m_charactersIndex.constEnd() ? nullptr : &m_characters[static_cast<size_t>(it.value())];
}

const KeyCombo *Keyboard::getCombo(CodePoint codePoint) const {
    const auto it = m_comboIndex.constFind(codePoint);
    return it == m_comboIndex.constEnd() ? nullptr : &m_combos[static_cast<size_t>(it.value())];
}

const KeyShape *Keyboard::getShape(const QString &id) const {
    const auto it = m_shapeIndex.constFind(id);
    return it == m_shapeIndex.constEnd() ? nullptr : &m_shapes[static_cast<size_t>(it.value())];
}

std::vector<const KeyShape *> Keyboard::shapesInZone(Zone zone) const {
    std::vector<const KeyShape *> out;
    for (const KeyShape &shape : m_shapes) {
        if (shape.inZone(zone))
            out.push_back(&shape);
    }
    return out;
}

void Keyboard::setCombo(KeyCombo combo) {
    const auto it = m_comboIndex.constFind(combo.codePoint);
    if (it == m_comboIndex.constEnd()) {
        m_comboIndex.insert(combo.codePoint, static_cast<int>(m_combos.size()));
        m_combos.push_back(std::move(combo));
    } else if (m_combos[static_cast<size_t>(it.value())].complexity > combo.complexity) {
        m_combos[static_cast<size_t>(it.value())] = std::move(combo);
    }
}

void Keyboard::addCombo(CodePoint codePoint, const QString &id, KeyModifier modifier) {
    setCombo(KeyCombo(codePoint, id, modifier));
}

void Keyboard::addDeadCombo(CodePoint dead, const QString &id, KeyModifier modifier) {
    if (!Diacritics::isDiacritic(dead))
        return;
    const auto prefix = std::make_shared<const KeyCombo>(dead, id, modifier);
    // Like a JS Map iteration, this also visits what the loop appends; those
    // have a prefix and are skipped, so only the index bound matters.
    for (size_t i = 0; i < m_combos.size(); ++i) {
        const KeyCombo combo = m_combos[i];
        if (combo.prefix)
            continue;
        const CodePoint combined = Diacritics::combine(combo.codePoint, dead);
        if (combined != combo.codePoint)
            setCombo(KeyCombo(combined, combo.id, combo.modifier, prefix));
    }
}

WeightedCodePointSet Keyboard::getCodePoints(const ZoneFilter &filter) const {
    WeightedCodePointSet set;
    for (const KeyCombo &combo : m_combos) {
        const KeyShape *shape = getShape(combo.id);
        const bool inZones = !filter.zones || (shape != nullptr && shape->inAnyZone(*filter.zones));
        if ((!combo.prefix || filter.dead) && (!combo.shift || filter.shift) && (!combo.alt || filter.alt) && inZones) {
            set.m_codePoints.push_back(combo.codePoint);
            if (shape != nullptr && shape->row == Zone::Home)
                set.m_weights.insert(combo.codePoint, 1);
            else if (shape != nullptr && shape->row == Zone::Top)
                set.m_weights.insert(combo.codePoint, 2);
        }
    }
    std::sort(set.m_codePoints.begin(), set.m_codePoints.end());
    set.m_codePoints.erase(std::unique(set.m_codePoints.begin(), set.m_codePoints.end()), set.m_codePoints.end());
    for (const CodePoint c : set.m_codePoints)
        set.m_set.insert(c);
    return set;
}

QString Keyboard::exampleText() const { return m_layout->language.exampleText(); }

std::vector<CodePoint> Keyboard::exampleLetters() const {
    const WeightedCodePointSet set = getCodePoints();
    std::vector<CodePoint> out;
    for (const CodePoint c : m_layout->language.exampleLetters()) {
        if (set.has(c))
            out.push_back(c);
    }
    return out;
}
