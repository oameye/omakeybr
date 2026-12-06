// Bundled and run by scripts/import-keybr.py with keybr.com's sources: dumps
// keybr-keyboard's languages, layouts and geometries to compact JSON.
import { writeFileSync } from "node:fs";
import { Geometry, ZoneMod } from "@keybr/keyboard/lib/geometry.ts";
import { Language } from "@keybr/keyboard/lib/language.ts";
import { Layout } from "@keybr/keyboard/lib/layout.ts";
import { loadKeyboard } from "@keybr/keyboard/lib/load.ts";
import { ANGLE_MOD, ANGLE_WIDE_MOD } from "@keybr/keyboard/lib/geometry/mod.ts";
import { angleMod, angleWideMod } from "@keybr/keyboard/lib/mod.ts";

const out = process.argv[2];

// Keys are [id, value] pairs rather than a JSON object: upstream's Map order
// decides which combo wins a tie, and JSON readers sort object keys.
// Characters: a code point, null, or one of the tagged objects, kept as short keys.
const character = (ch: any) => {
  if (ch == null) return null;
  if (typeof ch === "number") return ch;
  if ("dead" in ch) return { d: ch.dead };
  if ("special" in ch) return { s: ch.special };
  if ("ligature" in ch) return { l: ch.ligature };
  throw new Error("unknown character");
};

const modName = (layout: Layout) =>
  layout.mod === angleMod ? "angle" : layout.mod === angleWideMod ? "angleWide" : "none";

const languages = Object.values(Language).filter((v): v is Language => v instanceof Language);
const probe = Layout.EN_US;

const json = {
  languages: languages.map((l) => ({ id: l.id, script: l.script, direction: l.direction, alphabet: String.fromCodePoint(...l.alphabet) })),
  selectableLanguages: [...Language.ALL].map((l) => l.id),
  zoneMods: {
    standard: {},
    symmetric: ZoneMod.SYMMETRIC.mod,
    angle: ANGLE_MOD,
    angleWide: ANGLE_WIDE_MOD,
  },
  geometries: [...Geometry.ALL].map((g) => {
    const dict = loadKeyboard(probe, g).geometryDict;
    return {
      id: g.id,
      name: g.name,
      form: g.form,
      zones: [...g.zones].map((z) => z.id),
      keys: Object.entries(dict).map(([id, k]) => [
        id,
        { x: k.x, y: k.y, w: k.w, h: k.h, labels: k.labels, shape: k.shape, zones: k.zones, homing: k.homing || undefined },
      ]),
    };
  }),
  layouts: [...Layout.ALL].map((layout) => ({
    id: layout.id,
    xid: layout.xid,
    name: layout.name,
    family: layout.family,
    language: layout.language.id,
    emulate: layout.emulate,
    geometries: [...layout.geometries].map((g) => g.id),
    mod: modName(layout),
    keys: Object.entries(loadKeyboard(layout).characterDict).map(([id, chars]) => [id, chars.map(character)]),
  })),
};
writeFileSync(out, JSON.stringify(json));
