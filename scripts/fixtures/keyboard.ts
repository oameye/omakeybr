// Bundled by scripts/make-fixtures with keybr.com's sources: what upstream's
// Keyboard reports for every layout, for tests/keyboard_tests.cpp.
import { writeFileSync } from "node:fs";
import { Geometry, ZoneMod } from "@keybr/keyboard/lib/geometry.ts";
import { Layout } from "@keybr/keyboard/lib/layout.ts";
import { loadKeyboard } from "@keybr/keyboard/lib/load.ts";
import { Language } from "@keybr/keyboard/lib/language.ts";
import { KeyboardOptions } from "@keybr/keyboard/lib/settings.ts";

const [outPath] = process.argv.slice(2);

const modifierIndex = (m: any) => (m.shift ? 1 : 0) + (m.alt ? 2 : 0);
const comboRow = (c: any): unknown[] => [c.codePoint, c.id, modifierIndex(c.modifier), c.prefix == null ? null : comboRow(c.prefix)];

const describe = (set: any) => {
  const codePoints = [...set] as number[];
  return {
    codePoints,
    // Only the weights that differ from the 1000 default.
    weights: codePoints.filter((c) => set.weight(c) !== 1000).map((c) => [c, set.weight(c)]),
  };
};

const fullCombos = new Set(["en-us", "de-de", "fr-fr", "ru-ru", "en-dvorak", "en-colemak", "fr-bepo", "de-neo-2", "es-es", "en-colemak-dh", "th-th"]);
const layouts: Record<string, unknown> = {};
for (const layout of Layout.ALL) {
  const keyboard = loadKeyboard(layout);
  layouts[layout.id] = {
    all: describe(keyboard.getCodePoints()),
    plain: [...keyboard.getCodePoints({ dead: false, shift: false, alt: false })],
    noDead: [...keyboard.getCodePoints({ dead: false })],
    // Combos in Map order, which decides ties and dead key composition; kept
    // for the layouts the tests name, to stay small.
    combos: fullCombos.has(layout.id) ? [...keyboard.combos.values()].map(comboRow) : null,
    exampleLetters: keyboard.getExampleLetters(),
  };
}

// Selection rules of settings.ts.
const selection: Record<string, unknown> = {};
for (const language of Language.ALL) {
  selection[language.id] = {
    layouts: Layout.selectableLayouts(language).map((l) => l.id),
    selected: Layout.selectLayout(language).id,
  };
}

// Zone mods and layout mods applied to a geometry, as the key zone assignment.
const zones: Record<string, unknown> = {};
for (const [layoutId, geometryId, zoneId] of [
  ["en-us", "ansi101", "symmetric"],
  ["en-us", "iso102", "standard"],
  ["en-colemak-dh", "ansi101", "standard"],
  ["en-colemak-dh-wide", "ansi101", "standard"],
  ["en-colemak-dh", "matrix", "standard"],
] as [string, string, string][]) {
  const options = KeyboardOptions.default()
    .withLayout(Layout.ALL.get(layoutId))
    .withGeometry(Geometry.ALL.get(geometryId))
    .withZones(ZoneMod.ALL.get(zoneId));
  const keyboard = loadKeyboard(options);
  zones[`${layoutId}/${geometryId}/${zoneId}`] = [...keyboard.shapes.values()].map((s) => [s.id, s.x, s.y, s.w, s.h, s.zones.join(" "), s.finger, s.hand, s.row]);
}

writeFileSync(outPath, JSON.stringify({ layouts, selection, zones }));
