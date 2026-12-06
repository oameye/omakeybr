// Bundled by scripts/make-fixtures with keybr.com's sources; see there.
// Writes tests/fixtures/storage.json and tests/fixtures/upstream_results.bin
// from upstream's own writer and statistics, for tests/storage_tests.cpp.
import { writeFileSync } from "node:fs";
import { LCG } from "@keybr/rand";
import { Layout } from "@keybr/keyboard";
import { formatFile, parseFile } from "@keybr/result-io/lib/file.ts";
import {
  DailyStatsMap,
  LocalDate,
  makeSummaryStats,
  MutableStreakList,
  recoverResults,
  Result,
  ResultGroups,
  TextType,
  Today,
} from "@keybr/result";
import { Histogram } from "@keybr/textinput";
import { LearningRate } from "@keybr/lesson-storage/learningrate.ts";
import { MutableDailyGoal } from "@keybr/lesson-storage/dailygoal.ts";
import { linearRegression } from "@keybr/math/lib/linear-regression.ts";
import { polynomialRegression } from "@keybr/math/lib/polynomial-regression.ts";
import { r2 } from "@keybr/math/lib/model.ts";
import { Vector } from "@keybr/math/lib/vector.ts";
import { numberProp } from "@keybr/settings/lib/props.ts";

const [outJson, outBin] = process.argv.slice(2);
const rng = LCG(2024);
const int = (lo: number, hi: number) => lo + Math.floor(rng() * (hi - lo + 1));

const layouts = ["en-us", "en-dvorak", "de-de", "fr-bepo"].map((id) => Layout.ALL.get(id));
const textTypes = [TextType.GENERATED, TextType.NATURAL, TextType.NUMBERS, TextType.CODE];
const letters = [..."etaoinshrdlu"].map((c) => c.codePointAt(0)!);

// Noon UTC plus minutes, so a day stays one day in every time zone near UTC.
const day0 = Date.UTC(2024, 2, 10, 12, 0, 0);
const results: Result[] = [];
let day = 0;
let inDay = 0;
for (let i = 0; i < 60; i++) {
  if (i > 0 && rng() < 0.4) {
    day += int(1, 2);
    inDay = 0;
  }
  const timeStamp = day0 + day * 86400000 + inDay++ * 20 * 60000 + int(0, 9) * 1000;
  const length = int(30, 60);
  const samples = [];
  const count = int(4, 8);
  for (let k = 0; k < count; k++) {
    samples.push({
      codePoint: letters[(k * 3 + i) % letters.length],
      hitCount: int(3, 12),
      missCount: int(0, 2),
      timeToType: int(150, 600),
    });
  }
  const errors = rng() < 0.45 ? 0 : rng() < 0.5 ? 1 : int(2, 5);
  results.push(
    new Result(
      layouts[i % layouts.length],
      textTypes[(i >> 1) % textTypes.length],
      timeStamp,
      length,
      int(8000, 30000),
      errors,
      new Histogram(samples),
    ),
  );
}

const bytes = formatFile(results);
writeFileSync(outBin, bytes);
const roundTrip = [...parseFile(bytes)];
if (roundTrip.length !== results.length) throw new Error("upstream round trip failed");

const metric = (m: any) => [m.last, m.delta, m.min, m.max, m.avg];
const summary = (s: any) => ({ count: s.count, time: s.time, speed: metric(s.speed), accuracy: metric(s.accuracy), score: metric(s.score) });
const resultJson = (r: Result) => ({
  layout: r.layout.id,
  textType: r.textType.id,
  timeStamp: r.timeStamp,
  length: r.length,
  time: r.time,
  errors: r.errors,
  histogram: [...r.histogram].map((s) => [s.codePoint, s.hitCount, s.missCount, s.timeToType]),
});

const today = new LocalDate(2024, 3, 14);
const daily = new DailyStatsMap(results, today);
const list = new MutableStreakList();
for (const r of results) list.append(r);

const sample = (codePoint: number, timeToType: number) => ({ codePoint, hitCount: 5, missCount: 0, timeToType });

// The streak lengths after each of a few lessons with these error counts (of 40 characters).
const liveErrors = [0, 0, 0, 1, 0, 2, 0, 5, 0, 0, 1];
const live = new MutableStreakList();
const liveLengths = liveErrors.map((errors, i) => {
  live.append(new Result(Layout.ALL.get("en-us"), TextType.GENERATED, day0 + i, 40, 12000, errors, new Histogram([sample(97, 200), sample(98, 210), sample(99, 220)])));
  return [live.level1, live.level2, live.level3].map((streak) => streak.results.length);
});

// Invalid results that recoverResults can mend or must drop.
const raw = [
  new Result(Layout.ALL.get("en-us"), TextType.GENERATED, day0, 40, 10000, 0, new Histogram([sample(101, 200), sample(116, 220), sample(97, 240)])),
  new Result(Layout.ALL.get("en-us"), TextType.GENERATED, day0 + 1000, 40, 10000, 0, new Histogram([sample(101, 200), sample(116, 220), sample(97, 240), sample(111, 30)])),
  new Result(Layout.ALL.get("en-us"), TextType.GENERATED, day0 + 2000, 40, 10000, 0, new Histogram([sample(101, 200), sample(116, 220), sample(111, 30)])),
];

// Key samples for the learning rate: a long steady run, one with a break
// of two hours inside, and a short one.
function keySamples(n: number, step: number, breakAt: number, start: number) {
  const out = [];
  let t = day0;
  for (let i = 0; i < n; i++) {
    t += i === breakAt ? 2 * 3600000 : 60000 * int(1, 10);
    const timeToType = Math.max(120, start - i * step + int(-15, 15));
    out.push({ index: i + start % 3, timeStamp: t, hitCount: 10, missCount: 0, timeToType, filteredTimeToType: timeToType });
  }
  return out;
}
const learning = [
  { samples: keySamples(30, 6, -1, 520), targetSpeed: 175 },
  { samples: keySamples(18, 9, 7, 480), targetSpeed: 200 },
  { samples: keySamples(8, 12, -1, 450), targetSpeed: 175 },
  { samples: keySamples(40, 3, -1, 400), targetSpeed: 350 },
].map(({ samples, targetSpeed }) => {
  const lr = LearningRate.from(samples, { targetSpeed } as any)!;
  return {
    samples: samples.map((s) => [s.index, s.timeStamp, s.hitCount, s.missCount, s.timeToType, s.filteredTimeToType]),
    targetSpeed,
    n: lr.vIndex.length,
    coef: lr.mSpeed.coef,
    certainty: lr.certainty,
    learningRate: lr.learningRate,
    remainingLessons: lr.remainingLessons,
  };
});
const example = LearningRate.example({ targetSpeed: 175 } as any);

const goal = new MutableDailyGoal({ get: () => 30 } as any, new Today(today));
for (const r of results) goal.append(r);

const vx = new Vector([1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24]);
const vy = new Vector([...vx].map((x) => 300 + 12 * x - 0.35 * x * x + 0.004 * x ** 3 + ((x * 7) % 5) - 2));
const regression = [1, 2, 3, 4].map((degree) => {
  const m = polynomialRegression(vx, vy, degree);
  return { degree, coef: m.coef, r2: r2(vx, vy, m) };
});

const clampProp = numberProp("lesson.targetSpeed", 175, { min: 75, max: 750 });
const clampInputs = [-5, 0, 74.9, 75, 100, 750, 751, 1e9];

const out = {
  results: results.map(resultJson),
  summary: summary(makeSummaryStats(results)),
  today: String(today),
  daily: [...daily].map((d) => ({ date: String(d.date), count: d.results.length, stats: summary(d.stats) })),
  todayStats: summary(daily.today.stats),
  byLayout: [...ResultGroups.byLayout(results)].map((g) => [String(g.key), g.results.length]),
  byFamily: [...ResultGroups.byLayoutFamily(results)].map((g) => [String(g.key), g.results.length]),
  longest: MutableStreakList.findLongest(results).map((s) => ({ level: s.level, timeStamps: s.results.map((r) => r.timeStamp) })),
  liveErrors,
  liveLengths,
  current: [list.level1, list.level2, list.level3].map((s) => s.results.length),
  recovered: recoverResults(raw).map((r) => [r.timeStamp, r.complexity]),
  raw: raw.map(resultJson),
  learning,
  example: { coef: example.mSpeed.coef, certainty: example.certainty, learningRate: example.learningRate, remainingLessons: example.remainingLessons },
  dailyGoal: { goal: goal.copy().goal, value: goal.copy().value },
  regression: { x: [...vx], y: [...vy], fits: regression, linear: linearRegression(vx, vy).coef },
  clamp: clampInputs.map((v) => [v, clampProp.fromJson(v)]),
};
writeFileSync(outJson, JSON.stringify(out, null, 1) + "\n");
