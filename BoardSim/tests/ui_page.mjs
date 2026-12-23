// Walks the built page through its menus and rides, and saves pictures of what the HUD shows.
// Usage: NODE_PATH=$(npm root -g) node ui_page.mjs <board-feel.html> <picture folder> [name ...]
// With names, only those are done: menus, or a ride below.
import { createRequire } from 'node:module';
import { mkdirSync } from 'node:fs';
import { resolve, join } from 'node:path';
import { pathToFileURL } from 'node:url';
const { chromium } = createRequire(import.meta.url)('playwright');

const [html, folder, ...only] = process.argv.slice(2);
mkdirSync(folder, { recursive: true });
let failed = 0;
const check = (ok, what) => { console.log((ok ? 'ok    ' : 'FAIL  ') + what); if (!ok) failed++; };

const browser = await chromium.launch();
async function open() {
  const page = await browser.newPage({ viewport: { width: 1280, height: 720 } });
  page.on('pageerror', e => check(false, 'page error: ' + e.message));
  await page.goto(pathToFileURL(resolve(html)).href + '#manual');
  await page.waitForFunction('window.rig', null, { timeout: 120000 });
  await page.evaluate(() => rig.step(2));
  return page;
}
const step = (page, frames = 1) => page.evaluate(n => rig.step(n), frames);
const press = async (page, key, frames = 20) => { await page.keyboard.press(key); return step(page, frames); };
// Takes the first choice on each screen until the ride moves. Calls `seen` for each screen on the way.
async function start(page, seen = () => {}) {
  for (let i = 0; i < 6 && (await page.evaluate(() => rig.status())).paused; i++) { await seen(i); await press(page, 'Enter', 1); }
}
const shot = async (page, name) => { await page.evaluate(() => rig.render()); await page.screenshot({ path: join(folder, name + '.png') }); };

// Rides are steered through a made-up gamepad. `steer` gets the ride and the seconds so far, and
// returns { lean, left, right, twist }; `until` says when to stop. Both run in the page.
const ride = (page, steer, until, longest = 60) => page.evaluate(([steer, until, longest]) => {
  const f = eval('(' + steer + ')'), done = eval('(' + until + ')'), past = v => v ? Math.sign(v) * (0.08 + 0.92 * Math.min(1, Math.abs(v))) : 0; // the page's dead zone
  let s = rig.status(), t = 0;
  for (; t < longest && !done(s, t); t += 1 / 60) { const p = f(s, t); rig.pad({ ...p, lean: past(p.lean), twist: past(p.twist) }); s = rig.step(); }
  return { ...s, t };
}, [String(steer), String(until), longest]);

const lean = 's.balanced / s.maxLean * s.travel'; // what the edge is asking for
const RIDES = {
  carve: { steer: `(s, t) => { const k = Math.min(1, t - 1.5) * 0.45; return t < 1.5 ? {} : { right: k, lean: ${lean} }; }`, until: '(s, t) => t > 3.2 || s.fall',
    expect: s => !s.fall && Math.abs(s.edge) > 0.25 && s.strain < 0.4 && s.skid < 0.3 },
  washing: { steer: `(s, t) => { const k = Math.min(1, t - 1.5) * 0.3; return t < 1.5 ? {} : { right: k, lean: ${lean} + Math.max(0, t - 2.5) * 0.4 }; }`, until: '(s, t) => t > 2.6 && s.strain > 0.8 || s.fall',
    expect: s => !s.fall && s.strain > 0.8 && Math.abs(s.lean) > Math.abs(s.balanced) },
  skidding: { steer: `(s, t) => { if (t < 4) return {}; const k = Math.min(1, (t - 4) / 0.3), across = Math.atan2(-s.heading.x, -s.heading.z); return { lean: -0.25 * k, left: (across > 1.05 ? 0.45 : 0.3) * k, twist: across < 1.25 ? -1 : 0 }; }`, until: '(s, t) => t > 4.5 && s.skid > 0.9 || s.fall',
    expect: s => !s.fall && s.skid > 0.9 },
  catching: { steer: `(s, t) => { if (t < 3) return {}; const k = Math.min(1, (t - 3) / 0.3), across = Math.atan2(-s.heading.x, -s.heading.z), flat = s.skid > 0.9; return { lean: flat ? 0 : -0.25 * k, left: flat ? 0 : 0.3 * k, twist: across < 1.4 ? -1 : 0 }; }`, until: '(s, t) => s.catching || s.fall',
    expect: s => !s.fall && s.catching },
  switch: { steer: `(s, t) => { const across = Math.atan2(-s.heading.x, -s.heading.z); return s.travel < 0 || t < 1 ? {} : across > 1.7 || across < -1.5 ? { twist: across > 2.8 || across < 0 ? 0 : -1, left: 0 } : { lean: -0.2, left: 0.3, twist: -1 }; }`, until: '(s, t) => s.travel < 0 && s.slipAngle < 0.1 || s.fall',
    expect: s => !s.fall && s.travel < 0 },
  finish: { steer: '(s, t) => ({ lean: 0.11 * (s.lean > 0 ? -1 : 1) })', until: '(s, t) => s.finished || s.fall', expect: s => !s.fall && s.finished > 0 },
};

if (!only.length || only.includes('menus')) await menus();
async function menus() {
  const page = await open();
  await step(page, 30);
  await start(page, async i => { await step(page, 30); await shot(page, 'menu-' + (i + 1)); });
  let s = await step(page, 120);
  check(!s.paused && s.time > 1.9 && s.speed > 2, 'the first choices start a ride');
  await shot(page, 'ride-start');

  const before = s = await press(page, 'Escape', 1);
  s = await step(page, 60);
  check(s.paused && s.time === before.time && s.pos.z === before.pos.z, 'Escape holds the ride still');
  await shot(page, 'pause');
  s = await press(page, 'Escape', 30);
  check(!s.paused && s.time > before.time, 'Escape again lets it go');
  await page.evaluate(() => { rig.pad({ press: [9] }); rig.step(); rig.pad({}); });
  check((await step(page)).paused, 'Options on a gamepad holds it too');
  await page.evaluate(() => rig.pad(null));

  // Settings is whichever row of the pause menu leads somewhere that Right changes a setting.
  const settings = () => page.evaluate(() => JSON.stringify(rig.ui.settings));
  let found = false;
  for (let row = 1; row < 7 && !found; row++) {
    await page.reload(); await page.waitForFunction('window.rig'); await step(page, 2);
    await start(page); await step(page, 30); await press(page, 'Escape');
    for (let i = 0; i < row; i++) await press(page, 'ArrowDown', 2);
    s = await press(page, 'Enter'); if (!s.paused) continue;
    const was = await settings();
    for (let i = 0; i < 3 && !found; i++) { await press(page, 'ArrowRight', 2); found = await settings() !== was; if (!found) await press(page, 'ArrowDown', 2); }
  }
  check(found, 'the pause menu leads to settings that change');
  if (found) {
    await step(page, 20); await shot(page, 'settings');
    await press(page, 'Escape'); await shot(page, 'pause-again');
    s = await press(page, 'Escape'); check(!s.paused, 'Escape twice goes back to the ride');
    const kept = await settings(); await page.reload(); await page.waitForFunction('window.rig');
    check(await settings() === kept, 'the change is still there after a reload');
  }

  await page.evaluate(() => rig.step(2)); await start(page);
  s = await ride(page, '(s, t) => t < 2 ? {} : { lean: 1 }', '(s, t) => s.fall', 10);
  check(s.fall > 0, 'too much lean ends in a fall');
  await page.evaluate(() => rig.pad(null));
  await step(page, 20); await shot(page, 'fall');
  await step(page, 100); await shot(page, 'fall-later');
  s = await press(page, 'r', 2);
  check(!s.fall && !s.paused && s.time < 0.1, 'R starts again');
  await page.close();
}

for (const [name, r] of Object.entries(RIDES)) {
  if (only.length && !only.includes(name)) continue;
  const page = await open();
  await start(page);
  const s = await ride(page, r.steer, r.until);
  check(r.expect(s), `${name}: ${s.t.toFixed(1)} s in, ${(s.speed * 3.6).toFixed(0)} km/h, edge ${s.edge.toFixed(2)}, lean ${s.lean.toFixed(2)} of ${s.balanced.toFixed(2)}, strain ${s.strain.toFixed(2)}, skid ${s.skid.toFixed(2)}, travel ${s.travel}, fall ${s.fall}`);
  await shot(page, 'ride-' + name);
  if (name === 'finish') { await step(page, 90); await shot(page, 'finish-later'); }
  await page.close();
}

await browser.close();
process.exit(failed ? 1 : 0);
