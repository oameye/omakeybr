#pragma once

#include <QHash>
#include <QString>

#include <array>
#include <optional>
#include <utility>
#include <vector>

#include "phoneticmodel.h"

// `ZoneId` in keybr-keyboard/lib/types.ts: the zones a key belongs to.
enum class Zone {
    // Finger zones.
    Pinky,
    Ring,
    Middle,
    LeftIndex,
    RightIndex,
    Thumb,
    // Hand zones.
    Left,
    Right,
    // Row zones.
    Digit,
    Top,
    Home,
    Bottom,
};

// The upstream spelling, "leftIndex" and so on.
QString zoneId(Zone zone);
std::optional<Zone> zoneFromId(const QString &id);

// `Character` in types.ts: what one key produces at one shift level.
struct Character {
    enum class Kind { None, CodePoint, Dead, Special, Ligature };
    Kind kind = Kind::None;
    CodePoint codePoint = 0; // The code point, or the dead or special one.
    QString ligature;

    bool operator==(const Character &other) const {
        return kind == other.kind && codePoint == other.codePoint && ligature == other.ligature;
    }
};

// Up to four levels: base, shift, altgr, altgr+shift.
using Characters = std::array<Character, 4>;
// Ordered as upstream: the order decides which combo wins a tie.
using CharacterDict = std::vector<std::pair<QString, Characters>>;

// `LabelShape` in types.ts.
struct LabelShape {
    QString text;
    double x = 10, y = 20;
    char horizontal = 's'; // start, middle, end
    char vertical = 'm';   // bottom, middle, top
};

// An entry of `GeometryDict`: one key cap, in key units.
struct KeyGeometry {
    QString id;
    double x = 0, y = 0, w = 1, h = 1;
    std::vector<LabelShape> labels;
    QString shape; // SVG path in pixels at 40 per unit, empty for a plain rectangle.
    std::vector<Zone> zones;
    bool homing = false;
};
using GeometryDict = std::vector<KeyGeometry>;

// `ZoneMod` in geometry.ts: an alternative assignment of keys to fingers.
class ZoneMod {
public:
    QString id;
    QString name;
    QHash<QString, std::vector<Zone>> mod;

    static const std::vector<ZoneMod> &all();
    static const ZoneMod &standard();
    static const ZoneMod *find(const QString &id);
    // The mods of the angle layouts, which `Layout::mod` selects.
    static const QHash<QString, std::vector<Zone>> &angle();
    static const QHash<QString, std::vector<Zone>> &angleWide();
};

// `Geometry` in geometry.ts: a physical keyboard shape.
class Geometry {
public:
    enum class Form { Staggered, Matrix };

    QString id;
    QString name;
    Form form = Form::Staggered;
    std::vector<const ZoneMod *> zones;
    GeometryDict dict;

    bool hasZones(const ZoneMod *mod) const;
    static const std::vector<Geometry> &all();
    static const Geometry *find(const QString &id);
    static const Geometry &ansi101();
    static const Geometry &matrix();
    // `Geometry.first`: the first of the list, ANSI 101 if it is empty.
    static const Geometry &first(const std::vector<const Geometry *> &items);
};

// `Layout` in layout.ts, without the custom layout.
class Layout {
public:
    // Which zone mod `mod` applies to a staggered geometry.
    enum class Mod { None, Angle, AngleWide };

    QString id;
    int xid = 0;
    // As upstream: a name like "{US}" stands for a region to be localized.
    QString name;
    QString family;
    Language language;
    // Whether the layout is meant to be emulated, see KeyEmulator.
    bool emulate = false;
    std::vector<const Geometry *> geometries;
    Mod mod = Mod::None;
    CharacterDict characters;

    bool hasGeometry(const Geometry *geometry) const;
    // `layout.mod(geometry, dict)`: the geometry's keys with the layout's zones.
    GeometryDict applyMod(const Geometry &geometry, const GeometryDict &dict) const;

    // `Layout.ALL`, in upstream order.
    static const std::vector<Layout> &all();
    static const Layout &enUs();
    // `Layout.custom(language)` for English: the stand-in the custom layout
    // designer shows its characters on. It is not in `all()`.
    static const Layout &custom();
    static const Layout *find(const QString &id);
    static const Layout *findByXid(int xid);
    // `Layout.findLayout`: the layout for a locale such as "de_CH" or "fr".
    static const Layout *findForLocale(const QString &localeId);
    // `Layout.selectableLayouts`: layouts of the language's script, those of
    // the language itself first.
    static std::vector<const Layout *> selectable(const Language &language);
    // `Layout.selectLayout`: the first selectable layout.
    static const Layout &select(const Language &language);
};

// `remapZones` in mod.ts.
GeometryDict remapZones(const GeometryDict &dict, const QHash<QString, std::vector<Zone>> &mod);
