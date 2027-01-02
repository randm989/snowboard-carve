// Walks the built page through its menus and rides, and saves pictures of what the HUD shows.
// Usage: NODE_PATH=$(npm root -g) node ui_page.mjs <board-feel.html> <picture folder> [name ...]
// With names, only those are done: film (for a page built with one), map, notice, menus, newcomer, progress, friend, ghost, update, friends, plan, halves, shared, practice, moments, falls, missions, campaign, lessons, getup, hop, sizes, or a ride below.
import { createRequire } from 'node:module';
import { createServer } from 'node:http';
import { mkdirSync, readFileSync } from 'node:fs';
import { join, resolve } from 'node:path';
import { pathToFileURL } from 'node:url';
const { chromium } = createRequire(import.meta.url)('playwright');

const [html, folder, ...only] = process.argv.slice(2);
mkdirSync(folder, { recursive: true });
let failed = 0;
const check = (ok, what) => { console.log((ok ? 'ok    ' : 'FAIL  ') + what); if (!ok) failed++; };

// Served, because this browser now and then forgets what a page opened as a file has stored when it is reloaded.
const whole = readFileSync(html), server = createServer((_, answer) => answer.writeHead(200, { 'Content-Type': 'text/html' }).end(whole)).listen(0, '127.0.0.1');
await new Promise(ready => server.once('listening', ready));
const browser = await chromium.launch();
// `saved` is what an earlier visit left, `hash` goes on the address after #manual.
// `notice` leaves the word about gamepads up, which otherwise is read and put away.
async function open({ notice = false, hash = '', saved = 'met=1\n', width = 1280, height = 720 } = {}) {
  const page = await browser.newPage({ viewport: { width, height } });
  page.on('pageerror', e => check(false, 'page error: ' + e.message));
  if (saved) await page.addInitScript(text => { if (!localStorage.getItem('snowboard-carve')) localStorage.setItem('snowboard-carve', text); }, saved);
  await page.goto(`http://127.0.0.1:${server.address().port}/#manual` + hash);
  await page.waitForFunction('window.rig', null, { timeout: 120000 });
  await page.evaluate(() => rig.step(2));
  if (!hash && !notice) await read(page);
  return page;
}
const read = async page => { await step(page, 40); await press(page, 'k', 45); };
const step = (page, frames = 1) => page.evaluate(n => rig.step(n), frames);
const press = async (page, key, frames = 20) => { await page.keyboard.press(key); return step(page, frames); };
const hold = async (page, key, frames = 2) => { await page.keyboard.down(key); await step(page, 36); await page.keyboard.up(key); return step(page, frames); };
const down = async (page, rows, frames = 2) => { for (let i = 0; i < rows; i++) await press(page, 'ArrowDown', frames); };
const tap = (page, button, frames = 20) => page.evaluate(([b, n]) => { rig.pad({ press: [b] }); rig.step(); rig.pad({}); return rig.step(n); }, [button, frames]);
// Back to the keyboard. A key comes first, or losing the pad would pause the ride.
const unplug = async page => { await page.evaluate(() => rig.pad({})); await press(page, 'k', 1); await page.evaluate(() => rig.pad(null)); };
const saved = page => page.evaluate(() => rig.ui.text(rig.sim.uiSave()));
const shot = async (page, name) => { await page.evaluate(() => rig.render()); await page.screenshot({ path: join(folder, name + '.png') }); };

// Rides are steered through a made-up gamepad. `steer` gets the ride and the seconds so far, and
// returns { lean, left, right, twist, fore, feet }; `until` says when to stop. Both run in the page.
const ride = (page, steer, until, longest = 60) => page.evaluate(([steer, until, longest]) => {
  const f = eval('(' + steer + ')'), done = eval('(' + until + ')'), past = (v, dead = 0.08) => v ? Math.sign(v) * (dead + (1 - dead) * Math.min(1, Math.abs(v))) : 0; // the page's dead zones
  let s = rig.status(), t = 0;
  for (; t < longest && !done(s, t); t += 1 / 60) { const p = f(s, t); rig.pad({ ...p, lean: past(p.lean), twist: past(p.twist), fore: past(p.fore, 0.25), feet: past(p.feet, 0.25) }); s = rig.step(); }
  return { ...s, t };
}, [String(steer), String(until), longest]);

const lean = 's.balanced / s.maxLean * s.travel'; // what the edge is asking for
const scrub = '(s, t, back) => { const round = Math.min(1, Math.abs(s.heading.x)); return t < 1.5 ? {} : { lean: 0.3 * Math.sqrt(1 - round * round), stickY: 0.36 * round * back, right: round > 0.87 ? 0.45 : 0.25, twist: round < 0.95 ? 1 : 0 }; }';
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
  forward: { steer: '(s, t) => ({ stickY: -Math.max(0, Math.min(1, (t - 1) * 0.8)) })', until: '(s, t) => t > 3.5 || s.fall', expect: s => !s.fall && s.pitch * s.travel > 0.05 },
  back: { steer: '(s, t) => ({ stickY: Math.max(0, Math.min(1, (t - 1) * 0.8)) })', until: '(s, t) => t > 3.5 || s.fall', expect: s => !s.fall && s.pitch * s.travel < -0.05 },
  // The feet have the other stick: one pressed and the other pulled up, then the body the opposite way from the feet.
  frontfoot: { steer: '(s, t) => ({ feet: t > 2 ? 1 : 0 })', until: '(s, t) => t > 3.2 || s.fall', expect: s => !s.fall && Math.abs(s.pitch) < 0.05 },
  backfoot: { steer: '(s, t) => ({ feet: t > 2 ? -1 : 0 })', until: '(s, t) => t > 3.2 || s.fall', expect: s => !s.fall && Math.abs(s.pitch) < 0.05 },
  dropping: { steer: '(s, t) => ({ stickY: t > 2 ? -1 : 0, feet: t > 2 ? -1 : 0 })', until: '(s, t) => t > 3.2 || s.fall', expect: s => !s.fall && s.pitch * s.travel > 0.05 },
  flicking: { steer: '(s, t) => ({ feet: t > 2 ? 1 : 0, twist: t > 2.3 ? 1 : 0 })', until: '(s, t) => Math.abs(s.heading.x) > 0.6 || t > 4 || s.fall', expect: s => !s.fall && Math.abs(s.heading.x) > 0.6 },
  // Twist the board across on a light edge, the stick going from the side to straight back as it comes round. Then the same, pushed the wrong way at the end.
  stopping: { steer: `(s, t) => (${scrub})(s, t, 1)`, until: '(s, t) => s.skid > 0.5 && s.speed < 4 || s.fall', expect: s => !s.fall && s.skid > 0.5 && s.speed < 4 },
  tipping: { steer: `(s, t) => (${scrub})(s, t, s.skid > 0.5 && s.speed < 5 ? -1.6 : 1)`, until: '(s, t) => s.strain > 0.95 && s.skid > 0.4 || s.fall', expect: s => s.strain > 0.9 },
  finish: { steer: '(s, t) => ({ lean: 0.11 * (s.lean > 0 ? -1 : 1) })', until: '(s, t) => s.finished || s.fall', expect: s => !s.fall && s.finished > 0 },
  landing: { course: 13, steer: `(s, t) => ({ lean: ${lean} })`, until: '(s, t) => s.pos.z < -80 && !s.airborne && s.sink > 0.1 || s.fall',
    expect: s => !s.fall && s.sink > 0.1 },
  floating: { course: 13, steer: `(s, t) => ({ lean: ${lean}, fore: s.depth > 0.25 ? -0.6 : -0.3 })`, until: '(s, t) => s.pos.z < -400 || s.fall',
    expect: s => !s.fall && s.trim * s.travel > 0.02 && s.nose < 0.3 },
  diving: { course: 13, steer: `(s, t) => ({ lean: ${lean}, fore: s.pos.z < -300 ? 0.3 : -0.4 })`, until: '(s, t) => s.nose > 0.7 || s.fall',
    expect: s => !s.fall && s.nose > 0.7 },
  over: { course: 13, steer: `(s, t) => ({ lean: ${lean}, fore: s.pos.z < -300 ? 0.3 : -0.4 })`, until: '(s, t) => s.fall',
    expect: s => s.fall === 6 },
};

const asked = name => !only.length || only.includes(name);
const LEAN_OVER = [`(s, t) => { const k = Math.min(1, t - 1.5) * 0.4; return t < 1.5 ? {} : { right: k, lean: ${lean} + Math.max(0, t - 2.5) * 0.4 }; }`, '(s, t) => s.fall', 10];

if (asked('practice')) {
  const page = await open({ hash: '&course=2' }), now = () => page.evaluate(() => { const s = rig.status(); return { x: -s.pos.z, speed: s.speed, fall: s.fall, paused: s.paused, time: s.time }; });
  await ride(page, ...LEAN_OVER);
  await step(page, 70);
  await shot(page, 'practice-offered');
  const fell = await now();
  await tap(page, 13);
  let at = await now();
  check(at.paused && !at.fall && at.x < fell.x - 5, 'after a fall the start is put a little up the hill');
  await shot(page, 'practice-placing');
  await page.evaluate(() => { rig.pad({ stickY: -1 }); rig.step(150); rig.pad({}); rig.step(2); });
  await tap(page, 12); await tap(page, 12);
  const start = await now();
  check(start.x > at.x + 30 && start.speed > at.speed + 1, 'the stick moves it and the d-pad sets the speed');
  await shot(page, 'practice-moved');
  await tap(page, 0, 1);
  at = await now();
  check(!at.paused && Math.abs(at.x - start.x) < 1 && Math.abs(at.speed - start.speed) < 0.5, 'the ride goes off there');
  await step(page, 25);
  await shot(page, 'practice-riding');
  await ride(page, ...LEAN_OVER);
  await step(page, 60);
  await shot(page, 'practice-fallen');
  await tap(page, 1, 1);
  at = await now();
  check(!at.fall && Math.abs(at.x - start.x) < 1 && at.time < 0.1, 'and one press goes back to it');
  await tap(page, 9);
  await shot(page, 'practice-menu');
  // The same without a gamepad.
  await unplug(page); await press(page, 'Escape'); await press(page, 'Escape');
  await down(page, 2); await press(page, 'Enter');
  at = await now();
  await page.keyboard.down('w'); await step(page, 60); await page.keyboard.up('w'); await press(page, 'ArrowDown', 2);
  check((await now()).x > at.x + 5, 'W moves it too');
  await shot(page, 'practice-keys');
  await page.close();
}

if (asked('map')) {
  const page = await open({ hash: '&course=12' });
  let now = await press(page, 'Tab', 60); check(now.paused, 'Tab opens the map of the open mountain'); await shot(page, 'map');
  await down(page, 2); await step(page, 30); await shot(page, 'map-second');
  now = await press(page, 'Enter', 5); check(!now.paused && Math.hypot(now.pos.x, now.pos.z) > 300, 'and a ride starts where it was picked'); await shot(page, 'map-dropped-in');
  await page.close();
  // From the main menu: the level ridden last, another of its kind, another kind, and a run clicked on the painting.
  const title = await open();
  await step(title, 40); await down(title, 3); await press(title, 'Enter', 60); await shot(title, 'title-map');
  await down(title, 2); await step(title, 40); await shot(title, 'title-map-carve');
  for (const kind of ['medium', 'hard', 'parks', 'free']) { await press(title, 'ArrowRight', 40); await shot(title, 'title-map-' + kind); }
  await down(title, 2); now = await press(title, 'Enter', 60); check(!now.paused && now.course === 12 && Math.hypot(now.pos.x, now.pos.z) > 300, 'the main menu leads to the map, and from there to a ride');
  await title.close();
  const mouse = await open();
  await step(mouse, 40); await down(mouse, 3); await press(mouse, 'Enter', 60); await shot(mouse, 'map-clicked'); // drawn, so there is something to point at
  await mouse.mouse.click(280 + 923, 480); await step(mouse, 40); await shot(mouse, 'map-clicked');
  await mouse.mouse.click(280 + 923, 480); now = await step(mouse, 60); check(!now.paused && now.course === 4, 'a run can be clicked on the painting, and clicked again to ride it: ' + now.course); await mouse.close();
}

if (asked('film')) {
  const begin = async () => {
    const page = await open({ hash: '&film' });
    if (await page.evaluate(() => document.getElementById('film').hidden)) { await page.close(); return null; }
    await page.waitForFunction(() => document.querySelector('#film video').currentTime > 0.2, null, { timeout: 60000 });
    await step(page, 25);
    return page;
  };
  const left = page => page.evaluate(() => [rig.sim.uiFilmPicture(), rig.sim.uiFilmSound(), document.getElementById('film').hidden ? 1 : 0]);
  let page = await begin();
  if (!page) console.log('      no film in this page');
  else {
    check((await left(page))[0] === 1, 'the film comes before the title');
    await page.evaluate(() => { const v = document.querySelector('#film video'); v.currentTime = 25; return new Promise(r => { v.onseeked = r; }); });
    await step(page, 60); await shot(page, 'film');
    await page.evaluate(() => { const v = document.querySelector('#film video'); v.currentTime = v.duration - 1.2; return new Promise(r => { v.onseeked = r; }); });
    await step(page, 30); await shot(page, 'film-into-title');
    let l = await left(page); check(l[0] > 0 && l[0] < 1 && l[1] > l[0], 'its end fades into the title, the sound last');
    await step(page, 150); l = await left(page); check(l[0] === 0 && l[1] === 0 && l[2] === 1, 'and then it is put away');
    await shot(page, 'film-into-notice'); await read(page); let s = await press(page, 'Enter'); check(!s.paused, 'the title works after it');
    await page.close();
    const skips = { 'a key': p => p.keyboard.press('k'), 'a click': p => p.mouse.click(900, 300), 'a button': p => tap(p, 1, 0), 'a trigger': p => p.evaluate(() => { rig.pad({ right: 1 }); rig.step(); rig.pad({}); }) };
    for (const [name, how] of Object.entries(skips)) {
      page = await begin(); await how(page); await step(page, 5);
      check((await left(page))[0] < 1, name + ' skips it');
      if (name === 'a key') { s = await press(page, 'Enter', 5); check(s.paused, 'a second press straight after chooses nothing'); }
      await step(page, 160); check((await left(page))[2] === 1, 'and ' + name + ' leaves the title'); await page.close();
    }
    page = await begin();
    await page.evaluate(() => { const v = document.querySelector('#film video'); v.pause(); v.removeAttribute('src'); v.load(); });
    await step(page, 200); check((await left(page))[0] === 1, 'a film that will not play is given a few seconds');
    await step(page, 250); check((await left(page))[2] === 1, 'then passed over'); await page.close();
  }
}

// The word about gamepads: once for everybody, then only without one, and never for long.
if (asked('notice')) {
  const up = async page => { const s = await press(page, 'Enter', 5); return s.paused; }; // on the title this would start the ride
  let page = await open({ saved: '', notice: true });
  await step(page, 60); await shot(page, 'notice-keys'); await step(page, 600);
  check(await up(page), 'the first time it waits to be read'); await step(page, 45); await shot(page, 'notice-title');
  check((await saved(page)).includes('told=1') && (await saved(page)).includes('met=0'), 'having read it is kept, and nobody has ridden yet');
  await page.close();
  page = await open({ saved: 'met=1\n', notice: true }); await page.evaluate(() => rig.pad({})); await step(page, 90); await shot(page, 'notice-pad');
  let s = await tap(page, 0, 10); check(s.paused, 'with a gamepad too, and the button only puts it away'); s = await tap(page, 0, 10); check(!s.paused, 'the next one rides'); await page.close();
  page = await open({ saved: 'met=1\ntold=1\n', notice: true }); await step(page, 60); check(await up(page), 'later it still comes without a gamepad'); await page.close();
  page = await open({ saved: 'met=1\ntold=1\n', notice: true }); await step(page, 420); check(!await up(page), 'but goes by itself'); await page.close();
  page = await open({ saved: 'met=1\ntold=1\n', notice: true }); await page.evaluate(() => rig.pad({})); await step(page, 5); check(!await up(page), 'and with one it is not there'); await page.close();
  page = await open({ hash: '&course=1', saved: 'met=1\n' }); await press(page, 'Escape'); await down(page, 10); await press(page, 'Enter', 60); check(!await up(page), 'nor after a ride'); await page.close();
}

if (asked('menus')) {
  const page = await open();
  let s = await step(page, 40);
  check(s.paused, 'the title comes first'); check(await page.title() === 'Heelside', 'the page has the name of the game'); await shot(page, 'title');
  await down(page, 2); await press(page, 'Enter', 40); await shot(page, 'lessons');
  await press(page, 'ArrowRight'); await down(page, 2); await step(page, 40); await shot(page, 'lessons-harder'); await press(page, 'ArrowRight', 40); await shot(page, 'lessons-hard');
  await press(page, 'Escape'); await down(page, 1); await press(page, 'Enter', 60); await shot(page, 'levels');
  await press(page, 'ArrowRight'); await down(page, 2); await step(page, 60); await shot(page, 'levels-gully');
  await press(page, 'ArrowRight', 60); await shot(page, 'levels-hard'); await press(page, 'ArrowRight', 60); await shot(page, 'levels-park');
  await press(page, 'ArrowRight', 60); await shot(page, 'levels-free');
  await press(page, 'Escape'); await down(page, 2); await press(page, 'Enter', 30); await shot(page, 'settings');
  await press(page, 'Enter', 30); await shot(page, 'settings-riding'); await down(page, 2); await step(page, 20); await shot(page, 'settings-lean'); await press(page, 'Escape'); await down(page, 1); await press(page, 'Enter', 30); await down(page, 1);
  await down(page, 1); await press(page, 'Enter', 20); await press(page, 'Enter', 20); await shot(page, 'settings-light');
  check((await saved(page)).includes('light=2') && await page.evaluate(() => rig.look.shared.steps.value === 10 && rig.sim.lightLevel() === 1), 'the light setting reaches the snow');
  await press(page, 'ArrowLeft'); await press(page, 'ArrowLeft'); check((await saved(page)).includes('light=0') && await page.evaluate(() => rig.look.shared.steps.value === 0), 'and Automatic is the first level here');
  await press(page, 'Escape'); await down(page, 2); await press(page, 'Enter', 30); await shot(page, 'settings-controls'); await down(page, 3); await press(page, 'Enter', 30); await shot(page, 'keys');
  await press(page, 'Enter'); await shot(page, 'keys-waiting');
  await press(page, 'p'); await shot(page, 'keys-refused');
  await press(page, 'z'); await shot(page, 'keys-changed');
  check((await saved(page)).includes('key.0=Z'), 'Z now leans left');
  await down(page, 14); await press(page, 'Enter');
  check((await saved(page)).includes('key.0=A'), 'the keys can be put back');
  await press(page, 'Escape'); await press(page, 'Escape'); await press(page, 'Escape');

  for (let i = 0; i < 5; i++) await press(page, 'ArrowUp', 2);
  s = await press(page, 'Enter', 60); check(!s.paused && s.time < 0.2, 'the run is shown before it is ridden'); await shot(page, 'first-look');
  await press(page, 'Enter', 5); s = await step(page, 170); check(!s.paused && s.time > 1.4 && s.speed > 2 && s.course === 1, 'Ride starts the ride');
  await shot(page, 'ride-start');
  const before = s = await press(page, 'Escape', 1);
  s = await step(page, 60);
  check(s.paused && s.time === before.time && s.pos.z === before.pos.z, 'Escape holds the ride still');
  await shot(page, 'pause');
  s = await press(page, 'Escape', 30); check(!s.paused && s.time > before.time, 'Escape again lets it go');
  s = await press(page, 'f', 5); check(s.spot, 'F saves a spot'); await shot(page, 'spot-saved');
  const at = s.pos.z;
  s = await step(page, 90); check(s.pos.z < at - 2, 'the ride goes on');
  s = await hold(page, 'r', 1); check(Math.abs(s.pos.z - at) < 1, 'holding R goes back to the spot');
  s = await tap(page, 9, 30); check(s.paused, 'Options on a gamepad holds it too'); await shot(page, 'pause-pad');
  s = await tap(page, 1); check(!s.paused, 'and Circle lets it go');
  await unplug(page);
  await press(page, 'c', 5); check((await saved(page)).includes('shot=1'), 'C changes the camera'); await shot(page, 'camera-changed');
  await tap(page, 14); await unplug(page); check((await saved(page)).includes('shot=0'), 'and the d-pad changes it back');
  { const kept = await saved(page); for (const key of 'vm1234567890') await press(page, key, 2); await tap(page, 3); await unplug(page); check(await saved(page) === kept && await page.evaluate(() => [...Array(10).keys()].every(i => rig.sim.uiTrial(i))), 'no other button changes a setting while riding'); }

  // Settings, from the pause menu.
  await press(page, 'Escape'); await down(page, 7); await press(page, 'Enter'); await down(page, 4); await press(page, 'Enter'); // Settings remembers its row, and goes round
  await press(page, 'ArrowRight'); await press(page, 'Escape'); await press(page, 'ArrowUp'); await press(page, 'Enter'); await down(page, 1); await press(page, 'ArrowRight');
  const kept = await saved(page); check(kept.includes('view=1') && kept.includes('goofy=1'), 'Right changes a setting');
  await press(page, 'Escape'); await press(page, 'Escape'); s = await press(page, 'Escape'); check(!s.paused, 'Escape goes back to the ride');
  await shot(page, 'ride-learning-goofy');

  // The switches for changes that are not settled yet.
  const trials = () => page.evaluate(() => [0, 1, 2, 3].map(i => rig.sim.uiTrial(i)).join(''));
  await press(page, 'Escape'); await down(page, 7); await press(page, 'Enter'); await down(page, 4); await step(page, 30); await shot(page, 'settings-new'); await press(page, 'Enter', 40);
  await press(page, 'Enter', 5); check(await trials() === '0111', 'Settings switches a new change off, from the pause menu'); await shot(page, 'new-changes');
  await press(page, 'Enter', 5); check(await trials() === '1111', 'and on again'); await press(page, 'Escape');
  await press(page, 'Escape'); s = await press(page, 'Escape'); check(!s.paused, 'and leads back to the ride');
  // Another board, and back to the first one, which the rest of this walk rides.
  await press(page, 'Escape'); await down(page, 8); await press(page, 'Enter', 40); await shot(page, 'boards');
  for (const name of ['soft', 'stiff', 'wide']) { await press(page, 'ArrowDown', 30); await shot(page, 'board-' + name); }
  await press(page, 'Enter'); check((await saved(page)).includes('board=3'), 'the pause menu changes the board'); await shot(page, 'pause-board');
  await press(page, 'Enter'); await down(page, 1); await press(page, 'Enter'); check((await saved(page)).includes('board=0'), 'and changes it back');
  s = await press(page, 'Escape'); check(!s.paused, 'and the ride goes on');
  // Another level from the pause menu, which the title then offers first.
  await press(page, 'Escape'); await down(page, 5); await press(page, 'Enter'); for (let i = 0; i < 3; i++) await press(page, 'ArrowRight'); s = await press(page, 'Enter', 60);
  check(!s.paused && s.course === 2, 'the trail map goes to the park'); await shot(page, 'ride-park');
  await page.reload(); await page.waitForFunction('window.rig'); await read(page);
  check((await saved(page)).includes('view=1') && (await saved(page)).includes('goofy=1'), 'the changes are still there after a reload'); await shot(page, 'title-park');
  s = await press(page, 'Enter', 30); check(!s.paused && s.course === 2, 'Ride goes to the last level again');
  await press(page, 'Escape'); await down(page, 10); s = await press(page, 'Enter'); check(s.paused && s.time === 0, 'and Title screen starts over');
  await page.close();
}

// Somebody's first visit, from the title to the bunny hill.
if (asked('newcomer')) for (const pad of [false, true]) {
  const name = pad ? 'new-pad' : 'new'; let page = await open({ saved: '' }); const go = frames => pad ? tap(page, 0, frames) : press(page, 'Enter', frames), on = frames => pad ? tap(page, 3, frames) : press(page, 'Enter', frames);
  if (pad) await tap(page, 13, 5), await tap(page, 12, 5);
  await step(page, 40); await shot(page, name + '-title');
  let s = await go(40); check(s.paused, 'the first choice asks how much to do'); await shot(page, name + '-difficulty');
  if (pad) await tap(page, 12, 5); else await press(page, 'ArrowUp', 5);
  await step(page, 30); await shot(page, name + '-difficulty-expert'); s = await go(40); check(s.paused, 'then asks for a stance'); await shot(page, name + '-stance');
  if (pad) { await tap(page, 13, 40); await shot(page, name + '-stance-goofy'); }
  s = await go(60); check(s.mission.id === 7, 'and is in the first class'); await shot(page, name + '-class');
  check((await saved(page)).includes('goofy=' + (pad ? 1 : 0)) && (await saved(page)).includes('everything=0'), 'the stance is kept, and the mountain opens bit by bit');
  await page.close();
  // The first lessons lead from one to the next, and to the bunny hill.
  page = await open({ hash: '&lesson=1', saved: `met=1\neverything=0\ntold=1\nlevel=2\ngoofy=${pad ? 1 : 0}\n` }); if (pad) await tap(page, 15, 5);
  // Lean and edge together, as the words say, through what the first visit is made of.
  const both = side => `(s, t) => { const k = s.lesson.step ? 0 : Math.min(1, t) * 0.4 * ${side}; return { left: Math.max(0, -k), right: Math.max(0, k), lean: k ? ${lean} : 0 }; }`;
  const pass = async (steer, what) => { s = await ride(page, steer, '(s, t) => s.lesson.passed || s.lesson.failed', 30); check(s.lesson.passed, what); if (!pad) await unplug(page); await step(page, 60); await shot(page, `${name}-${s.lesson.id}`); return go(5); };
  const heel = pad ? 1 : -1;
  s = await pass('(s, t) => ({})', 'gliding passes'); check(s.lesson.id === 5, 'a heel turn is next');
  s = await pass(both(heel), 'a heel turn passes'); check(s.lesson.id === 6, 'then a toe turn');
  s = await pass(both(-heel), 'a toe turn passes'); check(s.lesson.id === 1, 'then the brake');
  for (let i = 0; i < 3; i++) { s = await ride(page, '(s, t) => ({ fore: 1 })', '(s, t) => s.lesson.failed', 20); if (!pad) await unplug(page); await step(page, 70); if (i < 2) await (pad ? tap(page, 0, 2) : press(page, 'Space', 2)); }
  await shot(page, name + '-stuck');
  s = await on(5); check(s.lesson.id < 0 && s.course === 1 && !s.paused, 'a lesson that will not come can be left for the bunny hill');
  for (let i = 0; i < 4; i++) { s = await ride(page, '(s, t) => ({ lean: Math.sin(t * 1.6) })', '(s, t) => s.fall', 20); if (!pad) await unplug(page); await step(page, 70); await shot(page, `${name}-fall-${i}`); if (i < 3) { await (pad ? tap(page, 12, 2) : press(page, 'Backspace', 2)); await step(page, 20); if (!i) await shot(page, name + '-again'); } }
  s = await on(5); check(s.lesson.id >= 0, 'after a few falls the card leads to a lesson');
  await page.close();
}

// What opens as somebody rides: the map, the goals, the ways on after a run, boards and menus.
if (asked('progress')) {
  const few = 'met=1\neverything=0\ntold=1\nmission.welcome=3\nhow=1\n';
  let page = await open({ saved: few }), s;
  await step(page, 30); await shot(page, 'progress-title');
  await down(page, 2); await press(page, 'Enter', 60); await shot(page, 'progress-map');
  await press(page, 'ArrowRight', 40); await down(page, 2); await step(page, 40); await shot(page, 'progress-map-locked');
  await page.close();
  page = await open({ hash: '&course=1', saved: few }); await page.evaluate(() => rig.sim.rideItself(1.5));
  for (let i = 0; i < 60 && !s?.finished; i++) s = await step(page, 60);
  check(s.finished && !s.fall, 'somebody gets down'); await step(page, 150); await shot(page, 'progress-end');
  check((await saved(page)).includes('goal.clean.bunny-hill'), 'without a fall, which is kept');
  const next = s => s.course !== 1 || s.lesson.id >= 0 || s.mission.id >= 0;
  await press(page, 'ArrowRight', 20); await shot(page, 'progress-end-second'); s = await press(page, 'Enter', 60);
  check(s.paused || next(s), 'and goes on to what they picked'); await shot(page, 'progress-next');
  await press(page, 'Escape', 40); await shot(page, 'progress-pause'); await page.close();
  page = await open({ saved: few + 'done.bunny-hill=1\ngoal.clean.bunny-hill=1\nopen.board.1=1\nopen.menu.board=1\n' }); await step(page, 30); await shot(page, 'progress-title-more');
  await down(page, 2); await press(page, 'Enter', 60); await press(page, 'b', 40); await shot(page, 'progress-boards'); await page.close();
}

// The two easier difficulties, from a first visit and from Settings.
if (asked('difficulty')) {
  for (const pad of [false, true]) {
    const name = pad ? 'easy-pad' : 'easy'; let page = await open({ saved: '' }); const go = frames => pad ? tap(page, 0, frames) : press(page, 'Enter', frames);
    if (pad) await tap(page, 13, 5), await tap(page, 12, 5);
    await step(page, 40); await go(40); await shot(page, name + '-difficulty'); await go(40); await shot(page, name + '-stance'); let s = await go(60); check(s.mission.id === 7, 'a beginner goes to the first class too'); check((await saved(page)).includes('level=0'), 'and the difficulty is kept'); const kept = await saved(page);
    await page.close(); page = await open({ hash: '&course=1', saved: kept }); if (pad) await tap(page, 15, 5);
    await step(page, 250); await shot(page, name + '-hint');
    if (pad) s = await ride(page, '(s, t) => ({ twist: Math.sin(t * 1.6) })', '(s, t) => s.fall || s.finished', 180);
    else { for (let i = 0; i < 60 && !s.fall && !s.finished; i++) { const key = i % 2 ? 'a' : 'd'; await page.keyboard.down(key); await step(page, 60); await page.keyboard.up(key); s = await step(page, 60); } }
    check(!s.fall, 'and steering back and forth never tips them over'); await step(page, 60); await shot(page, name + '-end');
    await page.close();
  }
  { // Whoever can ride sets out on the run that tells.
    const page = await open({ saved: '' }); await step(page, 40); await down(page, 1); let s = await press(page, 'Enter', 40); check(s.paused, 'riding straight away asks for the difficulty first'); await shot(page, 'new-ride-difficulty');
    await press(page, 'Enter', 40); await press(page, 'Enter', 60); await shot(page, 'new-ride-how'); s = await press(page, 'Enter', 60);
    check(s.course === 21 && (await saved(page)).includes('level=2'), 'and then it is off to Knuckles: ' + s.course); await shot(page, 'new-ride'); await page.close();
  }
  const page = await open({ saved: 'level=1\n' }); await step(page, 40); await down(page, 5); await press(page, 'Enter', 30); await press(page, 'Enter', 30); await shot(page, 'medium-settings');
  await press(page, 'Escape'); await press(page, 'Escape'); await down(page, 2); await press(page, 'Enter', 90);
  await press(page, 'Escape'); await down(page, 9); await press(page, 'Enter', 120); await shot(page, 'medium-how'); await press(page, 'Escape'); await press(page, 'Escape');
  let s = await ride(page, '(s, t) => ({ lean: 1 })', '(s, t) => s.fall', 20); check(s.fall > 0, 'leaning too far still tips a medium rider over'); await step(page, 90); await shot(page, 'medium-fall');
  await page.close();
}

// Handing the game over: the friend starts from nothing, and the owner gets everything back.
if (asked('friend')) {
  const page = await open({ saved: 'course=3\nlesson=-1\ngoofy=1\ntime.bunny-hill=30\nstar.Let it run=2\n' });
  await step(page, 40); await down(page, 6); await shot(page, 'friend-title');
  const mine = t => t.includes('time.bunny-hill=30') && t.includes('star.Let it run=2') && t.includes('goofy=1') && t.includes('course=3'), before = await saved(page);
  await press(page, 'Enter', 40); await press(page, 'Escape', 5); check(await saved(page) === before, 'going back changes nothing');
  await press(page, 'Enter', 40); await press(page, 'ArrowUp', 5); await press(page, 'Enter', 40); await press(page, 'ArrowUp', 5); await press(page, 'Enter', 40);
  let s = await step(page, 20); check(s.mission.id === 7, 'a friend starts in the first class'); check(mine(await saved(page)), 'while what is kept stays the owner\'s');
  await press(page, 'Escape'); await press(page, 'ArrowUp', 2); s = await press(page, 'Enter', 60); check(s.paused && s.course === 3, 'the title is the owner\'s again'); check(mine(await saved(page)), 'with their times, stars and stance');
  await page.close();
}

if (asked('ghost')) {
  const page = await open({ hash: '&course=1' });
  const ghost = () => page.evaluate(() => { const v = new Float64Array(rig.sim.memory.buffer, rig.sim.ghost(), 5); return { strength: v[0], x: v[1], kept: v[4] }; });
  const again = async n => { await press(page, 'Backspace', 1); await page.evaluate(() => rig.sim.rideItself(1.5)); return step(page, n); };
  await again(900); check((await ghost()).strength === 0, 'nobody goes ahead on the first ride');
  let s = await again(400), g = await ghost();
  check(g.kept === 1 && g.strength === 1 && g.x > -s.pos.z + 3, 'the best ride goes ahead of the next one'); await shot(page, 'ghost');
  await press(page, 'Escape'); await down(page, 7); await press(page, 'Enter'); await press(page, 'Enter'); await down(page, 3); await press(page, 'ArrowRight'); await shot(page, 'ghost-setting');
  check((await saved(page)).includes('ghost=0'), 'Settings turns it off');
  await press(page, 'Escape'); await press(page, 'Escape'); await press(page, 'Escape'); await step(page, 120); check((await ghost()).strength === 0, 'and it fades away');
  await page.waitForTimeout(500); await page.reload(); await page.waitForFunction('window.rig'); await page.waitForTimeout(500);
  check((await ghost()).kept === 1, 'the ride is still there after a reload');
  await page.close();
}

if (asked('plan')) {
  for (const [name, hash] of [['asked', '&plan=1'], ['ready', '&plan=1&said=1'], ['waiting', '&plan=2'], ['long', '&plan=3&said=1']]) {
    const page = await open({ hash: '&course=1&friends=2' + hash });
    await step(page, 330); await shot(page, 'plan-' + name);
    if (name !== 'ready') { await press(page, 'Escape'); await step(page, 20); await shot(page, 'plan-' + name + '-pause'); }
    await page.close();
  }
}

if (asked('update')) {
  const page = await open({ hash: '&update=1' }); await read(page); await shot(page, 'update');
}
if (asked('friends')) {
  const page = await open({ hash: '&course=1&friends=3' });
  await page.evaluate(() => rig.sim.rideItself(0)); let s = await step(page, 400);
  await press(page, 'Escape'); await step(page, 20); await shot(page, 'friends-pause');
  await down(page, 3); await press(page, 'Enter', 40); await shot(page, 'friends');
  await down(page, 1); await press(page, 'Enter', 3); const there = await step(page, 1);
  check(!there.paused && Math.hypot(there.pos.x - s.pos.x, there.pos.z - s.pos.z) > 3, 'the menu takes you to a friend'); await step(page, 30); await shot(page, 'friends-beside');
  s = await hold(page, 'r', 30); check(s.paused, 'the reset asks where to'); await shot(page, 'friends-where');
  s = await press(page, 'Escape', 1); check(!s.paused, 'and can be left'); await hold(page, 'r', 2); s = await press(page, 'Enter', 2);
  check(!s.paused && Math.hypot(s.pos.x - there.pos.x, s.pos.z - there.pos.z) < 60, 'and leads next to a friend');
  await press(page, 'Escape'); await down(page, 3); await press(page, 'Enter'); await down(page, 6); await press(page, 'Enter', 40); await shot(page, 'friends-alone');
  await press(page, 'ArrowUp', 4); await press(page, 'Enter', 40); for (const k of '48213') await press(page, k, 2); await shot(page, 'friends-code'); await press(page, 'Escape', 2);
  check(await page.evaluate(() => rig.sim.friendAt(0)) === 0, 'and lets you ride alone again');
  await press(page, 'Escape', 2); await press(page, 'Escape', 2); s = await hold(page, 'r', 1); check(!s.paused, 'alone the reset asks nothing');
  await page.close();
}

if (asked('falls')) for (const [name, how, pad] of [['keys', '', false], ['pad', '', true], ['learning', 'view=1\n', true]]) {
  const page = await open({ hash: '&course=1', saved: how });
  let s = await step(page); check(!s.paused && s.course === 1, '#course=1 goes past the title');
  s = await ride(page, ...LEAN_OVER); check(s.fall > 0, 'too much lean ends in a fall');
  if (!pad) await unplug(page);
  await step(page, 20); await shot(page, `fall-${name}-early`);
  await step(page, 100); await shot(page, `fall-${name}`);
  check(await page.evaluate(() => rig.status().advice.length > 0), 'the coach has advice');
  if (pad) await tap(page, 2); else await press(page, 'v');
  await shot(page, `fall-${name}-lookback`);
  if (pad) await unplug(page);
  s = await (pad ? tap(page, 1, 60) : press(page, 'r', 60)); check(s.fall > 0, 'a tap does not put them back on their feet at once'); await shot(page, `fall-${name}-rising`);
  s = await page.evaluate(() => { let s; for (let i = 0; i < 900 && (s = rig.step()).fall; i++); return s; });
  check(!s.fall && s.time > 3, 'but gets them up where they lie'); await step(page, 30); await shot(page, `fall-${name}-up`);
  s = await press(page, 'Backspace', 2); check(!s.fall && !s.paused && s.time < 0.1, 'Backspace starts again');
  await page.close();
}

// One mission from the title to its end and past it, then each of the others as far as its first seconds.
if (asked('missions')) {
  const page = await open();
  await step(page, 40); await down(page, 4); await press(page, 'Enter', 40); await shot(page, 'missions'); await down(page, 4);
  let s = await press(page, 'Enter', 90); check(s.paused && s.mission.id === 4 && s.mission.time === 0 && s.course === 4, 'a mission is told before it starts'); await shot(page, 'mission-scene');
  const words = () => page.evaluate(() => rig.ui.text(rig.sim.sceneWords())), telling = () => page.evaluate(() => rig.sim.telling());
  const first = await words(); await press(page, 'Enter', 40); await press(page, 'Enter', 40); check(await telling() && await words() !== first, 'its scene goes on line by line');
  s = await press(page, 'Escape', 2); check(!s.paused && !await telling(), 'and can be skipped');
  await page.evaluate(() => rig.sim.rideItself(0)); await step(page, 120); await shot(page, 'mission-start');
  s = await page.evaluate(() => { let s; for (let i = 0; i < 6000 && !(s = rig.step()).mission.passed && !s.mission.failed; i++); return s; });
  check(s.mission.passed && s.mission.stars > 0, 'a good rider wins the race'); await step(page, 60); check(await telling(), 'the end has its scene'); await shot(page, 'mission-end-scene'); await press(page, 'Escape', 60); check(!await telling(), 'which gives way to the result'); await shot(page, 'mission-done');
  check((await saved(page)).includes('mission.loser-buys=' + s.mission.stars), 'its stars are kept');
  s = await press(page, 'Backspace', 2); check(!s.paused && s.mission.id === 4 && s.mission.time < 0.1, 'Backspace rides it again, without the words');
  s = await ride(page, ...LEAN_OVER); await unplug(page); await step(page, 60); check(s.fall > 0 && !s.mission.failed, 'a fall does not end this one'); await shot(page, 'mission-fall');
  s = await press(page, 'Backspace', 2); check(s.mission.time < 0.1 && !s.fall, 'Backspace starts it again');
  // Down the list, one after the other.
  for (const i of [5, 6, 0, 1, 2, 3]) {
    await press(page, 'Escape'); await down(page, 5); await press(page, 'Enter', 5); await down(page, 1); await press(page, 'Enter', 90); await press(page, await telling() ? 'Escape' : 'Enter', 2);
    await page.evaluate(() => rig.sim.rideItself(0)); s = await step(page, 240); check(!s.paused && s.mission.id === i && s.mission.time > 3 && !s.mission.failed, `mission ${i + 1} runs`); await shot(page, 'mission-' + (i + 1));
  }
  await press(page, 'Escape'); await press(page, 'ArrowUp', 2); s = await press(page, 'Enter', 60); check(s.paused && s.mission.id < 0 && s.course === 1, 'the title brings the level back'); await shot(page, 'mission-left');
  await page.close();
}

// The campaign: straight in for somebody new to it, and after that a choice of what's done, with nothing said about the rest.
if (asked('campaign')) {
  const start = async (saved, name) => { const page = await open({ saved }); await step(page, 40); await down(page, 1); const s = await press(page, 'Enter', 40); await shot(page, name); return [page, s]; };
  let [page, s] = await start('met=1\n', 'campaign-new'); check(s.mission.id === 7, 'the first part starts at once'); await page.close();
  [page, s] = await start('met=1\nmission.welcome=3\n', 'campaign-one'); check(s.paused && s.mission.id < 0, 'then there is a choice');
  await down(page, 1, 20); await shot(page, 'campaign-one-done'); s = await press(page, 'Enter', 40); check(s.mission.id === 7, 'a part that is done can be ridden again'); await page.close();
  [page, s] = await start('met=1\nmission.welcome=3\n', 'campaign-on'); s = await press(page, 'Enter', 40); check(s.mission.id === 8, 'and the story goes on'); await page.close();
  // Beaten before there was a third one: that one waits below them, chosen already.
  const old = 'met=1\nmission.first-day=3\nmission.last-sweep=2\nmission.sidewinder=2\nmission.welcome=3\n';
  [page, s] = await start(old, 'campaign-old'); s = await press(page, 'Enter', 40); check(s.mission.id === 9, 'an older save goes on with the mission that is new'); await page.close();
  [page, s] = await start(old, 'campaign-old'); await down(page, 2, 20); await shot(page, 'campaign-old-second'); s = await press(page, 'Enter', 40); check(s.mission.id === 8, 'and has both of the others to pick from'); await page.close();
  [page, s] = await start(old + 'mission.clearing=1\nmission.good-riddance=1\n', 'campaign-between'); s = await press(page, 'Enter', 40); check(s.mission.id === 10, 'and one that is new between two that are done comes first'); await page.close();
  [page, s] = await start(old + 'mission.clearing=1\nmission.easy-money=1\nmission.good-riddance=1\n', 'campaign-all'); await down(page, 3, 20); s = await press(page, 'Enter', 40); check(s.mission.id === 9, 'with all of it done it starts on the last, and goes round'); await page.close();
}

// Words that must not come up at the wrong moment.
if (asked('moments')) {
  let page = await open({ hash: '&course=2' });
  await step(page, 285); await shot(page, 'hint-first'); await step(page, 150); await shot(page, 'hint-3s-on');
  await press(page, 'f', 2); await hold(page, 'r', 60); await shot(page, 'back-at-spot');
  await page.close();
  page = await open({ hash: '&course=1', saved: 'view=1\n' });
  await step(page, 60); await press(page, 'f', 10); await shot(page, 'spot-saved-learning');
  await page.evaluate(() => rig.showFall(1, 1)); await page.evaluate(() => rig.step(55)); await shot(page, 'fall-just-saved');
  await page.close();
  page = await open({ hash: '&course=1' });
  let s = await ride(page, RIDES.finish.steer, RIDES.finish.until); check(s.finished > 0, 'over the line');
  s = await ride(page, '(s, t) => ({ lean: 1 })', '(s, t) => s.fall', 20); check(s.fall > 0, 'then a fall');
  await unplug(page); await step(page, 90); await shot(page, 'fall-after-finish');
  s = await press(page, 'Backspace', 2); check(s.time < 0.1, 'Backspace rides again, as the card says');
  await page.close();
  page = await open(); await page.evaluate(() => rig.pad({ id: 'Xbox 360 Controller (XInput)', press: [13] })); await step(page, 2); await page.evaluate(() => rig.pad({ id: 'Xbox 360 Controller (XInput)' })); await step(page, 40);
  await shot(page, 'title-xbox'); await page.close();
}

// Falls in the middle of a lesson and goes on from there, then the lesson about just that, all on a gamepad or all on keys.
if (asked('getup')) for (const pad of [false, true]) {
  const name = pad ? 'pad' : 'keys', over = '(s, t) => ({ fore: 1 })';
  const rise = async page => { let s = await (pad ? tap(page, 1, 2) : press(page, 'r', 2)); for (let i = 0; i < 900 && s.fall; i += 10) s = await step(page, 10); return s; };
  const lies = async page => { const s = await ride(page, over, '(s, t) => s.fall', 25); if (pad) await page.evaluate(() => rig.pad({})); else await unplug(page); await step(page, 100); return s; };
  let page = await open({ hash: '&lesson=2' });
  let s = await lies(page); check(s.lesson.failed, `${name}: a fall ends the try`); await shot(page, `getup-card-${name}`);
  s = await rise(page); check(!s.fall && !s.lesson.failed && s.lesson.id === 1, `${name}: getting up goes on with the same lesson`);
  s = await step(page, 90); check(!s.fall && !s.lesson.failed, `${name}: and it lasts`); await shot(page, `getup-after-${name}`); await page.close();
  page = await open({ hash: '&lesson=21' });
  await step(page, 60); await shot(page, `getup-1-${name}`);
  s = await lies(page); check(s.lesson.step === 1 || s.fall, `${name}: the lesson asks for a fall`); s = await step(page, 2); check(s.lesson.step === 1 && !s.lesson.failed, `${name}: and does not count it as one`); await shot(page, `getup-2-${name}`);
  s = await rise(page); check(!s.fall && s.lesson.step === 2, `${name}: up again`); await step(page, 50); await shot(page, `getup-3-${name}`);
  s = await ride(page, `(s, t) => { const off = Math.atan2(s.heading.x * s.travel, -s.heading.z * s.travel), up = s.heading.x > 0, k = Math.abs(off) > 0.4 ? 0.25 : 0; return { left: up ? 0 : k, right: up ? k : 0, twist: Math.abs(off) > 0.15 ? Math.max(-0.9, Math.min(0.9, -off * 1.5)) : 0 }; }`, '(s, t) => s.lesson.passed || s.fall', 20);
  check(s.lesson.passed, `${name}: riding off passes it`); await step(page, 90); await shot(page, `getup-4-${name}`); await page.close();
}

// The lesson on jumping: a hop, one over a painted line, and half a turn.
if (asked('hop')) for (const pad of [false, true]) {
  const name = pad ? 'pad' : 'keys', page = await open({ hash: '&lesson=22' });
  const set = async (on, twist) => { if (pad) await page.evaluate(([on, twist]) => rig.pad({ press: on ? [0] : [], lean: on ? twist : 0 }), [on, twist]); else for (const key of twist ? ['Space', 'a'] : ['Space']) await page.keyboard[on ? 'down' : 'up'](key); };
  const hop = async (frames, twist = 0, picture) => { await set(true, twist); await step(page, frames); if (picture) await shot(page, `${picture}-${name}`); await set(false, twist); return step(page, 1); };
  let s = await step(page, 30); await shot(page, `hop-1-${name}`);
  await hop(30); s = await step(page, 12); check(s.airborne, `${name}: letting go hops`); s = await step(page, 45); check(s.lesson.step === 1, `${name}: which is the first step`);
  const line = 48; // m from the top; the sim's x is -z here
  for (let i = 0; i < 400 && -s.pos.z < line - 9; i++) s = await step(page); await shot(page, `hop-line-${name}`);
  await set(true, 0); for (let i = 0; i < 200 && -s.pos.z < line - 0.6 - s.speed * 0.25; i++) s = await step(page); await set(false, 0);
  await step(page, 14); await shot(page, `hop-over-${name}`); s = await step(page, 45); check(s.lesson.step === 2, `${name}: over the line`);
  await hop(40, -1, 'hop-wind'); await step(page, 12); await shot(page, `hop-spin-${name}`); s = await step(page, 60); check(s.lesson.passed && !s.fall && s.travel < 0, `${name}: half a turn, and riding switch`);
  await step(page, 60); await shot(page, `hop-end-${name}`); await page.close();
}

if (asked('lessons')) for (const [name, how, pad] of [['calm', '', false], ['learning', 'view=1\n', false], ['pad', 'view=1\n', true]]) {
  let page = await open({ hash: '&lesson=2', saved: how });
  if (pad) await page.evaluate(() => { rig.pad({ left: 0.4 }); });
  let s = await step(page, 90); check(!s.paused && s.lesson.id === 1, '#lesson=2 goes to the second lesson'); await shot(page, `lesson-${name}`);
  if (!pad) { await page.evaluate(() => rig.pad({ left: 0.45, lean: -0.15 })); await step(page, 150); await shot(page, `lesson-${name}-2`); }
  if (pad) await tap(page, 9); else { await unplug(page); await press(page, 'Escape'); }
  await shot(page, `lesson-${name}-pause`); await page.close();

  page = await open({ hash: '&lesson=1', saved: how + 'time.bunny-hill=30\n' }); // no first visit, so the lessons come in order
  if (pad) await page.evaluate(() => rig.pad({ lean: 0.1 }));
  await step(page, 60); await shot(page, `lesson1-${name}`);
  if (pad) await page.evaluate(() => rig.pad({}));
  s = await page.evaluate(() => { let s; for (let i = 0; i < 1800 && !(s = rig.step()).lesson.passed; i++); return s; });
  check(s.lesson.passed && s.lesson.stars > 0, 'standing still passes the first lesson');
  await step(page, 90); await shot(page, `lesson-passed-${name}`);
  check((await saved(page)).includes("star.Let it run="), 'its stars are kept');
  s = pad ? await tap(page, 0) : await press(page, 'Enter'); check(s.paused, 'and the bottom button leads to what is next'); await step(page, 30); await shot(page, `lesson-next-${name}`); await page.close();
  page = await open({ hash: '&lesson=2', saved: how });
  s = await ride(page, '(s, t) => t < 1 ? {} : { stickY: -1 }', '(s, t) => s.lesson.failed', 20); check(s.lesson.failed, 'falling fails it');
  if (!pad) await unplug(page);
  await step(page, 120); await shot(page, `lesson-failed-${name}`);
  s = pad ? await tap(page, 0) : await press(page, 'Space'); check(s.lesson.id === 1 && !s.lesson.failed && !s.fall, 'and it can be tried again');
  await page.close();
}

if (asked('sizes')) for (const [width, height] of [[1024, 768], [2560, 1080]]) {
  const page = await open({ width, height, saved: 'view=1\n' }), size = `-${width}x${height}`;
  await step(page, 40); await shot(page, 'title' + size);
  await down(page, 2); await press(page, 'Enter', 40); await shot(page, 'lessons' + size);
  await press(page, 'Escape'); await down(page, 1); await press(page, 'Enter', 60); await shot(page, 'levels' + size);
  await press(page, 'Escape'); await down(page, 1); await press(page, 'Enter', 40); await shot(page, 'settings' + size);
  await page.close();
  const next = await open({ width, height, saved: 'view=1\n', hash: '&course=1' });
  await ride(next, ...LEAN_OVER); await step(next, 100); await tap(next, 2); await shot(next, 'fall' + size);
  await tap(next, 12, 1); await step(next, 100); await shot(next, 'ride' + size);
  await next.close();
}

// Half a screen each, side by side and one above the other.
if (asked('halves')) for (const [width, height] of [[800, 900], [1600, 450]]) for (const half of [1, 2]) {
  const size = `-half${half}-${width}x${height}`, page = await open({ width, height, hash: `&course=3&friends=1&half=${half}` });
  if (half === 2) {
    await step(page, 40); await shot(page, 'skill' + size); await press(page, 'Enter', 40); await shot(page, 'stance' + size); await press(page, 'Enter', 40);
  }
  await step(page, 200); await shot(page, 'ride' + size);
  await press(page, 'Escape', 40); await shot(page, 'pause' + size);
  const rows = 5;
  await down(page, rows); await press(page, 'Enter', 40); await shot(page, 'friends' + size);
  await press(page, 'Escape', 20); await down(page, 1); await press(page, 'Enter', 40); await shot(page, 'settings' + size);
  await press(page, 'Escape', 20); await press(page, 'Escape', 20);
  if (half === 1) { await press(page, 'Escape', 30); await down(page, 4); await press(page, 'Enter', 60); await shot(page, 'map' + size); }
  await page.close();
}

// Two players in a mission: the talk over the ride across both halves, and a scene that has the whole screen.
if (asked('shared')) {
  for (const [width, height] of [[800, 900], [1600, 450]]) for (const half of [1, 2]) {
    const page = await open({ width, height, hash: `&mission=8&friends=1&half=${half}`, saved: `met=1\nstacked=${width > height ? 1 : 0}\n` });
    if (half === 2) { await step(page, 40); await press(page, 'Enter', 40); await press(page, 'Enter', 1); }
    await step(page, 100); await shot(page, `talk-half${half}-${width}x${height}`);
    await page.close();
  }
  const page = await open({ width: 1600, height: 900, hash: '&mission=9&scene=before&friends=1&half=1' });
  await step(page, 420);
  await page.evaluate(() => { rig.pad({ press: [1] }); rig.step(60); });
  await shot(page, 'scene-whole');
  await page.close();
}

for (const [name, r] of Object.entries(RIDES)) {
  if (!asked(name)) continue;
  const page = await open({ hash: '&course=' + (r.course ?? 1), saved: 'view=1\n' }); // the Learning view
  const s = await ride(page, r.steer, r.until);
  check(r.expect(s), `${name}: ${s.t.toFixed(1)} s in, ${(s.speed * 3.6).toFixed(0)} km/h, edge ${s.edge.toFixed(2)}, lean ${s.lean.toFixed(2)} of ${s.balanced.toFixed(2)}, strain ${s.strain.toFixed(2)}, skid ${s.skid.toFixed(2)}, travel ${s.travel}, fall ${s.fall}`);
  await shot(page, 'ride-' + name);
  if (name === 'over') for (const i of [1, 2, 3, 4, 5, 6]) { await step(page, 12); await shot(page, 'over-' + i); }
  if (name === 'finish') { await step(page, 90); await shot(page, 'finish'); check((await saved(page)).includes('time.bunny-hill='), 'the time is kept'); }
  await page.close();
}

// The PS5 controller over WebHID, with a made-up device that keeps what it is sent.
if (asked('triggers')) {
  const page = await browser.newPage();
  page.on('pageerror', e => check(false, 'page error: ' + e.message));
  await page.addInitScript(() => {
    window.sent = [];
    const device = { vendorId: 0x054c, productId: 0x0ce6, opened: false, async open() { this.opened = true; }, async sendReport(id, data) { window.sent.push([id, ...data]); } };
    Object.defineProperty(navigator, 'hid', { value: { getDevices: async () => [device], requestDevice: async () => [device], addEventListener() {} } });
  });
  await page.goto(`http://127.0.0.1:${server.address().port}/#manual&course=1`);
  await page.waitForFunction('window.rig', null, { timeout: 120000 });
  const s = await ride(page, ...LEAN_OVER);
  const sent = await page.evaluate(() => window.sent);
  check(s.fall && sent.length > 2 && sent.every(r => r.length === 48 && r[0] === 2 && r[1] === 15), `the triggers get the reports Unreal sends: ${sent.length} of them`);
  check(sent.some(r => r[11] !== 5 || r[22] !== 5), 'and push back while an edge holds');
  await page.close();
}

await browser.close();
server.close();
process.exit(failed ? 1 : 0);
