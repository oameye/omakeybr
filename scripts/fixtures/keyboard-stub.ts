// Just enough of @keybr/keyboard for the phonetic model, in English.
export class Ngram1 { constructor(_a: unknown) {} add() {} }
export class Ngram2 { constructor(_a: unknown) {} add() {} }
export const Language = {
  EN: {
    id: "en",
    lowerCase: (v: string) => v.toLocaleLowerCase("en"),
    capitalCase: (v: string) => v.substring(0, 1).toLocaleUpperCase("en") + v.substring(1).toLocaleLowerCase("en"),
    letterName: (c: number) => String.fromCodePoint(c).toLocaleUpperCase("en"),
  },
};
