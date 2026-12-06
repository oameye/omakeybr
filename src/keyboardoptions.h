#pragma once

#include <QString>

#include <vector>

#include "keyboard.h"

// `Emulation` in keybr-keyboard/lib/settings.ts, the values of the
// "keyboard.emulation" setting.
enum class Emulation {
    // No emulation.
    None = 0,
    // The physical key locations are right, the character codes are fixed.
    Forward = 1,
    // The character codes are right, the physical key locations are fixed; it
    // undoes a layout emulated in hardware.
    Reverse = 2,
};

// An unknown value gives upstream's default, Forward.
Emulation emulationFromInt(int value);

// `KeyboardOptions` in settings.ts: a language, a layout, a geometry and a
// zone mod that fit each other. Every `with` function keeps the invariant by
// refusing a choice that does not fit, as upstream does.
class KeyboardOptions {
public:
    // English, US layout, ANSI 101, standard zones.
    static KeyboardOptions defaults();
    // `KeyboardOptions.from(settings)` with the ids of "keyboard.language",
    // "keyboard.layout", "keyboard.geometry" and "keyboard.zones". An unknown
    // or empty id leaves the default of that setting.
    static KeyboardOptions fromIds(const QString &language, const QString &layout, const QString &geometry,
                                   const QString &zones);

    const Language &language() const { return m_language; }
    const Layout &layout() const { return *m_layout; }
    const Geometry &geometry() const { return *m_geometry; }
    const ZoneMod &zones() const { return *m_zones; }

    std::vector<Language> selectableLanguages() const;
    std::vector<const Layout *> selectableLayouts() const;
    std::vector<const Geometry *> selectableGeometries() const;
    // Empty for a layout that brings its own zones.
    std::vector<const ZoneMod *> selectableZones() const;

    KeyboardOptions withLanguage(const Language &language) const;
    KeyboardOptions withLayout(const Layout &layout) const;
    KeyboardOptions withGeometry(const Geometry &geometry) const;
    KeyboardOptions withZones(const ZoneMod &zones) const;

    // `loadKeyboard(options)`.
    Keyboard keyboard() const;

private:
    KeyboardOptions(Language language, const Layout *layout, const Geometry *geometry, const ZoneMod *zones)
        : m_language(std::move(language)), m_layout(layout), m_geometry(geometry), m_zones(zones) {}

    Language m_language;
    const Layout *m_layout;
    const Geometry *m_geometry;
    const ZoneMod *m_zones;
};
