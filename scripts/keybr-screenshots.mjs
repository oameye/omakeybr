// Screenshots keybr pages through the Chrome DevTools protocol, for
// scripts/compare-keybr: the light theme, the first-visit tour closed, and
// the settings page opened from the practice page's gear.
//
//   node keybr-screenshots.mjs <out dir> <width> <height> <name>=<url> ...
import { spawn } from "node:child_process";
import { mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

const [dir, width, height, ...pages] = process.argv.slice(2);
const port = Number(process.env.KEYBR_CDP_PORT ?? 9334);
const profile = mkdtempSync(join(tmpdir(), "keybr-shots-"));
const chrome = spawn(
  "chromium",
  [
    "--headless=new",
    "--disable-gpu",
    "--no-first-run",
    `--user-data-dir=${profile}`,
    `--remote-debugging-port=${port}`,
    `--window-size=${width},${height}`,
    "about:blank",
  ],
  { stdio: "ignore" },
);
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

let targets = [];
for (let i = 0; i < 50 && !targets.length; ++i) {
  await sleep(200);
  try {
    targets = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).filter((t) => t.type === "page");
  } catch {}
}
const ws = new WebSocket(targets[0].webSocketDebuggerUrl);
await new Promise((r) => ws.addEventListener("open", r));
let id = 0;
const pending = new Map();
ws.addEventListener("message", (e) => {
  const m = JSON.parse(e.data);
  if (m.id && pending.has(m.id)) {
    pending.get(m.id)(m);
    pending.delete(m.id);
  }
});
const send = (method, params = {}) =>
  new Promise((r) => {
    const i = ++id;
    pending.set(i, r);
    ws.send(JSON.stringify({ id: i, method, params }));
  });
const evaluate = (expression) => send("Runtime.evaluate", { expression, awaitPromise: true });

await send("Page.enable");
// A headless page never has focus unless told to, and keybr draws some
// things (the next key's pointer) only on a focused page.
await send("Emulation.setFocusEmulationEnabled", { enabled: true });
await send("Emulation.setDeviceMetricsOverride", {
  width: Number(width),
  height: Number(height),
  deviceScaleFactor: 1,
  mobile: false,
});
for (const [name, url] of pages.map((s) => s.split(/=(.*)/s))) {
  await send("Page.navigate", { url });
  await sleep(4000);
  // The light theme, and no tour, as a returning visitor sees the page.
  await evaluate(`document.documentElement.dataset.color = "light"`);
  // No scrollbar: a window has none, and Chromium's would take its width
  // from the page and shift keybr's layout against Omakeybr's.
  await evaluate(`document.documentElement.style.scrollbarWidth = "none"`);
  await evaluate(`document.querySelectorAll('[aria-label=Close],[title=Close]').forEach((b) => b.click())`);
  await send("Input.dispatchKeyEvent", { type: "keyDown", key: "Escape", code: "Escape", windowsVirtualKeyCode: 27 });
  await send("Input.dispatchKeyEvent", { type: "keyUp", key: "Escape", code: "Escape", windowsVirtualKeyCode: 27 });
  if (name === "settings")
    await evaluate(
      `[...document.querySelectorAll('button,[role=button],a')].find((b) => /settings/i.test(b.title + b.textContent + (b.ariaLabel ?? "")))?.click()`,
    );
  // The report: a 100 character test, typed without a mistake from the
  // text on the page, where a space is an empty "special" span.
  if (name === "report") {
    // A headless page reports itself hidden, and keybr's replay only plays
    // on a visible page, so it would show no text where the app shows it.
    await evaluate(
      `Object.defineProperty(document, "visibilityState", { get: () => "visible" }); Object.defineProperty(document, "hidden", { get: () => false })`,
    );
    await evaluate(
      `[...document.querySelectorAll('span,a,button')].find((b) => b.children.length === 0 && b.textContent.trim() === "100 characters")?.click()`,
    );
    await sleep(1000);
    const text = (
      await evaluate(
        `[...document.querySelectorAll("[class*=TextLines] span")].filter((x) => x.children.length === 0).map((x) => ((x.getAttribute("style") || "").includes("special") ? " " : x.textContent)).join("")`,
      )
    ).result.result.value;
    for (const ch of [...text].slice(0, 100)) {
      await send("Input.dispatchKeyEvent", { type: "keyDown", key: ch, text: ch });
      await send("Input.dispatchKeyEvent", { type: "keyUp", key: ch });
      await sleep(60);
    }
    await sleep(1500);
  }
  // The practice page as it is typed on: its text input focused, which shows
  // the pointer on the next key, as the app's lesson always has the keyboard.
  if (name === "practice") {
    const at = (
      await evaluate(
        `JSON.stringify((() => { const r = [...document.querySelectorAll("[class*=TextLines]")][0]?.getBoundingClientRect(); return r ? [r.x + r.width / 2, r.y + r.height / 2] : [600, 170]; })())`,
      )
    ).result.result.value;
    const [x, y] = JSON.parse(at);
    await send("Input.dispatchMouseEvent", { type: "mousePressed", x, y, button: "left", clickCount: 1 });
    await send("Input.dispatchMouseEvent", { type: "mouseReleased", x, y, button: "left", clickCount: 1 });
    await send("Input.dispatchMouseEvent", { type: "mouseMoved", x: 1, y: 1 });
  }
  if (process.env.KEYBR_CLICK) {
    await sleep(500);
    await evaluate(
      `[...document.querySelectorAll('button,[role=button],[role=tab],a,span,div')].find((b) => b.children.length === 0 && b.textContent.trim() === ${JSON.stringify(process.env.KEYBR_CLICK)})?.click()`,
    );
  }
  await sleep(1000);
  const shot = await send("Page.captureScreenshot", { format: "png" });
  writeFileSync(`${dir}/${name}-keybr.png`, Buffer.from(shot.result.data, "base64"));
}
// Chromium writes to its profile until it has exited.
const exited = new Promise((r) => chrome.once("exit", r));
chrome.kill();
await exited;
rmSync(profile, { recursive: true, force: true, maxRetries: 5 });
process.exit(0);
