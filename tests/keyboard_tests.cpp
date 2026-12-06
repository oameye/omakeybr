#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QtTest>

#include <algorithm>
#include <memory>

#include "appcontext.h"
#include "keyboard.h"
#include "keyboardoptions.h"
#include "keyboardview.h"
#include "keyemulator.h"
#include "layout.h"
#include "phoneticmodel.h"
#include "scancodes.h"

namespace {

QJsonObject fixtures() {
    QFile file(QFINDTESTDATA("fixtures/keyboard.json"));
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// Collects Qt's warnings while it lives, so a test can demand there were none.
class WarningCatcher {
public:
    WarningCatcher() { s_messages = &m_messages; s_previous = qInstallMessageHandler(handler); }
    ~WarningCatcher() {
        qInstallMessageHandler(s_previous);
        s_messages = nullptr;
    }
    QStringList messages() const { return m_messages; }

private:
    static void handler(QtMsgType type, const QMessageLogContext &, const QString &message) {
        if (type != QtDebugMsg && type != QtInfoMsg && s_messages != nullptr)
            s_messages->append(message);
    }
    QStringList m_messages;
    static inline QStringList *s_messages = nullptr;
    static inline QtMessageHandler s_previous = nullptr;
};

unsigned scan(const char *code) { return ScanCodes::nativeScanCodeFromCode(QString::fromLatin1(code)); }

CodePoint codePointOf(const Keyboard &keyboard, const char *id, KeyModifier modifier) {
    const KeyCharacters *characters = keyboard.getCharacters(QString::fromLatin1(id));
    if (characters == nullptr)
        return 0;
    return characters->codePoint(modifier).value_or(0);
}

QImage render(KeyboardView &view, int width = 800) {
    view.setWidth(width);
    view.setHeight(view.implicitHeight());
    QImage image(width, qMax(1, static_cast<int>(view.implicitHeight())), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::black);
    QPainter painter(&image);
    view.paint(&painter);
    return image;
}

KeyCombo comboOf(const Keyboard &keyboard, CodePoint codePoint) {
    const KeyCombo *combo = keyboard.getCombo(codePoint);
    return combo != nullptr ? *combo : KeyCombo();
}

} // namespace

class KeyboardTests : public QObject {
    Q_OBJECT

private slots:
    void fixturesArePresent() { QVERIFY2(!fixtures().isEmpty(), "tests/fixtures/keyboard.json is missing; run scripts/make-fixtures"); }

    void languagesFollowUpstream() {
        QCOMPARE(Language::all().size(), size_t(33));
        QVERIFY2(Language::known().size() == 34, "Japanese is defined upstream but not offered");
        QCOMPARE(Language::find("ar")->direction(), QString("rtl"));
        QCOMPARE(Language::find("ru")->script(), QString("cyrillic"));
        QCOMPARE(Language::find("de")->script(), QString("latin"));
        QVERIFY(!Language::find("xx"));
        QCOMPARE(Language::find("en")->alphabet().size(), size_t(26));
        QVERIFY(Language{"de"}.test("Straße"));
        QVERIFY(!Language{"de"}.test("cafe1"));
        QVERIFY(Language{"ru"}.includes(0x0430) && !Language{"ru"}.includes('a'));
        QCOMPARE(Language{"de"}.letterName(0x00df), QString::fromUtf8("ẞ"));
        QCOMPARE(Language{"tr"}.letterName('i'), QString::fromUtf8("İ"));
        QCOMPARE(Language{"he"}.letterName(0x05d0), QString::fromUtf8("א"));
        QCOMPARE(Language{"ar"}.letterName(0x0628), toQString(Word{0x200c, 0x0628}));
        QCOMPARE(Language{"en"}.capitalCase("hELLO"), QString("Hello"));
        QCOMPARE(Language{"en"}.exampleText(), QString("Eat more apples and oranges."));
    }

    void everyLayoutAndGeometryLoads() {
        QVERIFY(Layout::all().size() >= 98);
        QCOMPARE(Geometry::all().size(), size_t(11));
        for (const Layout &layout : Layout::all()) {
            QVERIFY2(!layout.characters.empty(), qPrintable(layout.id));
            QVERIFY2(!layout.geometries.empty(), qPrintable(layout.id));
            QVERIFY2(Layout::findByXid(layout.xid) == &layout, qPrintable(layout.id));
            for (const Geometry *geometry : layout.geometries) {
                const Keyboard keyboard = Keyboard::load(layout, geometry);
                QVERIFY2(!keyboard.shapes().empty(), qPrintable(layout.id + "/" + geometry->id));
                QVERIFY2(keyboard.getCodePoints().size() > 20, qPrintable(layout.id + "/" + geometry->id));
                // Every typing key of the layout sits on the geometry, or the key could not be drawn.
                const bool matrix = geometry->form == Geometry::Form::Matrix;
                if (!matrix && geometry->id.startsWith("ansi")) {
                    QVERIFY2(keyboard.getShape("KeyA") != nullptr, qPrintable(layout.id));
                }
            }
            for (const ZoneMod &zones : ZoneMod::all()) {
                for (const Geometry *geometry : layout.geometries) {
                    if (geometry->hasZones(&zones))
                        QVERIFY(!Keyboard::load(layout, geometry, &zones).shapes().empty());
                }
            }
        }
        for (const Geometry &geometry : Geometry::all())
            QVERIFY2(!geometry.dict.empty(), qPrintable(geometry.id));
    }

    void knownCharacters() {
        using M = KeyModifier;
        const Keyboard us = Keyboard::load(*Layout::find("en-us"));
        QCOMPARE(codePointOf(us, "KeyQ", M::None), CodePoint('q'));
        QCOMPARE(codePointOf(us, "KeyQ", M::Shift), CodePoint('Q'));
        QCOMPARE(codePointOf(us, "Digit2", M::Shift), CodePoint('@'));
        QCOMPARE(codePointOf(us, "Space", M::None), CodePoint(' '));
        // A level the key lacks falls back to the lower ones.
        QCOMPARE(codePointOf(us, "KeyQ", M::ShiftAlt), CodePoint('Q'));

        const Keyboard de = Keyboard::load(*Layout::find("de-de"));
        QCOMPARE(codePointOf(de, "KeyZ", M::None), CodePoint('y'));
        QCOMPARE(codePointOf(de, "KeyY", M::None), CodePoint('z'));
        QCOMPARE(codePointOf(de, "Digit2", M::Shift), CodePoint(0x22));
        QCOMPARE(codePointOf(de, "KeyQ", M::Alt), CodePoint('@'));
        QCOMPARE(codePointOf(de, "KeyE", M::Alt), CodePoint(0x20ac));
        // The dead acute accent is not a code point, but it composes.
        QVERIFY(de.getCharacters("Equal")->a.kind == Character::Kind::Dead);
        QVERIFY(!de.getCharacters("Equal")->codePoint(M::None));
        const KeyCombo e_acute = comboOf(de, 0x00e9);
        QCOMPARE(e_acute.id, QString("KeyE"));
        QVERIFY(e_acute.prefix && e_acute.prefix->id == "Equal" && e_acute.prefix->codePoint == 0x0301);

        const Keyboard fr = Keyboard::load(*Layout::find("fr-fr"));
        QCOMPARE(codePointOf(fr, "KeyQ", M::None), CodePoint('a'));
        QCOMPARE(codePointOf(fr, "KeyA", M::None), CodePoint('q'));
        QCOMPARE(codePointOf(fr, "Semicolon", M::None), CodePoint('m'));
        QCOMPARE(codePointOf(fr, "Digit1", M::None), CodePoint('&'));
        QCOMPARE(codePointOf(fr, "Digit1", M::Shift), CodePoint('1'));

        const Keyboard ru = Keyboard::load(*Layout::find("ru-ru"));
        QCOMPARE(codePointOf(ru, "KeyF", M::None), CodePoint(0x0430));
        QCOMPARE(codePointOf(ru, "KeyA", M::Shift), CodePoint(0x0424));
        QCOMPARE(ru.layout().language.id, QString("ru"));

        const Keyboard dvorak = Keyboard::load(*Layout::find("en-dvorak"));
        QCOMPARE(codePointOf(dvorak, "KeyS", M::None), CodePoint('o'));
        QCOMPARE(codePointOf(dvorak, "KeyQ", M::Shift), CodePoint(0x22));

        const Keyboard colemak = Keyboard::load(*Layout::find("en-colemak"));
        QCOMPARE(codePointOf(colemak, "KeyS", M::None), CodePoint('r'));
        QCOMPARE(codePointOf(colemak, "KeyK", M::None), CodePoint('e'));
        // The combo of a code point is the cheapest way to type it.
        QCOMPARE(comboOf(colemak, 'E').modifier, M::Shift);
        QCOMPARE(comboOf(colemak, 'e').complexity, 1);
    }

    // Upstream's keyboard.test.ts "data".
    void keyboardMatchesUpstreamUnitTest() {
        const auto cp = [](CodePoint c) {
            Character ch;
            ch.kind = Character::Kind::CodePoint;
            ch.codePoint = c;
            return ch;
        };
        const auto kind = [](Character::Kind k, CodePoint c, const QString &ligature = {}) {
            Character ch;
            ch.kind = k;
            ch.codePoint = c;
            ch.ligature = ligature;
            return ch;
        };
        CharacterDict characters;
        characters.push_back({"KeyA", {cp('a'), cp('A'), cp('b'), cp('B')}});
        characters.push_back({"KeyB", {kind(Character::Kind::Special, 'a'), kind(Character::Kind::Special, 'b'),
                                       kind(Character::Kind::Ligature, 0, "XX"), kind(Character::Kind::Ligature, 0, "YY")}});
        characters.push_back({"Equal", {kind(Character::Kind::Dead, 0x0301), kind(Character::Kind::Dead, 0x0300),
                                        kind(Character::Kind::Dead, '*'), kind(Character::Kind::Dead, '*')}});
        const auto geometry = [](const char *id, std::vector<Zone> zones) {
            KeyGeometry key;
            key.id = id;
            key.zones = std::move(zones);
            return key;
        };
        const GeometryDict dict = {geometry("KeyA", {Zone::LeftIndex, Zone::Left}),
                                   geometry("KeyB", {Zone::LeftIndex, Zone::Left}),
                                   geometry("Equal", {Zone::RightIndex, Zone::Right})};
        const Keyboard keyboard(&Layout::enUs(), &Geometry::ansi101(), characters, dict);

        const auto list = [&](ZoneFilter filter) { return keyboard.getCodePoints(filter).codePoints(); };
        using V = std::vector<CodePoint>;
        QCOMPARE(list({}), (V{'A', 'B', 'a', 'b', 0xc0, 0xc1, 0xe0, 0xe1}));
        QCOMPARE(list({std::nullopt, false, true, true}), (V{'A', 'B', 'a', 'b'}));
        QCOMPARE(list({std::nullopt, false, true, false}), (V{'A', 'a'}));
        QCOMPARE(list({std::nullopt, false, false, true}), (V{'a', 'b'}));
        QCOMPARE(list({std::nullopt, false, false, false}), (V{'a'}));
        QCOMPARE(list({std::vector<Zone>{Zone::Left}, false, false, false}), (V{'a'}));
        QCOMPARE(list({std::vector<Zone>{Zone::Right}, true, true, true}), (V{}));

        const KeyCombo grave(0x0300, "Equal", KeyModifier::Shift);
        const KeyCombo agrave = comboOf(keyboard, 0xe0);
        QCOMPARE(agrave.id, QString("KeyA"));
        QCOMPARE(agrave.modifier, KeyModifier::None);
        QVERIFY(agrave.prefix && agrave.prefix->codePoint == grave.codePoint && agrave.prefix->modifier == grave.modifier);
        QCOMPARE(agrave.complexity, 3);
        QVERIFY(agrave.shift && !agrave.alt);
        QCOMPARE(comboOf(keyboard, 'B').modifier, KeyModifier::ShiftAlt);
        QCOMPARE(comboOf(keyboard, 'B').complexity, 3);
        QVERIFY(!keyboard.getCombo('*'));
        QVERIFY(keyboard.getCharacters("KeyB")->valid());
        QVERIFY(KeyCharacters::isSpecial(keyboard.getCharacters("KeyB")->a));
        QVERIFY(KeyCharacters::isLigature(keyboard.getCharacters("KeyB")->c));
        // Neither special nor ligature keys type anything.
        QVERIFY(!keyboard.getCharacters("KeyB")->codePoint(KeyModifier::None));
        QVERIFY(!keyboard.getCharacters("KeyB")->codePoint(KeyModifier::ShiftAlt));
    }

    void codePointsAndWeightsMatchUpstream() {
        const QJsonObject layouts = fixtures()["layouts"].toObject();
        QCOMPARE(layouts.size(), static_cast<int>(Layout::all().size()));
        for (const Layout &layout : Layout::all()) {
            const QJsonObject expected = layouts[layout.id].toObject();
            QVERIFY2(!expected.isEmpty(), qPrintable(layout.id));
            const Keyboard keyboard = Keyboard::load(layout);
            const auto toList = [](const QJsonArray &array) {
                std::vector<CodePoint> out;
                for (const QJsonValue &v : array)
                    out.push_back(static_cast<CodePoint>(v.toInt()));
                return out;
            };

            const WeightedCodePointSet all = keyboard.getCodePoints();
            QVERIFY2(all.codePoints() == toList(expected["all"]["codePoints"].toArray()), qPrintable(layout.id));
            QHash<CodePoint, int> weights;
            for (const QJsonValue &w : expected["all"]["weights"].toArray())
                weights.insert(static_cast<CodePoint>(w.toArray().at(0).toInt()), w.toArray().at(1).toInt());
            for (const CodePoint c : all.codePoints())
                QVERIFY2(all.weight(c) == weights.value(c, 1000), qPrintable(layout.id + " U+" + QString::number(c, 16)));
            QVERIFY2(keyboard.getCodePoints({std::nullopt, false, false, false}).codePoints() ==
                         toList(expected["plain"].toArray()),
                     qPrintable(layout.id));
            QVERIFY2(keyboard.getCodePoints({std::nullopt, false, true, true}).codePoints() ==
                         toList(expected["noDead"].toArray()),
                     qPrintable(layout.id));
            QVERIFY2(keyboard.exampleLetters() == toList(expected["exampleLetters"].toArray()), qPrintable(layout.id));
        }
        // A few weights by hand: the home row weighs 1, the top row 2, the rest 1000.
        const Keyboard us = Keyboard::load(Layout::enUs());
        const WeightedCodePointSet set = us.getCodePoints();
        QCOMPARE(set.weight('a'), 1);
        QCOMPARE(set.weight('e'), 2);
        QCOMPARE(set.weight('z'), 1000);
        QCOMPARE(set.weight('1'), 1000);
        QVERIFY(set.has('~') && !set.has(0x00e9));
    }

    void combosMatchUpstreamInOrder() {
        const QJsonObject layouts = fixtures()["layouts"].toObject();
        int checked = 0;
        for (const Layout &layout : Layout::all()) {
            const QJsonValue combos = layouts[layout.id].toObject()["combos"];
            if (!combos.isArray())
                continue;
            ++checked;
            const Keyboard keyboard = Keyboard::load(layout);
            const QJsonArray expected = combos.toArray();
            QVERIFY2(static_cast<int>(keyboard.combos().size()) == expected.size(), qPrintable(layout.id));
            for (int i = 0; i < expected.size(); ++i) {
                const QJsonArray row = expected.at(i).toArray();
                const KeyCombo &combo = keyboard.combos()[static_cast<size_t>(i)];
                const QString where = layout.id + " #" + QString::number(i);
                QVERIFY2(combo.codePoint == static_cast<CodePoint>(row.at(0).toInt()), qPrintable(where));
                QVERIFY2(combo.id == row.at(1).toString(), qPrintable(where));
                QVERIFY2(static_cast<int>(combo.modifier) == row.at(2).toInt(), qPrintable(where));
                const QJsonArray prefix = row.at(3).toArray();
                QVERIFY2(combo.prefix.operator bool() == !prefix.isEmpty(), qPrintable(where));
                if (combo.prefix) {
                    QVERIFY2(combo.prefix->codePoint == static_cast<CodePoint>(prefix.at(0).toInt()), qPrintable(where));
                    QVERIFY2(combo.prefix->id == prefix.at(1).toString(), qPrintable(where));
                }
            }
        }
        QVERIFY(checked >= 8);
    }

    void zonesAndModsMatchUpstream() {
        const QJsonObject zones = fixtures()["zones"].toObject();
        QCOMPARE(zones.size(), 5);
        for (auto it = zones.begin(); it != zones.end(); ++it) {
            const QStringList parts = it.key().split('/');
            const Layout *layout = Layout::find(parts[0]);
            QVERIFY(layout != nullptr);
            const KeyboardOptions options = KeyboardOptions::defaults()
                                                .withLayout(*layout)
                                                .withGeometry(*Geometry::find(parts[1]))
                                                .withZones(*ZoneMod::find(parts[2]));
            const Keyboard keyboard = options.keyboard();
            const QJsonArray expected = it.value().toArray();
            QCOMPARE(static_cast<int>(keyboard.shapes().size()), expected.size());
            for (int i = 0; i < expected.size(); ++i) {
                const QJsonArray row = expected.at(i).toArray();
                const KeyShape &shape = keyboard.shapes()[static_cast<size_t>(i)];
                const QString where = it.key() + " " + shape.id;
                QVERIFY2(shape.id == row.at(0).toString(), qPrintable(where));
                QVERIFY2(shape.x == row.at(1).toDouble() && shape.y == row.at(2).toDouble(), qPrintable(where));
                QVERIFY2(shape.w == row.at(3).toDouble() && shape.h == row.at(4).toDouble(), qPrintable(where));
                QStringList zoneIds;
                for (const Zone z : shape.zones)
                    zoneIds << zoneId(z);
                QVERIFY2(zoneIds.join(' ') == row.at(5).toString(), qPrintable(where));
                const auto name = [](std::optional<Zone> z) { return z ? zoneId(*z) : QString(); };
                QVERIFY2(name(shape.finger) == row.at(6).toString(), qPrintable(where));
                QVERIFY2(name(shape.hand) == row.at(7).toString(), qPrintable(where));
                QVERIFY2(name(shape.row) == row.at(8).toString(), qPrintable(where));
            }
        }
    }

    void optionsFollowUpstreamRules() {
        const KeyboardOptions d = KeyboardOptions::defaults();
        QCOMPARE(d.language().id, QString("en"));
        QCOMPARE(d.layout().id, QString("en-us"));
        QCOMPARE(d.geometry().id, QString("ansi101"));
        QCOMPARE(d.zones().id, QString("standard"));

        const QJsonObject selection = fixtures()["selection"].toObject();
        for (const Language &language : Language::all()) {
            const KeyboardOptions options = d.withLanguage(language);
            const QJsonObject expected = selection[language.id].toObject();
            QCOMPARE(options.layout().id, expected["selected"].toString());
            QStringList ids;
            for (const Layout *layout : options.selectableLayouts())
                ids << layout->id;
            QCOMPARE(ids, expected["layouts"].toVariant().toStringList());
        }

        // A layout of another script is refused.
        QCOMPARE(d.withLayout(*Layout::find("ru-ru")).layout().id, QString("en-us"));
        QCOMPARE(d.withLayout(*Layout::find("de-de")).layout().id, QString("de-de"));
        // A geometry the layout lacks is refused, one it has is taken.
        QCOMPARE(d.withGeometry(Geometry::matrix()).geometry().id, QString("matrix"));
        const KeyboardOptions iso = d.withLayout(*Layout::find("en-colemak-dh-iso"));
        QCOMPARE(iso.geometry().id, QString("iso102"));
        QCOMPARE(iso.withGeometry(*Geometry::find("jp106")).geometry().id, QString("iso102"));
        // Zones: selectable only for a layout without a mod of its own.
        QCOMPARE(d.selectableZones().size(), size_t(2));
        QVERIFY(iso.selectableZones().empty());
        QCOMPARE(d.withZones(*ZoneMod::find("symmetric")).zones().id, QString("symmetric"));
        QCOMPARE(iso.withZones(*ZoneMod::find("symmetric")).zones().id, QString("standard"));

        const KeyboardOptions fromIds = KeyboardOptions::fromIds("ru", "ru-ru", "iso102", "symmetric");
        QCOMPARE(fromIds.language().id, QString("ru"));
        QCOMPARE(fromIds.layout().id, QString("ru-ru"));
        QCOMPARE(fromIds.geometry().id, QString("iso102"));
        QCOMPARE(fromIds.zones().id, QString("symmetric"));
        QCOMPARE(fromIds.keyboard().layout().id, QString("ru-ru"));
        const KeyboardOptions fallback = KeyboardOptions::fromIds("", "nonsense", "", "");
        QCOMPARE(fallback.layout().id, QString("en-us"));

        QCOMPARE(emulationFromInt(0), Emulation::None);
        QCOMPARE(emulationFromInt(1), Emulation::Forward);
        QCOMPARE(emulationFromInt(2), Emulation::Reverse);
        QCOMPARE(emulationFromInt(9), Emulation::Forward);

        QCOMPARE(Layout::findForLocale("de_CH")->id, QString("de-ch"));
        QCOMPARE(Layout::findForLocale("fr-CA")->id, QString("fr-ca"));
        QCOMPARE(Layout::findForLocale("ru_RU.UTF-8")->id, QString("ru-ru"));
        QVERIFY(Layout::findForLocale("de")->id.startsWith("de-"));
        QVERIFY(!Layout::findForLocale("zz"));
    }

    void scanCodesMapBothWays() {
        // Qt reports the XKB keycode, evdev plus 8: KEY_A is 30, so 38.
        QCOMPARE(ScanCodes::codeFromNativeScanCode(38), QString("KeyA"));
        QCOMPARE(scan("KeyA"), 38u);
        QCOMPARE(ScanCodes::codeFromNativeScanCode(10), QString("Digit1"));
        QCOMPARE(ScanCodes::codeFromNativeScanCode(65), QString("Space"));
        QCOMPARE(ScanCodes::codeFromNativeScanCode(49), QString("Backquote"));
        QCOMPARE(ScanCodes::codeFromNativeScanCode(94), QString("IntlBackslash"));
        QCOMPARE(ScanCodes::codeFromNativeScanCode(36), QString("Enter"));
        QCOMPARE(ScanCodes::codeFromNativeScanCode(50), QString("ShiftLeft"));
        QCOMPARE(ScanCodes::codeFromNativeScanCode(108), QString("AltRight"));
        QCOMPARE(ScanCodes::codeFromNativeScanCode(0), QString());
        QCOMPARE(ScanCodes::codeFromNativeScanCode(7), QString());
        QCOMPARE(ScanCodes::codeFromNativeScanCode(9999), QString());
        QCOMPARE(scan("Nonsense"), 0u);
        // The typing area follows the keyboard rows.
        const QString rows[] = {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
        const unsigned first[] = {24, 38, 52};
        for (int r = 0; r < 3; ++r) {
            for (int i = 0; i < rows[r].size(); ++i)
                QCOMPARE(ScanCodes::codeFromNativeScanCode(first[r] + static_cast<unsigned>(i)), "Key" + QString(rows[r][i]));
        }
        // Every key a geometry draws, but the thumb clusters of ergonomic boards, has a scan code
        // and returns by the same name.
        for (const Geometry &geometry : Geometry::all()) {
            for (const KeyGeometry &key : geometry.dict) {
                if (key.id.startsWith("ThumbCluster"))
                    continue;
                const unsigned code = ScanCodes::nativeScanCodeFromCode(key.id);
                QVERIFY2(code != 0, qPrintable(geometry.id + " " + key.id));
                QCOMPARE(ScanCodes::codeFromNativeScanCode(code), key.id);
            }
        }
        // And every key a layout types, bar those thumb clusters.
        for (const Layout &layout : Layout::all()) {
            for (const auto &entry : layout.characters) {
                if (entry.first.startsWith("ThumbCluster"))
                    continue;
                QVERIFY2(ScanCodes::nativeScanCodeFromCode(entry.first) != 0, qPrintable(layout.id + " " + entry.first));
            }
        }
    }

    void forwardEmulationUsesTheLayoutTable() {
        const Keyboard dvorak = Keyboard::load(*Layout::find("en-dvorak"));
        const KeyEmulator emulator(&dvorak, Emulation::Forward);
        QCOMPARE(emulator.mode(), Emulation::Forward);
        // The OS says "s" for the physical S key, the layout says "o".
        QCOMPARE(emulator.translate(scan("KeyS"), {}, "s"), std::optional<CodePoint>('o'));
        QCOMPARE(emulator.translate(scan("KeyS"), Qt::ShiftModifier, "S"), std::optional<CodePoint>('O'));
        QCOMPARE(emulator.translate(scan("KeyQ"), Qt::ShiftModifier, "Q"), std::optional<CodePoint>(0x22));
        QCOMPARE(emulator.process(scan("KeyS"), {}, "s").code, QString("KeyS"));
        // Shortcuts type nothing; AltGr is not one.
        QVERIFY(!emulator.translate(scan("KeyS"), Qt::ControlModifier, "\x13"));
        QVERIFY(!emulator.translate(scan("KeyS"), Qt::AltModifier, "s"));
        QVERIFY(!emulator.translate(scan("KeyS"), Qt::MetaModifier, "s"));
        // A key the layout does not define types nothing, as upstream.
        QVERIFY(!emulator.translate(scan("Enter"), {}, "\r"));
        QVERIFY(!emulator.translate(scan("ShiftLeft"), Qt::ShiftModifier, ""));
        QVERIFY(!emulator.translate(0, {}, "x"));

        const Keyboard russian = Keyboard::load(*Layout::find("ru-ru"));
        const KeyEmulator ru(&russian, Emulation::Forward);
        QCOMPARE(ru.translate(scan("KeyF"), {}, "f"), std::optional<CodePoint>(0x0430));

        // AltGr picks the third level, and Shift+AltGr the fourth.
        const Keyboard latvian = Keyboard::load(*Layout::find("lv-lv"));
        const KeyEmulator lv(&latvian, Emulation::Forward);
        QCOMPARE(lv.translate(scan("KeyQ"), {}, "q"), std::optional<CodePoint>(0x016b));
        QCOMPARE(lv.translate(scan("KeyQ"), Qt::GroupSwitchModifier, "q"), std::optional<CodePoint>('q'));
        QCOMPARE(lv.translate(scan("KeyQ"), Qt::GroupSwitchModifier | Qt::ShiftModifier, "Q"), std::optional<CodePoint>('Q'));
    }

    void reverseAndNoneEmulation() {
        const Keyboard dvorak = Keyboard::load(*Layout::find("en-dvorak"));
        // The hardware sent the QWERTY location of the letter, and the OS typed "o":
        // the layout's own key for "o" is KeyS.
        const KeyEmulator reverse(&dvorak, Emulation::Reverse);
        const KeyEmulator::Result result = reverse.process(scan("KeyL"), {}, "o");
        QCOMPARE(result.code, QString("KeyS"));
        QCOMPARE(result.codePoint, std::optional<CodePoint>('o'));
        QCOMPARE(reverse.process(scan("KeyL"), Qt::ShiftModifier, "O").code, QString("KeyS"));
        // A character the layout cannot type leaves the key alone.
        QCOMPARE(reverse.process(scan("KeyL"), {}, QString(QChar(0x00e9))).code, QString("KeyL"));
        QVERIFY(!reverse.translate(scan("Enter"), {}, "\r"));
        QVERIFY(!reverse.translate(scan("KeyL"), Qt::ControlModifier, "o"));

        const KeyEmulator none(&dvorak, Emulation::None);
        QCOMPARE(none.translate(scan("KeyS"), {}, "s"), std::optional<CodePoint>('s'));
        QCOMPARE(none.process(scan("KeyS"), {}, "s").code, QString("KeyS"));

        // The US layout is never emulated, whatever the setting.
        const Keyboard us = Keyboard::load(Layout::enUs());
        const KeyEmulator forwardUs(&us, Emulation::Forward);
        QCOMPARE(forwardUs.mode(), Emulation::None);
        QCOMPARE(forwardUs.translate(scan("KeyS"), {}, "x"), std::optional<CodePoint>('x'));
        QVERIFY(!forwardUs.translate(scan("KeyS"), {}, ""));
    }

    void keyboardViewPaintsWithoutWarnings() {
        WarningCatcher warnings;
        KeyboardView view;
        const QImage plain = render(view);
        QVERIFY(plain.height() > 200);
        // The frame and the keys leave several colors.
        QSet<QRgb> colors;
        for (int y = 0; y < plain.height(); y += 3)
            for (int x = 0; x < plain.width(); x += 3)
                colors.insert(plain.pixel(x, y));
        QVERIFY(colors.size() > 3);

        // It scales to its width and keeps its proportions.
        view.setWidth(400);
        const qreal ratio = view.frameSize().width() / view.frameSize().height();
        QVERIFY(qAbs(view.implicitHeight() * ratio - 400) < 1);

        // Depressed keys, the next key, zones and a heatmap each change the picture.
        view.setDepressedKeys({"KeyA"});
        const QImage depressed = render(view);
        QVERIFY(depressed != plain);
        view.setDepressedKeys({});
        QCOMPARE(render(view), plain);
        // The pointer rings show after `pointerDelay` and grow over half a second.
        view.setProperty("pointerDelay", 0);
        view.setNextCodePoint('A'); // Shift on the right hand, A on the left.
        QCOMPARE(render(view), plain);
        QTest::qWait(700);
        const QImage next = render(view);
        QVERIFY(next != plain);
        QVERIFY(view.keyboard().getCombo('A') != nullptr);
        view.setNextCodePoint(0);
        view.setShowZones(true);
        view.setZoneColors({QColor("red"), QColor("green"), QColor("blue"), QColor("yellow"), QColor("cyan"), QColor("magenta")});
        const QImage zones = render(view);
        QVERIFY(zones != plain);
        view.setShowZones(false);
        view.setHeatmap({{"a", 1.0}, {"e", 0.4}, {"233", 0.2}, {" ", 1.0}});
        QVERIFY(render(view) != plain);
        view.setHeatmap({});
        QCOMPARE(render(view), plain);

        QVERIFY2(warnings.messages().isEmpty(), qPrintable(warnings.messages().join('\n')));
    }

    void keyboardViewDrawsEveryLayoutAndGeometry() {
        WarningCatcher warnings;
        KeyboardView view;
        for (const Layout &layout : Layout::all()) {
            view.setLayoutId(layout.id);
            for (const Geometry *geometry : layout.geometries) {
                view.setGeometryId(geometry->id);
                QCOMPARE(view.keyboard().layout().id, layout.id);
                QCOMPARE(view.keyboard().geometry().id, geometry->id);
                const QImage image = render(view, 600);
                QVERIFY2(image.height() > 100, qPrintable(layout.id + "/" + geometry->id));
            }
        }
        // An id that does not fit falls back instead of failing.
        view.setLayoutId("en-colemak-dh-iso");
        view.setGeometryId("ansi101");
        QCOMPARE(view.keyboard().geometry().id, QString("iso102"));
        view.setLayoutId("no-such-layout");
        QCOMPARE(view.keyboard().layout().id, QString("en-us"));
        QVERIFY2(warnings.messages().isEmpty(), qPrintable(warnings.messages().join('\n')));
    }

    void keyboardViewWorksFromQml() {
        WarningCatcher warnings;
        AppContext::registerQmlTypes();
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(R"qml(
            import QtQuick
            import Omakeybr 1.0
            KeyboardView {
                width: 500
                height: implicitHeight
                layoutId: "de-de"
                geometryId: "iso102"
                depressedKeys: ["KeyZ", "ShiftLeft"]
                nextCodePoint: 0x20ac
                showZones: true
                zoneColors: ["red", "green", "blue", "yellow", "cyan", "magenta"]
                heatmap: ({ "e": 0.8 })
                keyColor: "darkgray"
                heatmapColor: Qt.rgba(1, 0, 0, 0.5)
            }
        )qml", QUrl());
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *view = qobject_cast<KeyboardView *>(object.get());
        QVERIFY(view != nullptr);
        QCOMPARE(view->keyboard().layout().id, QString("de-de"));
        QCOMPARE(view->keyboard().geometry().id, QString("iso102"));
        QCOMPARE(view->depressedKeys(), (QStringList{"KeyZ", "ShiftLeft"}));
        QCOMPARE(view->height(), view->implicitHeight());
        QVERIFY(view->height() > 100);
        const QImage image = render(*view, 500);
        QVERIFY(!image.isNull());
        QVERIFY2(warnings.messages().isEmpty(), qPrintable(warnings.messages().join('\n')));
    }
};

QTEST_MAIN(KeyboardTests)
#include "keyboard_tests.moc"
