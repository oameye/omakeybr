// Just enough of @keybr/keyboard for the lessons: the real Language and
// filterText, with the n-gram classes stubbed as in ../keyboard-stub.ts.
export { Language } from "@src/keybr-keyboard/lib/language.ts";
export { filterText } from "@src/keybr-keyboard/lib/filter.ts";
export class Ngram1 { constructor(_a: unknown) {} add() {} }
export class Ngram2 { constructor(_a: unknown) {} add() {} }
export const KeyboardOptions = { from: (): never => { throw new Error("unused"); } };
