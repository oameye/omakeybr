// KeyboardOptions in keybr-keyboard/lib/settings.ts.
#include "keyboardoptions.h"

namespace {

const ZoneMod &firstZones(const Geometry &geometry) {
    return geometry.zones.empty() ? ZoneMod::standard() : *geometry.zones.front();
}

} // namespace

Emulation emulationFromInt(int value) {
    switch (value) {
    case 0:
        return Emulation::None;
    case 2:
        return Emulation::Reverse;
    default:
        return Emulation::Forward;
    }
}

KeyboardOptions KeyboardOptions::defaults() {
    return KeyboardOptions(Language{"en"}, &Layout::enUs(), &Geometry::ansi101(), &ZoneMod::standard());
}

KeyboardOptions KeyboardOptions::fromIds(const QString &language, const QString &layout, const QString &geometry,
                                         const QString &zones) {
    // An unknown id falls back to the setting's default, which is still applied:
    // upstream does the same, and it can change the geometry of a layout.
    const Language lang = Language::find(language).value_or(Language{"en"});
    const Layout *lay = Layout::find(layout);
    const Geometry *geo = Geometry::find(geometry);
    const ZoneMod *zon = ZoneMod::find(zones);
    return defaults()
        .withLanguage(lang)
        .withLayout(lay != nullptr ? *lay : Layout::enUs())
        .withGeometry(geo != nullptr ? *geo : Geometry::ansi101())
        .withZones(zon != nullptr ? *zon : ZoneMod::standard());
}

std::vector<Language> KeyboardOptions::selectableLanguages() const { return Language::all(); }

std::vector<const Layout *> KeyboardOptions::selectableLayouts() const { return Layout::selectable(m_language); }

std::vector<const Geometry *> KeyboardOptions::selectableGeometries() const { return m_layout->geometries; }

std::vector<const ZoneMod *> KeyboardOptions::selectableZones() const {
    if (m_layout->mod != Layout::Mod::None)
        return {};
    return m_geometry->zones;
}

KeyboardOptions KeyboardOptions::withLanguage(const Language &language) const {
    const Layout &layout = Layout::select(language);
    const Geometry &geometry = Geometry::first(layout.geometries);
    return KeyboardOptions(language, &layout, &geometry, &firstZones(geometry));
}

KeyboardOptions KeyboardOptions::withLayout(const Layout &layout) const {
    if (m_language.script() != layout.language.script())
        return *this;
    const Geometry &geometry = Geometry::first(layout.geometries);
    return KeyboardOptions(m_language, &layout, &geometry, &firstZones(geometry));
}

KeyboardOptions KeyboardOptions::withGeometry(const Geometry &geometry) const {
    if (!m_layout->hasGeometry(&geometry))
        return *this;
    return KeyboardOptions(m_language, m_layout, &geometry, &firstZones(geometry));
}

KeyboardOptions KeyboardOptions::withZones(const ZoneMod &zones) const {
    if (m_layout->mod != Layout::Mod::None || !m_geometry->hasZones(&zones))
        return *this;
    return KeyboardOptions(m_language, m_layout, m_geometry, &zones);
}

Keyboard KeyboardOptions::keyboard() const { return Keyboard::load(*m_layout, m_geometry, m_zones); }
