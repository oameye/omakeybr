// Layout in keybr-keyboard/lib/layout.ts, Geometry and ZoneMod in geometry.ts,
// mods in mod.ts. The tables come from data/keyboard.json.
#include "layout.h"

#include "keyboarddata.h"

#include <QJsonArray>
#include <QJsonObject>

namespace {

struct ZoneEntry {
    Zone zone;
    const char *id;
};
constexpr ZoneEntry zoneEntries[] = {
    {Zone::Pinky, "pinky"},         {Zone::Ring, "ring"},   {Zone::Middle, "middle"}, {Zone::LeftIndex, "leftIndex"},
    {Zone::RightIndex, "rightIndex"}, {Zone::Thumb, "thumb"}, {Zone::Left, "left"},     {Zone::Right, "right"},
    {Zone::Digit, "digit"},         {Zone::Top, "top"},     {Zone::Home, "home"},     {Zone::Bottom, "bottom"},
};

std::vector<Zone> parseZones(const QJsonValue &value) {
    std::vector<Zone> zones;
    for (const QJsonValue &id : value.toArray()) {
        if (const std::optional<Zone> zone = zoneFromId(id.toString()))
            zones.push_back(*zone);
    }
    return zones;
}

QHash<QString, std::vector<Zone>> parseZoneMod(const QJsonObject &object) {
    QHash<QString, std::vector<Zone>> mod;
    for (auto it = object.begin(); it != object.end(); ++it)
        mod.insert(it.key(), parseZones(it.value()));
    return mod;
}

struct ZoneModTable {
    std::vector<ZoneMod> all; // Standard and symmetric, as `ZoneMod.ALL`.
    QHash<QString, std::vector<Zone>> angle, angleWide;
};

const ZoneModTable &zoneModTable() {
    static const ZoneModTable t = [] {
        ZoneModTable out;
        const QJsonObject mods = KeyboardData::root()["zoneMods"].toObject();
        out.all.push_back({"standard", "Standard", parseZoneMod(mods["standard"].toObject())});
        out.all.push_back({"symmetric", "Symmetric", parseZoneMod(mods["symmetric"].toObject())});
        out.angle = parseZoneMod(mods["angle"].toObject());
        out.angleWide = parseZoneMod(mods["angleWide"].toObject());
        return out;
    }();
    return t;
}

GeometryDict parseGeometryDict(const QJsonArray &keys) {
    GeometryDict dict;
    for (const QJsonValue &entry : keys) {
        const QJsonArray pair = entry.toArray();
        const QJsonObject o = pair.at(1).toObject();
        KeyGeometry key;
        key.id = pair.at(0).toString();
        key.x = o["x"].toDouble();
        key.y = o["y"].toDouble();
        key.w = o["w"].toDouble(1);
        key.h = o["h"].toDouble(1);
        key.shape = o["shape"].toString();
        key.zones = parseZones(o["zones"]);
        key.homing = o["homing"].toBool(false);
        for (const QJsonValue &lv : o["labels"].toArray()) {
            const QJsonObject lo = lv.toObject();
            LabelShape label;
            label.text = lo["text"].toString();
            if (lo.contains("pos")) {
                label.x = lo["pos"].toArray().at(0).toDouble();
                label.y = lo["pos"].toArray().at(1).toDouble();
            }
            if (lo.contains("align")) {
                label.horizontal = lo["align"].toArray().at(0).toString().at(0).toLatin1();
                label.vertical = lo["align"].toArray().at(1).toString().at(0).toLatin1();
            }
            key.labels.push_back(label);
        }
        dict.push_back(std::move(key));
    }
    return dict;
}

Character parseCharacter(const QJsonValue &value) {
    Character ch;
    if (value.isDouble()) {
        const int codePoint = value.toInt();
        if (codePoint > 0) {
            ch.kind = Character::Kind::CodePoint;
            ch.codePoint = static_cast<CodePoint>(codePoint);
        }
    } else if (value.isObject()) {
        const QJsonObject o = value.toObject();
        if (o.contains("d")) {
            ch.kind = Character::Kind::Dead;
            ch.codePoint = static_cast<CodePoint>(o["d"].toInt());
        } else if (o.contains("s")) {
            ch.kind = Character::Kind::Special;
            ch.codePoint = static_cast<CodePoint>(o["s"].toInt());
        } else if (o.contains("l")) {
            ch.kind = Character::Kind::Ligature;
            ch.ligature = o["l"].toString();
        }
    }
    return ch;
}

struct GeometryTable {
    // A vector of const pointers into itself must not reallocate afterwards.
    std::vector<Geometry> all;
};

const GeometryTable &geometryTable() {
    static const GeometryTable t = [] {
        GeometryTable out;
        for (const QJsonValue &value : KeyboardData::root()["geometries"].toArray()) {
            const QJsonObject o = value.toObject();
            Geometry g;
            g.id = o["id"].toString();
            g.name = o["name"].toString();
            g.form = o["form"].toString() == "matrix" ? Geometry::Form::Matrix : Geometry::Form::Staggered;
            for (const QJsonValue &zone : o["zones"].toArray()) {
                if (const ZoneMod *mod = ZoneMod::find(zone.toString()))
                    g.zones.push_back(mod);
            }
            g.dict = parseGeometryDict(o["keys"].toArray());
            out.all.push_back(std::move(g));
        }
        return out;
    }();
    return t;
}

const std::vector<Layout> &layoutTable() {
    static const std::vector<Layout> table = [] {
        std::vector<Layout> out;
        for (const QJsonValue &value : KeyboardData::root()["layouts"].toArray()) {
            const QJsonObject o = value.toObject();
            Layout layout;
            layout.id = o["id"].toString();
            layout.xid = o["xid"].toInt();
            layout.name = o["name"].toString();
            layout.family = o["family"].toString();
            layout.language = Language{o["language"].toString()};
            layout.emulate = o["emulate"].toBool();
            for (const QJsonValue &id : o["geometries"].toArray()) {
                if (const Geometry *g = Geometry::find(id.toString()))
                    layout.geometries.push_back(g);
            }
            const QString mod = o["mod"].toString();
            layout.mod = mod == "angle" ? Layout::Mod::Angle : mod == "angleWide" ? Layout::Mod::AngleWide : Layout::Mod::None;
            for (const QJsonValue &entry : o["keys"].toArray()) {
                const QJsonArray pair = entry.toArray();
                const QJsonArray chars = pair.at(1).toArray();
                Characters characters;
                for (qsizetype i = 0; i < 4 && i < chars.size(); ++i)
                    characters[static_cast<size_t>(i)] = parseCharacter(chars.at(i));
                layout.characters.emplace_back(pair.at(0).toString(), characters);
            }
            out.push_back(std::move(layout));
        }
        return out;
    }();
    return table;
}

} // namespace

QString zoneId(Zone zone) {
    for (const ZoneEntry &e : zoneEntries) {
        if (e.zone == zone)
            return QString::fromLatin1(e.id);
    }
    return {};
}

std::optional<Zone> zoneFromId(const QString &id) {
    for (const ZoneEntry &e : zoneEntries) {
        if (id == QLatin1String(e.id))
            return e.zone;
    }
    return std::nullopt;
}

GeometryDict remapZones(const GeometryDict &dict, const QHash<QString, std::vector<Zone>> &mod) {
    GeometryDict out = dict;
    for (KeyGeometry &key : out) {
        const auto it = mod.constFind(key.id);
        if (it != mod.constEnd())
            key.zones = it.value();
    }
    return out;
}

const std::vector<ZoneMod> &ZoneMod::all() { return zoneModTable().all; }
const ZoneMod &ZoneMod::standard() { return all().front(); }

const ZoneMod *ZoneMod::find(const QString &id) {
    // The table is built from the zone mod table itself, so no recursion.
    for (const ZoneMod &mod : all()) {
        if (mod.id == id)
            return &mod;
    }
    return nullptr;
}

const QHash<QString, std::vector<Zone>> &ZoneMod::angle() { return zoneModTable().angle; }
const QHash<QString, std::vector<Zone>> &ZoneMod::angleWide() { return zoneModTable().angleWide; }

bool Geometry::hasZones(const ZoneMod *mod) const {
    for (const ZoneMod *z : zones) {
        if (z == mod)
            return true;
    }
    return false;
}

const std::vector<Geometry> &Geometry::all() { return geometryTable().all; }

const Geometry *Geometry::find(const QString &id) {
    for (const Geometry &g : all()) {
        if (g.id == id)
            return &g;
    }
    return nullptr;
}

const Geometry &Geometry::ansi101() { return all().front(); }

const Geometry &Geometry::matrix() { return *find("matrix"); }

const Geometry &Geometry::first(const std::vector<const Geometry *> &items) {
    return items.empty() ? ansi101() : *items.front();
}

bool Layout::hasGeometry(const Geometry *geometry) const {
    for (const Geometry *g : geometries) {
        if (g == geometry)
            return true;
    }
    return false;
}

GeometryDict Layout::applyMod(const Geometry &geometry, const GeometryDict &dict) const {
    if (geometry.form != Geometry::Form::Staggered)
        return dict;
    switch (mod) {
    case Mod::Angle:
        return remapZones(dict, ZoneMod::angle());
    case Mod::AngleWide:
        return remapZones(dict, ZoneMod::angleWide());
    case Mod::None:
        break;
    }
    return dict;
}

const std::vector<Layout> &Layout::all() { return layoutTable(); }
const Layout &Layout::enUs() { return *find("en-us"); }

const Layout &Layout::custom() {
    static const Layout layout = [] {
        Layout out;
        out.id = QStringLiteral("custom");
        out.xid = 0xff;
        out.name = QStringLiteral("Custom");
        out.family = QStringLiteral("custom");
        out.language = enUs().language;
        out.emulate = true;
        for (const Geometry &g : Geometry::all())
            out.geometries.push_back(&g);
        return out;
    }();
    return layout;
}

const Layout *Layout::find(const QString &id) {
    for (const Layout &layout : all()) {
        if (layout.id == id)
            return &layout;
    }
    return nullptr;
}

const Layout *Layout::findByXid(int xid) {
    for (const Layout &layout : all()) {
        if (layout.xid == xid)
            return &layout;
    }
    return nullptr;
}

const Layout *Layout::findForLocale(const QString &localeId) {
    // Parsed by hand: QLocale would invent a region for a bare "de", where
    // Intl.Locale leaves it out and upstream then takes the first "de-" layout.
    QString text = localeId;
    text.truncate(text.indexOf('.') < 0 ? text.size() : text.indexOf('.')); // "de_DE.UTF-8"
    text.truncate(text.indexOf('@') < 0 ? text.size() : text.indexOf('@'));
    const QStringList parts = text.replace('_', '-').split('-', Qt::SkipEmptyParts);
    if (parts.isEmpty() || parts.at(0).size() < 2 || parts.at(0).size() > 3)
        return nullptr;
    const QString language = parts.at(0).toLower();
    for (qsizetype i = 1; i < parts.size(); ++i) {
        const QString &part = parts.at(i);
        const bool region = (part.size() == 2 && part.at(0).isLetter()) || (part.size() == 3 && part.at(0).isDigit());
        if (!region)
            continue;
        const QString id = language + '-' + part.toLower();
        for (const Layout &layout : all()) {
            if (layout.id == id)
                return &layout;
        }
        break;
    }
    const QString prefix = language + '-';
    for (const Layout &layout : all()) {
        if (layout.id.startsWith(prefix))
            return &layout;
    }
    return nullptr;
}

std::vector<const Layout *> Layout::selectable(const Language &language) {
    std::vector<const Layout *> out;
    const QString script = language.script();
    for (const Layout &layout : all()) {
        if (layout.language.script() == script && layout.language == language)
            out.push_back(&layout);
    }
    for (const Layout &layout : all()) {
        if (layout.language.script() == script && !(layout.language == language))
            out.push_back(&layout);
    }
    return out;
}

const Layout &Layout::select(const Language &language) {
    const std::vector<const Layout *> list = selectable(language);
    return list.empty() ? enUs() : *list.front();
}
