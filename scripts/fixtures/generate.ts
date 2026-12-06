// Bundled by scripts/make-fixtures with keybr.com's sources; see there.
import { readFileSync, writeFileSync } from "node:fs";
import { LCG, XorShift128Plus } from "@keybr/rand";
import { makePhoneticModel } from "@keybr/phonetic-model/lib/phoneticmodel.ts";
import { censor } from "@keybr/phonetic-model/lib/censor.ts";
import { Filter } from "@keybr/phonetic-model/lib/filter.ts";
import { Letter } from "@keybr/phonetic-model/lib/letter.ts";
import { Dictionary, filterWordList } from "@keybr/lesson/lib/dictionary.ts";
import { mangledWords, randomWords, uniqueWords } from "@keybr/lesson/lib/text/words.ts";
import { Language } from "@keybr/keyboard";

const [src, outPath] = process.argv.slice(2);
const take = (rng: () => number, n: number) => Array.from({ length: n }, () => rng());
const en = Language.EN as any;
const model = censor(makePhoneticModel(en, readFileSync(`${src}/packages/keybr-phonetic-model/assets/model-en.data`)));
const letters = Letter.frequencyOrder(model.letters);
const pick = (s: string) => letters.filter((l) => s.includes(String.fromCodePoint(l.codePoint)));
const find = (set: Letter[], c: string) => set.find((l) => l.codePoint === c.codePointAt(0))!;

const out: Record<string, unknown> = {
  lcg0: take(LCG(0), 10),
  lcg123456789: take(LCG(123456789), 10),
  xorshift0: take(XorShift128Plus(0), 10),
  xorshift987: take(XorShift128Plus(987), 10),
  letters: letters.map(({ codePoint, f }) => [codePoint, f]),
};
{
  const rng = LCG(42);
  const set = pick("etaoin");
  const filter = new Filter(set, find(set, "n"));
  out.focusedWords = { seed: 42, letters: "etaoin", focused: "n", words: Array.from({ length: 60 }, () => model.nextWord(filter, rng)) };
}
{
  const rng = LCG(7);
  out.freeWords = { seed: 7, words: Array.from({ length: 60 }, () => model.nextWord(Filter.empty, rng)) };
}
{
  // GuidedLesson.generate's natural words, with capitals and punctuation.
  const rng = LCG(3);
  const set = pick("etaoinsr");
  const filter = new Filter(set, find(set, "s"));
  const wordList = JSON.parse(readFileSync(`${src}/packages/keybr-content-words/lib/data/words-en.json`, "utf8"));
  const ascii = { has: (c: number) => c >= 0x20 && c <= 0x7e } as any;
  const dictionary = new Dictionary(filterWordList(wordList, ascii).filter((w) => w.length > 2));
  const words = dictionary.find(filter).slice(0, 1000);
  const gen = mangledWords(uniqueWords(randomWords(words, rng)), en, Letter.punctuators, { withCapitals: 0.3, withPunctuators: 0.3 }, rng);
  const fragment: string[] = [];
  let length = 0;
  while (length < 150) {
    const w = gen() || "?";
    fragment.push(w);
    length += w.length;
  }
  out.guided = { seed: 3, letters: "etaoinsr", focused: "s", text: fragment.join(" ") };
}
writeFileSync(outPath, JSON.stringify(out, null, 1) + "\n");
