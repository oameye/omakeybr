// Bundled by scripts/make-fixtures with keybr.com's sources; see there.
// Writes tests/fixtures/lessons.json: what each lesson type, the filterText
// port, and the typing test generators produce for fixed seeds.
import { readFileSync, writeFileSync } from "node:fs";
import { LCG } from "@keybr/rand";
import { Language, filterText } from "@keybr/keyboard";
import { Settings } from "@keybr/settings";
import { Book } from "@keybr/content";
import { Syntax, flagSet } from "@keybr/code";
import { Letter } from "@keybr/phonetic-model";
import { makePhoneticModel, PhoneticModel } from "@src/keybr-phonetic-model/lib/phoneticmodel.ts";
import { censor } from "@src/keybr-phonetic-model/lib/censor.ts";
import { WordListLesson } from "@src/keybr-lesson/lib/wordlist.ts";
import { BooksLesson } from "@src/keybr-lesson/lib/books.ts";
import { CustomTextLesson } from "@src/keybr-lesson/lib/customtext.ts";
import { NumbersLesson } from "@src/keybr-lesson/lib/numbers.ts";
import { CodeLesson } from "@src/keybr-lesson/lib/code.ts";
import { lessonProps } from "@src/keybr-lesson/lib/settings.ts";
import { CommonWordsGenerator } from "@src/page-typing-test/lib/generators/commonwords.ts";
import { PseudoWordsGenerator } from "@src/page-typing-test/lib/generators/pseudowords.ts";
import { BookParagraphsGenerator } from "@src/page-typing-test/lib/generators/book.ts";
import { generateExample } from "@src/page-typing-test/lib/generators/example.ts";
import { randomSamples } from "@keybr/rand";
import quotes from "@src/keybr-content-quotes/lib/data/quotes.json";

const [src, outPath] = process.argv.slice(2);
const pkgs = `${src}/packages`;
const readJson = (path: string) => JSON.parse(readFileSync(path, "utf8"));

const asciiChars = Array.from({ length: 0x7e - 0x20 + 1 }, (_, i) => 0x20 + i);
const keyboard = (extra = "") => {
  const set = new Set([...asciiChars, ...[...extra].map((c) => c.codePointAt(0)!)]);
  return { getCodePoints: () => ({ has: (c: number) => set.has(c), [Symbol.iterator]: () => set[Symbol.iterator]() }) } as any;
};
const loadModel = (lang: any) =>
  censor(makePhoneticModel(lang, readFileSync(`${pkgs}/keybr-phonetic-model/assets/model-${lang.id}.data`)));
const loadWords = (id: string) => readJson(`${pkgs}/keybr-content-words/lib/data/words-${id}.json`);
const loadBook = (book: any) => ({ book, content: readJson(`${pkgs}/keybr-content-books/lib/data/${book.id}.json`) });

// C++ settings field names mapped to upstream settings keys.
const keys: Record<string, string> = {
  length: "lesson.length",
  capitals: "lesson.capitals",
  punctuators: "lesson.punctuators",
  repeatWords: "lesson.repeatWords",
  wordListSize: "lesson.wordList.wordListSize",
  longWordsOnly: "lesson.wordList.longWordsOnly",
  book: "lesson.books.book",
  paragraphIndex: "lesson.books.paragraphIndex",
  booksLettersOnly: "lesson.books.lettersOnly",
  booksLowercase: "lesson.books.lowercase",
  customContent: "lesson.customText.content",
  customLettersOnly: "lesson.customText.lettersOnly",
  customLowercase: "lesson.customText.lowercase",
  randomize: "lesson.customText.randomize",
  benford: "lesson.numbers.benford",
  codeSyntax: "lesson.code.syntax",
  codeFlags: "lesson.code.flags",
};
const toSettings = (s: Record<string, unknown>) =>
  new Settings(Object.fromEntries(Object.entries(s).map(([k, v]) => [keys[k], Array.isArray(v) ? v.join(",") : v])));

const rounds = (n: number, f: () => string) => Array.from({ length: n }, f);

const out: Record<string, unknown> = {};

// filterText.
{
  const cases: [string, string][] = [
    ["abc", "Hello,   World!\n\n  Next\tline "],
    ["abc", "It’s a “quote” — dash… café naïve Über"],
    ["abc", "¿Qué tal?  Fine  done\u0001end ́x é"],
    ["äöüß", "Grüße aus München, Ärger Öl Übung æ"],
    ["", "   \n\t "],
    ["", "ab  cd\n\n\nef"],
    ["", "œuvre Æther ß ﬁx ① ½"],
  ];
  out.filterText = cases.map(([extra, input]) => {
    const set = keyboard(extra).getCodePoints();
    return { extra, input, output: filterText(input, set) };
  });
}

// WordListLesson.
{
  const lang = Language.EN as any;
  const mk = (s: Record<string, unknown>) => new WordListLesson(toSettings(s), keyboard(), loadModel(lang), loadWords("en"));
  const cases = [
    { wordListSize: 50, longWordsOnly: true, capitals: 0.3, punctuators: 0.3, length: 0.5, repeatWords: 2 },
    { wordListSize: 1000, longWordsOnly: false, capitals: 0, punctuators: 0, length: 0, repeatWords: 1 },
  ];
  out.wordlist = cases.map((s, i) => {
    const lesson = mk(s);
    const rng = LCG(11 + i);
    return { language: "en", seed: 11 + i, settings: s, texts: rounds(3, () => lesson.generate(null as any, rng) as string) };
  });
}

// BooksLesson.
{
  const mk = (bookId: string, s: Record<string, unknown>, extra = "") => {
    const book = Book.ALL.get(bookId) as any;
    const lang = book.language;
    return { s, lesson: new BooksLesson(toSettings({ ...s, book: bookId }), keyboard(extra), loadModel(lang), loadBook(book)), lang };
  };
  const cases: [string, Record<string, unknown>, string][] = [
    ["en-alice-wonderland", { paragraphIndex: 5, booksLettersOnly: false, booksLowercase: false, length: 0 }, ""],
    ["en-alice-wonderland", { paragraphIndex: 100, booksLettersOnly: true, booksLowercase: true, length: 1 }, ""],
    ["en-jekyll-hyde", { paragraphIndex: 0, booksLettersOnly: false, booksLowercase: true, length: 0.3 }, ""],
    ["de-alice-wonderland", { paragraphIndex: 3, booksLettersOnly: true, booksLowercase: true, length: 0.5 }, "äöüß"],
    ["es-marianela", { paragraphIndex: 2, booksLettersOnly: false, booksLowercase: false, length: 0.2 }, "áéíóúñ"],
  ];
  out.books = cases.map(([bookId, s, extra]) => {
    const { lesson } = mk(bookId, s, extra);
    return { book: bookId, extra, settings: s, texts: rounds(4, () => lesson.generate() as string) };
  });
}

// CustomTextLesson.
{
  const content = "The quick brown fox jumps over the lazy dog. It’s café time — naïve Über!\n\nSecond paragraph, with   spaces.";
  const cases: [Record<string, unknown>, string][] = [
    [{ customContent: content, customLettersOnly: true, customLowercase: true, randomize: false, length: 0 }, ""],
    [{ customContent: content, customLettersOnly: false, customLowercase: false, randomize: false, length: 0 }, ""],
    [{ customContent: content, customLettersOnly: false, customLowercase: true, randomize: true, length: 0.5, capitals: 0, punctuators: 0 }, ""],
    [{ customContent: "", customLettersOnly: true, customLowercase: true, randomize: true, length: 0 }, ""],
    [{ customContent: "Grüße aus München, Ärger Öl", customLettersOnly: true, customLowercase: true, randomize: false, length: 0 }, "äöüß"],
  ];
  out.customtext = cases.map(([s, extra], i) => {
    const lesson = new CustomTextLesson(toSettings(s), keyboard(extra), loadModel(Language.EN as any));
    const rng = LCG(21 + i);
    return { extra, seed: 21 + i, settings: s, texts: rounds(3, () => lesson.generate(null as any, rng) as string) };
  });
}

// NumbersLesson.
out.numbers = [true, false].map((benford, i) => {
  const lesson = new NumbersLesson(toSettings({ benford }), keyboard(), loadModel(Language.EN as any));
  const rng = LCG(31 + i);
  return { seed: 31 + i, benford, texts: rounds(4, () => lesson.generate(null as any, rng) as string) };
});

// CodeLesson: every syntax, with every flag and with a subset.
{
  const flagCases: string[][] = [[...Syntax.FLAGS], ["strings", "types"], []];
  out.code = [...Syntax.ALL].flatMap((syntax: any, i: number) =>
    flagCases.map((flags, j) => {
      const lesson = new CodeLesson(toSettings({ codeSyntax: syntax.id, codeFlags: flags }), keyboard(), loadModel(Language.EN as any));
      const rng = LCG(41 + i * 3 + j);
      // An empty flags setting round-trips as the empty string, which splits to no flags.
      const s = (lesson.settings as any);
      void s;
      return { syntax: syntax.id, flags, seed: 41 + i * 3 + j, texts: rounds(2, () => flattenStyled(lesson.generate(null as any, rng))) };
    }),
  );
}
function flattenStyled(text: any): string {
  return (text as (string | { text: string })[]).map((s) => (typeof s === "string" ? s : s.text)).join("");
}

// Typing test generators.
{
  const stepWords = (g: any, n: number) => Array.from({ length: n }, () => g.nextWord());
  const lang = Language.EN as any;
  const wordList = loadWords("en");
  {
    const g = new CommonWordsGenerator({ wordListSize: 200 }, wordList, LCG(51));
    const first = stepWords(g, 10);
    const mark = g.mark();
    const next = stepWords(g, 5);
    g.reset(mark);
    const again = stepWords(g, 5);
    out.commonWords = { seed: 51, wordListSize: 200, first, next, again };
  }
  {
    const g = new PseudoWordsGenerator(loadModel(lang), LCG(52));
    out.pseudoWords = { seed: 52, language: "en", words: stepWords(g, 30), example: generateExample(g, { numWords: 12 }), after: stepWords(g, 3) };
  }
  {
    const book = Book.ALL.get("en-alice-wonderland") as any;
    const content = loadBook(book);
    const g = new BookParagraphsGenerator({ paragraphIndex: 7 }, content);
    const first = stepWords(g, 40);
    const mark = g.mark();
    const next = stepWords(g, 3);
    g.reset(mark);
    const again = stepWords(g, 3);
    out.bookWords = { book: book.id, paragraphIndex: 7, first, mark, next, again };
  }
  {
    // Session.#generateLine, which fills a line of numCols characters.
    const g = new CommonWordsGenerator({ wordListSize: 1000 }, wordList, LCG(53));
    const generateLine = (numCols: number) => {
      let line = "";
      while (true) {
        const mark = g.mark();
        const word = g.nextWord();
        if (line.length > 0 && line.length + word.length + 1 > numCols) {
          g.reset(mark);
          break;
        }
        line += `${word} `;
      }
      return line;
    };
    out.lines = { seed: 53, numCols: 40, lines: rounds(5, () => generateLine(40)) };
  }
  {
    const rng = LCG(54);
    out.randomSamples = { seed: 54, list: Array.from({ length: 20 }, (_, i) => i), size: 7, sample: randomSamples(Array.from({ length: 20 }, (_, i) => i), 7, rng), next: rng() };
    const rngQ = LCG(55);
    const nextQuote = () => {
      const [text, author] = quotes[(rngQ() * quotes.length) | 0] as [string, string];
      return `${text} ${author}`;
    };
    out.quotes = { seed: 55, count: quotes.length, texts: rounds(4, nextQuote) };
  }
}
void Letter; void PhoneticModel; void flagSet; void lessonProps;
writeFileSync(outPath, JSON.stringify(out, null, 1) + "\n");
