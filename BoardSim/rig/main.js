// Test page for BoardSim: input, drawing and feedback only. All physics is in core/BoardSim.h.
import * as THREE from 'three';
import wasmBase64 from 'wasm';
import models from 'models';
import mountainBin from 'mountain';
import { Look } from './look.js';
import { hear } from './sound.js';
import { drawFall } from './lookback.js';
import { MountainView } from './mountain.js';

const unpack = (text, Type) => new Type(Uint8Array.from(atob(text), c => c.charCodeAt(0)).buffer);
const bytes = unpack(wasmBase64, Uint8Array);
const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: { fd_close: () => 0, fd_seek: () => 0, fd_write: () => 0 } });
const sim = instance.exports;
sim._initialize?.();
// Numbers the simulation left at an address. Its memory can be replaced while it works, so the
// address is worked out before the memory is looked up.
const doubles = (address, count) => new Float64Array(sim.memory.buffer, address, count);
const words = address => { const b = new Uint8Array(sim.memory.buffer, address); return new TextDecoder().decode(b.subarray(0, b.indexOf(0))); };

const $ = id => document.getElementById(id);
const FALLS = ['', 'Washed out', 'Threw yourself over', 'Caught an edge', 'Landed too hard', 'Hit something solid'];
const WHY = ['', 'You leaned further than your edge could hold you up.',
  'Your edge dug in harder than your lean could match.', 'You were sliding sideways and the leading side dug in. Tilt that side up by weighting the other edge.',
  'Your legs could not soak up the drop.', 'Trees, rocks and the sides of boxes stop you dead.'];
// Every level in core/Courses.h, in play order. The number is its CourseId.
const LEVELS = Array.from({ length: sim.levelCount() }, (_, i) => ({ id: sim.levelId(i), name: words(sim.levelText(i, 1)), note: words(sim.levelText(i, 3)) }));
for (const l of LEVELS) { const b = document.createElement('button'); b.textContent = l.name; b.dataset.id = l.id; $('courses').insertBefore(b, $('note')); }

// Simulation axes (X forward, Y right, Z up) to three.js (X right, Y up, Z back).
const conv = (x, y, z) => new THREE.Vector3(y, z, -x);
function read() {
  const v = doubles(sim.state(), 26);
  return { pos: conv(v[0], v[1], v[2]), heading: conv(v[3], v[4], v[5]), up: conv(v[6], v[7], v[8]), edge: v[9], lean: v[10], speed: v[11],
    balanced: v[12], strain: v[13], slip: v[14], travel: v[15], fall: v[16], catching: v[17] > 0, maxLean: v[18],
    airborne: v[19] > 0, airTime: v[20], load: v[21], course: built, hold: v[22], slipAngle: v[23], skid: v[24], pile: v[25] };
}

// ---------- scene ----------
const renderer = new THREE.WebGLRenderer({ antialias: true });
renderer.setPixelRatio(Math.min(devicePixelRatio, 1.5));
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.PCFShadowMap;
renderer.outputColorSpace = THREE.LinearSRGBColorSpace; // the ink pass works in display colours
document.body.prepend(renderer.domElement);
const scene = new THREE.Scene();
scene.background = new THREE.Color().setRGB(0.8, 0.8, 0.8, THREE.LinearSRGBColorSpace); // bare paper
const WORLD_UP = new THREE.Vector3(0, 1, 0);
const camera = new THREE.PerspectiveCamera(62, 1, 0.1, 6000);
const sky = new THREE.AmbientLight(0xffffff), toSun = new THREE.Vector3(); scene.add(sky);
const sun = new THREE.DirectionalLight(0xffffff);
sun.castShadow = true;
sun.shadow.mapSize.set(2048, 2048);
Object.assign(sun.shadow.camera, { left: -14, right: 14, top: 14, bottom: -14, near: 1, far: 90 });
sun.shadow.bias = -0.0005;
scene.add(sun, sun.target);
const look = await Look.load(renderer, sim);
scene.add(look.patch, look.spray, look.flakes);
let lightId = 0;
function shadows() { // of the land and the trees, which never move
  const from = sim.shade(lightId), size = Array.from(doubles(sim.shadeSize(), 5));
  look.setShade(new Uint8Array(sim.memory.buffer, from, size[0] * size[1]).slice(), size);
}
function light(i) { // one of the times of day in core/Daylight.h
  const [x, y, z, , facing, shade, mist, wash, snowfall] = doubles(sim.daylight(i), 9);
  toSun.copy(conv(x, y, z)); sun.intensity = facing * Math.PI; sky.intensity = shade * Math.PI; // a Lambert surface gives back a pi-th
  look.setLight({ toSun: [x, y, z], mist, wash, snowfall }); lightId = i; shadows();
}
$('light').onchange = e => { light(e.target.selectedIndex); // until another path is picked
  e.target.blur(); };

// ---------- courses ----------
const KIND = { ramp: 0, lead: 1, box: 2, rock: 3, trunk: 4 };
// Plain greys: the ink pass turns the dark ones to ink and leaves the pale ones as paper.
const grey = v => new THREE.MeshLambertMaterial({ color: new THREE.Color().setRGB(v, v, v, THREE.LinearSRGBColorSpace), side: THREE.DoubleSide });
const snowMat = look.snow;
const metalMat = grey(0.12), rockMat = grey(0.2);
const world = new THREE.Group(); scene.add(world);

// A packed model: whole numbers, `scale` to the metre, on the simulation's axes.
function geometry(m, scale) {
  const g = new THREE.BufferGeometry(), p = unpack(m.position, Int16Array), n = unpack(m.normal, Int8Array), pos = new Float32Array(p.length), nor = new Float32Array(p.length);
  for (let i = 0; i < p.length; i += 3) {
    pos[i] = p[i + 1] / scale; pos[i + 1] = p[i + 2] / scale; pos[i + 2] = -p[i] / scale;
    nor[i] = n[i + 1] / 127; nor[i + 1] = n[i + 2] / 127; nor[i + 2] = -n[i] / 127;
  }
  g.setAttribute('position', new THREE.BufferAttribute(pos, 3)); g.setAttribute('normal', new THREE.BufferAttribute(nor, 3));
  g.setIndex(new THREE.BufferAttribute(unpack(m.index, Uint32Array), 1));
  return g;
}

// Tree vertices carry ink: how dense, how loose the wash is, and how much bare paper shows.
const treeInk = new THREE.MeshLambertMaterial({ vertexColors: true });
const treeShapes = ['SM_Fir_Tall', 'SM_Fir_Slim', 'SM_Fir_Wide', 'SM_Fir_Young', 'SM_Pine_Twisted'].map(name => {
  const m = models.trees[name + '_1'], g = geometry(m, 3000), ink = unpack(m.ink, Uint8Array), tone = new Float32Array(ink.length);
  for (let i = 0; i < ink.length; i += 3) tone.fill(0.04 + 0.5 * (1 - ink[i] / 255) + 0.25 * ink[i + 2] / 255, i, i + 3);
  g.setAttribute('color', new THREE.BufferAttribute(tone, 3));
  return g;
});
let courseId = 0, built = ''; // the path picked for free riding, and what the scene shows
const mountain = new MountainView(sim, mountainBin, scene, look.snow, treeShapes, treeInk, conv);
const MOUNTAIN = mountain.id;

// A grid over a rectangle of the course, following `heightAt`.
function sheet(x0, x1, y0, y1, step, heightAt, material, skirt) {
  const nx = Math.max(2, Math.ceil((x1 - x0) / step)), ny = Math.max(2, Math.ceil((y1 - y0) / step));
  const pos = [], ice = [], idx = [], rim = skirt ? 1 : 0;
  for (let i = -rim; i <= nx + rim; i++) for (let j = -rim; j <= ny + rim; j++) {
    const ci = Math.max(0, Math.min(nx, i)), cj = Math.max(0, Math.min(ny, j)), side = ci !== i || cj !== j;
    const x = x0 + (x1 - x0) * ci / nx, y = y0 + (y1 - y0) * cj / ny;
    pos.push(...conv(x, y, side ? sim.hill(x, y) - 0.1 : heightAt(x, y)).toArray()); // the rim drops to the snow
    ice.push(skirt ? -1 : sim.ice(x, y)); // below 0 marks a shape standing on the hill
  }
  const row = ny + 1 + 2 * rim;
  for (let i = 0; i < nx + 2 * rim; i++) for (let j = 0; j < row - 1; j++) { const a = i * row + j; idx.push(a, a + 1, a + row, a + 1, a + row + 1, a + row); }
  let geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
  geo.setAttribute('ice', new THREE.Float32BufferAttribute(ice, 1));
  geo.setIndex(idx);
  if (skirt) geo = geo.toNonIndexed(); // crisp edges
  geo.computeVertexNormals();
  const mesh = new THREE.Mesh(geo, material); mesh.receiveShadow = true; mesh.castShadow = !!skirt; world.add(mesh);
}

function pole(x, y, color) {
  const m = new THREE.Mesh(new THREE.CylinderGeometry(0.05, 0.05, 1.8, 8), grey(color));
  m.position.copy(conv(x, y, sim.hill(x, y) + 0.9)); m.castShadow = true; world.add(m);
}

// Trees on the run come from the course, the rest from core/Scenery.h. Each is x, y, z, yaw, scale, kind.
function forest(places) {
  const m = new THREE.Matrix4(), q = new THREE.Quaternion();
  treeShapes.forEach((shape, kind) => {
    const mine = places.filter(p => p[5] === kind), mesh = new THREE.InstancedMesh(shape, treeInk, mine.length);
    mine.forEach(([x, y, z, yaw, k], n) => mesh.setMatrixAt(n, m.compose(conv(x, y, z), q.setFromAxisAngle(WORLD_UP, -yaw), new THREE.Vector3(k, k, k))));
    mesh.frustumCulled = false; world.add(mesh); // their shadows are in the shade map
  });
}

// ---------- the mountain around the run, from core/Scenery.h ----------
const CHAIR = 4, propInk = new THREE.MeshLambertMaterial({ vertexColors: true });
const ACROSS = new THREE.Vector3(1, 0, 0), placed = new THREE.Matrix4(), turned = new THREE.Quaternion(), tilted = new THREE.Quaternion(), sized = new THREE.Vector3();
let chairs = null;
function shape(i, snow) {
  const n = sim.shapeVertexCount(i), v = new Float32Array(sim.memory.buffer, sim.shapeVertices(i), n * 7), g = new THREE.BufferGeometry();
  const pos = new Float32Array(n * 3), nor = new Float32Array(n * 3), tone = new Float32Array(n * 3);
  for (let k = 0; k < n; k++) { const a = k * 7; pos.set([v[a + 1], v[a + 2], -v[a]], k * 3); nor.set([v[a + 4], v[a + 5], -v[a + 3]], k * 3); tone.fill(v[a + 6], k * 3, k * 3 + 3); }
  g.setAttribute('position', new THREE.BufferAttribute(pos, 3)); g.setAttribute('normal', new THREE.BufferAttribute(nor, 3));
  if (snow) g.setAttribute('ice', new THREE.BufferAttribute(new Float32Array(n), 1)); else g.setAttribute('color', new THREE.BufferAttribute(tone, 3));
  g.setIndex(new THREE.BufferAttribute(new Uint32Array(sim.memory.buffer, sim.shapeIndices(i), sim.shapeIndexCount(i)).slice(), 1));
  return g;
}
function stand(mesh, address, count) {
  const v = doubles(address, count * 6);
  for (let i = 0; i < count; i++) {
    const [x, y, z, yaw, k, tilt] = v.subarray(i * 6, i * 6 + 6);
    turned.setFromAxisAngle(WORLD_UP, -yaw).multiply(tilted.setFromAxisAngle(ACROSS, tilt));
    mesh.setMatrixAt(i, placed.compose(conv(x, y, z), turned, sized.set(k, k, k)));
  }
  mesh.instanceMatrix.needsUpdate = true;
}
function beside() {
  const kinds = sim.shapeKinds();
  for (let i = 0; i < kinds; i++) {
    const count = i === CHAIR ? sim.chairCount() : sim.placementCount(i), mesh = new THREE.InstancedMesh(shape(i), propInk, count);
    if (i === CHAIR) chairs = mesh; else stand(mesh, sim.placementList(i), count);
    mesh.frustumCulled = false; world.add(mesh);
  }
  const land = new THREE.Mesh(shape(kinds, true), snowMat); land.receiveShadow = true; land.frustumCulled = false;
  world.add(land, new THREE.Mesh(shape(kinds + 1), propInk));
}
function runLift(seconds) { if (chairs) stand(chairs, sim.chairs(seconds), chairs.count); }

// Draws the course the simulation has just loaded.
function buildCourse(id, steepness, count) {
  if (built === id + ',' + steepness) return;
  built = id + ',' + steepness; look.course = null; // the fine snow under the rider is laid afresh too
  world.traverse(o => { if (o.isInstancedMesh) o.dispose(); if (!treeShapes.includes(o.geometry)) o.geometry?.dispose(); }); world.clear();
  const open = id === MOUNTAIN; mountain.show(open); look.onMountain = open; look.shared.oldTracks.value = open ? 0 : 1; look.shared.hole.value.x = 1e9; chairs = null;
  light(sim.lightFor(id)); $('light').selectedIndex = lightId;
  if (open) return;
  const length = sim.courseLength();
  sheet(-25, length + 120, -62, 62, 0.8, (x, y) => sim.hill(x, y),
    snowMat, false);
  const trees = [];
  for (let i = 0; i < count; i++) {
    const [kind, x0, x1, y0, y1] = doubles(sim.feature(i), 6);
    if (kind === KIND.trunk) continue; // core/Scenery.h plants a tree there
    const e = 0.001;
    sheet(x0 + e, x1 - e, y0 + e, y1 - e, kind === KIND.rock ? 0.15 : 0.4, (x, y) => { const z = sim.height(x, y); return z > sim.hill(x, y) + 1e-6 ? z + 0.005 : z - 0.1; }, kind === KIND.box ? metalMat : kind === KIND.rock ? rockMat : snowMat, true);
  }
  for (let i = 0; i < sim.treeCount(); i++) trees.push(doubles(sim.tree(i), 6).slice());
  forest(trees); beside();
  for (let i = 0; i < sim.poleCount(); i++) { const [x, y] = doubles(sim.pole(i), 2); pole(x, y, 0.03); }
}

// What a lesson marks on the snow, in the red that the ink pass keeps.
const marks = new THREE.Group(); scene.add(marks);
const markMat = new THREE.MeshBasicMaterial({ color: new THREE.Color().setRGB(0.75, 0.1, 0.05, THREE.LinearSRGBColorSpace), side: THREE.DoubleSide });
function strip(x0, x1, y0, y1) {
  const nx = Math.ceil((x1 - x0) / 0.5), ny = Math.ceil((y1 - y0) / 0.5), g = new THREE.PlaneGeometry(1, 1, ny, nx), p = g.attributes.position;
  for (let i = 0; i < p.count; i++) { const x = x0 + (x1 - x0) * (p.getY(i) + 0.5), y = y0 + (y1 - y0) * (p.getX(i) + 0.5); p.setXYZ(i, y, sim.hill(x, y) + 0.05, -x); }
  marks.add(new THREE.Mesh(g, markMat));
}
function flag(x, y) {
  const m = new THREE.Mesh(new THREE.CylinderGeometry(0.06, 0.06, 1.6, 8), markMat);
  m.position.copy(conv(x, y, sim.hill(x, y) + 0.8)); marks.add(m);
}
function drawMarks() {
  marks.children.forEach(m => m.geometry.dispose()); marks.clear();
  const [, , chosen, sx, sy] = spot();
  if (chosen) for (const side of [-1, 1]) strip(sx - 0.15, sx + 0.15, sy + side * 0.9 - 0.17, sy + side * 0.9 + 0.17); // a dab of paint on each side
  for (let i = 0; i < sim.lessonMarkCount(); i++) {
    const [kind, x, y, length, width] = doubles(sim.lessonMark(i), 5), x0 = x - length / 2, x1 = x + length / 2, y0 = y - width / 2, y1 = y + width / 2, w = 0.3;
    flag(x0, y0); flag(x0, y1);
    if (kind !== 0) continue; // a gate is only its two poles
    flag(x1, y0); flag(x1, y1);
    strip(x0, x0 + 3 * w, y0, y1); strip(x1 - 3 * w, x1, y0, y1); // wide enough to see from the start
    strip(x0, x1, y0, y0 + w); strip(x0, x1, y1 - w, y1);
  }
}

// The rider: one skinned model, board and scarf included, with every bone placed by core/RiderPose.h.
const rider = new THREE.Group(); scene.add(rider);
let coat;
const BONES = sim.boneCount(), rest = doubles(sim.restBones(), BONES * 3).slice();
const bones = Array.from({ length: BONES }, () => { const b = new THREE.Bone(); rider.add(b); return b; });
{
  const g = geometry(models.rider, 10000), weight = Float32Array.from(unpack(models.rider.weight, Uint8Array));
  for (let i = 0; i < weight.length; i += 4) { const all = weight[i] + weight[i + 1] + weight[i + 2] + weight[i + 3]; for (let k = 0; k < 4; k++) weight[i + k] /= all; }
  g.setAttribute('uv', new THREE.BufferAttribute(unpack(models.rider.uv, Uint16Array), 2, true));
  g.setAttribute('skinIndex', new THREE.BufferAttribute(unpack(models.rider.joint, Uint8Array), 4));
  g.setAttribute('skinWeight', new THREE.BufferAttribute(weight, 4));
  const paint = await new THREE.TextureLoader().loadAsync(models.paint); paint.anisotropy = 8; // already in display colours
  const mesh = new THREE.SkinnedMesh(g, coat = new THREE.MeshLambertMaterial({ map: paint }));
  mesh.castShadow = true; mesh.frustumCulled = false; rider.add(mesh);
  mesh.bind(new THREE.Skeleton(bones, bones.map((_, i) => new THREE.Matrix4().setPosition(conv(rest[i * 3], rest[i * 3 + 1], rest[i * 3 + 2]).negate()))), new THREE.Matrix4());
}
function pose(input, dt) {
  const v = doubles(sim.pose(input.lean, input.left, input.right, input.twist ?? 0, dt), BONES * 7);
  bones.forEach((b, i) => { const k = i * 7; b.position.set(v[k + 1], v[k + 2], -v[k]); b.quaternion.set(-v[k + 4], -v[k + 5], v[k + 3], v[k + 6]); });
}

// ---------- input ----------
const keys = new Set();
addEventListener('keydown', e => {
  if (e.ctrlKey || e.metaKey || (e.target.tagName === 'INPUT' && /^(Arrow|Page|Home|End|Tab)/.test(e.code))) return; // a slider that was just moved keeps its own keys
  keys.add(e.code); usingPad = false;
  if (e.code === 'Space') e.preventDefault();
  if (e.repeat) return;
  press(e.code);
  if (/^Digit[0-9]$/.test(e.code)) choose(e.code === 'Digit0' ? MOUNTAIN : LEVELS[+e.code[5] - 1].id);
  if (e.code === 'KeyM') mountain.togglePanel();
  if (e.code === 'Space') again();
  if (e.code === 'KeyR') { if (lesson.passed) nextLesson(); else reset(); }
  if (e.code === 'KeyF') saveSpot();
  if (e.code === 'KeyN') nextLesson();
  if (e.code === 'KeyV' && lastFall) lookBack(!looking);
  if (e.code === 'KeyB' && lesson.active) choose(courseId);
});
addEventListener('keyup', e => keys.delete(e.code));
addEventListener('blur', () => keys.clear());
// Keyboard: each control keeps an analog value. A tap moves it one step, holding ramps it,
// and it eases back to 0 once released. It eases faster the higher it is, so a steady
// tapping rhythm settles at a steady partial amount, and faster tapping holds more.
const HOLD_AFTER = 0.1, RAMP = 1.6, CROSS = 5;
const axis = (neg, pos) => ({ neg, pos, value: 0, held: 0 });
const keyLean = axis('KeyA', 'KeyD'), keyFeet = axis('KeyJ', 'KeyL'), keyTwist = axis('KeyQ', 'KeyE');
const limit = v => Math.max(-1, Math.min(1, v));
function press(code) {
  for (const a of [keyLean, keyFeet, keyTwist]) if (code === a.neg || code === a.pos) { a.value = limit(a.value + (code === a.pos ? 1 : -1) * +$('tap').value); a.held = 0; }
}
function updateKeys(a, dt, release = +$('ease').value) {
  const dir = (keys.has(a.pos) ? 1 : 0) - (keys.has(a.neg) ? 1 : 0);
  if (dir) {
    a.held += dt;
    if (a.held > HOLD_AFTER) a.value = limit(a.value + dir * (a.value * dir < 0 ? CROSS : RAMP) * dt); // changing sides is quick
  } else {
    a.value *= Math.exp(-release * dt);
    if (Math.abs(a.value) < 0.01) a.value = 0;
  }
  return a.value;
}
let padWas = [], pad = null, usingPad = false, device = 0;
function readInput(dt) {
  pad = [...(navigator.getGamepads?.() ?? [])].find(p => p && p.mapping === 'standard') ?? [...(navigator.getGamepads?.() ?? [])].find(Boolean) ?? null;
  let lean = updateKeys(keyLean, dt);
  const feet = updateKeys(keyFeet, dt);
  let twist = updateKeys(keyTwist, dt, 10); // lets go quickly, so the board stays where you turned it
  let left = Math.max(0, -feet), right = Math.max(0, feet);
  if (pad) {
    const dead = 0.08, stick = (x, other) => Math.abs(x ?? 0) > dead ? Math.sign(x) * (Math.abs(x) - dead) / (1 - dead) : other;
    lean = stick(pad.axes[0], lean); twist = stick(pad.axes[2], twist);
    left = Math.max(left, pad.buttons[6]?.value ?? 0); right = Math.max(right, pad.buttons[7]?.value ?? 0);
    const down = [0, 1, 3, 2, 12].map(i => !!pad.buttons[i]?.pressed), hit = down.map((d, i) => d && !padWas[i]); padWas = down;
    if (hit[0]) again(); else if (hit[1] && lesson.active) choose(courseId); else if (hit[2]) nextLesson(); else if (hit[3]) { if (lastFall) lookBack(!looking); else saveSpot(); } else if (hit[4]) reset();
    if (pad.buttons.some(b => b.pressed || b.value > 0.1) || [0, 2].some(i => Math.abs(pad.axes[i] ?? 0) > 0.3)) usingPad = true;
  }
  // 0 keyboard, 1 PlayStation, 2 Xbox, whichever was touched last. An Xbox pad can also call itself a "Wireless Controller".
  const now = !pad || !usingPad ? 0 : /DualSense|054c|Wireless Controller/i.test(pad.id) && !/xbox|045e/i.test(pad.id) ? 1 : 2;
  if (now !== device) { device = now; stance(); }
  $('pad').textContent = pad ? 'Gamepad connected' : 'No gamepad detected, using the keyboard.';
  return { lean, left, right, twist };
}
let rumbleAt = 0;
function rumble(strong, weak, ms) { pad?.vibrationActuator?.playEffect?.('dual-rumble', { duration: ms, strongMagnitude: strong, weakMagnitude: weak })?.catch?.(() => {}); }

// ---------- run ----------
let lastFall = 0, rideTime = 0, finished = 0, jump = 0;
const camDir = new THREE.Vector3(0, 0, -1), up = new THREE.Vector3(0, 1, 0), camFrom = new THREE.Vector3();
function reset() {
  stance();
  mountain.press();
  if (lesson.active) sim.lessonRetry(); else sim.reset(2);
  if (startAt && !lesson.active && courseId === MOUNTAIN) sim.startOn(startAt[0], startAt[1], 5);
  settle();
}
function settle() { // the rider has just been put somewhere
  const s = read(), x = -s.pos.z, y = s.pos.x; up.copy(s.up); camFrom.copy(s.pos);
  if (startAt && courseId === MOUNTAIN) camDir.copy(s.heading); else camDir.copy(conv(1, 0, sim.hill(x + 1, y) - sim.hill(x, y))).normalize(); // down the hill, even when the board points across
  keyLean.value = keyFeet.value = keyTwist.value = 0; lastFall = 0; rideTime = 0; finished = 0; jump = 0;
  $('msg').hidden = true; saved = ''; drawMarks(); showLesson(); lookBack(looking);
}
// A spot on the hill to go back to, from core/SavedSpot.h. Without one of the player's own, the ride keeps some.
const spot = () => doubles(sim.spotView(), 6).slice();
function saveSpot() { if (sim.spotSave()) drawMarks(); }
function back() { settle(); rideTime = spot()[5]; }
function showSpot() {
  const [strength] = spot(); $('spot').hidden = lastFall > 0 || strength <= 0; $('spot').style.opacity = strength;
  write('spot', words(sim.spotLine()).replace('Cross', '✕'));
}
// What the coach says would have saved the last fall, and a look back at it for whoever asks.
let saved = '', looking = false;
function lookBack(on) {
  looking = on;
  const fallen = lastFall > 0 && sim.coachGlimpses() > 30;
  $('lookback').hidden = !(on && fallen); document.body.classList.toggle('looking', on && fallen);
  if (on && fallen) drawFall($('fall'), Array.from({ length: sim.coachGlimpses() }, (_, i) => doubles(sim.coachGlimpse(i), 4).slice()), $('goofy').checked, saved);
}
function choose(id) {
  if (lesson.active) { sim.lessonLeave(); drawMarks(); folded.forEach(p => { p.open = true; }); }
  courseId = id;
  const steepness = +$('slope').value;
  buildCourse(id, steepness, sim.load(id, steepness));
  document.querySelectorAll('#courses button').forEach(b => b.setAttribute('aria-pressed', +b.dataset.id === id));
  $('note').textContent = LEVELS.find(l => l.id === id).note;
  lesson = readLesson(); listLessons(); reset();
}

// ---------- lessons ----------
const LESSONS = sim.lessonCount(), KEEP = 'snowboard-lesson-stars', starText = n => '★'.repeat(n);
let folded = []; // panels that were open before the lesson
function readLesson() {
  const v = doubles(sim.lessonView(), 14).slice(), text = i => words(sim.lessonText(i));
  return { id: v[0], progress: v[1], step: v[2], steps: v[3], active: v[4] > 0, passed: v[5] > 0, failed: v[6] > 0, good: v[7] > 0, stars: v[8], fault: v[9],
    edgeFrom: v[10], edgeTo: v[11], course: v[12], steepness: v[13], title: text(0), say: text(1), fix: text(2), result: text(3), tip: text(4), brief: text(5) };
}
let lesson = readLesson();
try { const kept = JSON.parse(localStorage.getItem(KEEP)) ?? {}; for (let i = 0; i < LESSONS; i++) sim.lessonSetBest(i, Math.max(0, Math.min(3, kept[words(sim.lessonTitle(i))] | 0))); } catch {}
for (let i = 0; i < LESSONS; i++) {
  const b = document.createElement('button'), name = document.createElement('span'), stars = document.createElement('span');
  name.textContent = i + 1 + '. ' + words(sim.lessonTitle(i)); stars.className = 'stars'; b.title = words(sim.lessonTeaches(i));
  b.append(name, stars); b.onclick = () => { startLesson(i); b.blur(); }; $('list').append(b);
}
function listLessons() {
  let done = 0;
  [...$('list').children].forEach((b, i) => { const n = sim.lessonBest(i); done += n > 0; b.lastChild.textContent = starText(n); b.lastChild.ariaLabel = n + ' of 3 stars'; b.setAttribute('aria-current', lesson.active && lesson.id === i); });
  $('tally').textContent = done + ' of ' + LESSONS;
}
function startLesson(i) {
  const panels = [...document.querySelectorAll('.side details')];
  if (!lesson.active) folded = panels.filter(p => p.open);
  panels.forEach(p => { p.open = false; });
  stance(); sim.lessonChoose(i); lesson = readLesson();
  buildCourse(lesson.course, lesson.steepness, sim.featureCount()); drawMarks(); listLessons(); settle();
}
function nextLesson() {
  if (lesson.active) { if (lesson.id + 1 < LESSONS) startLesson(lesson.id + 1); else choose(courseId); return; }
  let i = 0; while (i < LESSONS && sim.lessonBest(i)) i++;
  startLesson(i % LESSONS);
}
function again() { if (lesson.passed) nextLesson(); else if (sim.spotBack()) back(); else reset(); }

// Text with controls in square brackets, such as [J], drawn as keycaps.
function write(id, text) {
  const e = $(id); if (e.said === text) return; e.said = text;
  e.replaceChildren(...text.split(/\[(.*?)\]/).map((t, i) => { if (i % 2 === 0) return t; const k = document.createElement('kbd'); k.textContent = t; return k; }));
}
function showLesson() {
  const was = lesson, l = lesson = readLesson();
  $('card').hidden = !l.active; $('courses').hidden = l.active;
  for (const [id, side] of [['bandLeft', -1], ['bandRight', 1]]) {
    // The bars show the trigger, so undo the simulation's trigger curve.
    const [a, b] = [l.edgeFrom, l.edgeTo].map(v => Math.pow(Math.max(0, v * side) / 1.05, 1 / 1.3) * 100).sort((p, q) => p - q), band = $(id);
    band.hidden = !(l.active && !l.passed && !l.failed && b > 0); band.style[side < 0 ? 'right' : 'left'] = a + '%'; band.style.width = b - a + '%';
  }
  if (l.passed && !was.passed) listLessons();
  if (!l.active) return;
  const over = l.passed || l.failed;
  $('card').className = 'p' + (l.passed ? ' passed' : l.failed ? ' failed' : l.good ? ' good' : '');
  $('doing').hidden = over; $('after').hidden = !over;
  if (!over) {
    write('title', l.id + 1 + '. ' + l.title); write('say', $('learn').checked ? l.say : l.brief); write('fix', l.fix);
    $('done').style.width = l.progress * 100 + '%';
    if ($('dots').children.length !== l.steps) $('dots').replaceChildren(...Array.from({ length: l.steps }, () => document.createElement('i')));
    [...$('dots').children].forEach((d, i) => { d.className = i < l.step ? 'on' : i === l.step ? 'now' : ''; }); $('dots').hidden = l.steps < 2;
    return;
  }
  const [button, skip, free, look] = [['Space', 'N', 'B', 'V'], ['✕', '△', '○', '□'], ['A', 'Y', 'B', 'X']][device], last = l.id + 1 === LESSONS;
  write('verdict', l.passed ? 'Got it' : l.result); write('result', l.passed ? l.result : ''); write('tip', saved || l.tip);
  $('won').hidden = !l.passed;
  if (l.passed && !was.passed) {
    const rest = document.createElement('i'); rest.textContent = starText(3 - l.stars); $('won').replaceChildren(starText(l.stars), rest); $('won').ariaLabel = l.stars + ' of 3 stars';
    try { localStorage.setItem(KEEP, JSON.stringify(Object.fromEntries(Array.from({ length: LESSONS }, (_, i) => [words(sim.lessonTitle(i)), sim.lessonBest(i)])))); } catch {}
  }
  write('go', l.failed ? `[${button}] ${spot()[1] ? 'back to your spot   [' + (device ? 'D-pad up' : 'R') + '] start again' : 'try again'}   ${saved ? `[${look}] look back   ` : ''}[${skip}] skip   [${free}] ride free` : last ? `[${button}] ride free` : `[${button}] next lesson   [${free}] ride free`);
}
document.querySelectorAll('#courses button').forEach(b => { b.onclick = () => { choose(+b.dataset.id); b.blur(); }; });
// Stance only changes which way the rider faces and what each side is called.
function stance() {
  const goofy = $('goofy').checked, names = goofy ? ['Toes', 'Heels'] : ['Heels', 'Toes'];
  sim.rider(goofy ? 1 : 0, $('twos').checked ? 12 : 0); sim.lessonSetup(goofy ? 1 : 0, device);
  document.querySelectorAll('.leftName').forEach(e => { e.textContent = names[0]; });
  document.querySelectorAll('.rightName').forEach(e => { e.textContent = names[1]; });
}
function tune() {
  sim.tune(+$('balance').value, +$('bite').value, +$('sidecut').value);
  for (const id of ['slope', 'balance', 'bite', 'sidecut', 'tap', 'ease']) $(id + 'V').textContent = $(id).value;
}
for (const id of ['balance', 'bite', 'sidecut', 'tap', 'ease']) $(id).oninput = tune;
$('slope').onchange = () => { tune(); if (!lesson.active) choose(courseId); }; // a lesson has its own slope
document.querySelectorAll('summary').forEach(e => { e.onclick = () => e.blur(); });
const quiet = () => document.body.classList.toggle('quiet', !$('learn').checked);
$('learn').onchange = e => { quiet(); showLesson(); e.target.blur(); }; quiet();
$('twos').onchange = e => { stance(); e.target.blur(); };
$('goofy').onchange = e => { reset(); e.target.blur(); };
for (let i = 1; i < FALLS.length; i++) for (const side of ['heels', 'toes']) $('show').append(new Option(`${FALLS[i]}, ${side}`, `${i} ${side}`));
$('show').onchange = e => { // from wherever the rider is
  const [kind, side] = e.target.value.split(' '), toes = side === 'toes' ? 1 : -1; e.target.selectedIndex = 0; e.target.blur();
  if (read().fall) reset(); showFall(+kind, toes); };
const showFall = (kind, toes) => sim.showFall(kind, toes * ($('goofy')?.checked ? -1 : 1));
$('reset').onclick = e => { reset(); e.target.blur(); };

function draw(s, input, dt) {
  up.lerp(s.up, 1 - Math.exp(-dt / 0.05)).normalize();
  const fwd = s.heading.clone().normalize(), right = new THREE.Vector3().crossVectors(fwd, up).normalize();
  rider.position.copy(s.pos); coat.color.setScalar(sim.onRider());
  rider.quaternion.setFromRotationMatrix(new THREE.Matrix4().makeBasis(right, up, fwd.clone().negate()));
  pose(input, dt);
  rider.position.addScaledVector(up, -sim.snowSink());
  look.update(s, camera); runLift(performance.now() / 1000); lookAround(s);

  sun.position.copy(s.pos).addScaledVector(toSun, 37); sun.target.position.copy(s.pos);
  // Follow where the rider is going, not where the board points, so a stop keeps the hill in view.
  const moved = s.pos.clone().sub(camFrom); camFrom.copy(s.pos);
  if (!s.fall && dt > 0 && s.speed > 1 && moved.lengthSq() > 1e-8) camDir.lerp(moved.normalize(), 1 - Math.exp(-dt / 0.45)).normalize();
  camera.position.copy(s.pos).addScaledVector(camDir, -4.6).addScaledVector(WORLD_UP, 2.2);
  camera.position.y = Math.max(camera.position.y, sim.hill(-camera.position.z, camera.position.x) + 0.9); // stay out of the banks
  camera.lookAt(s.pos.clone().addScaledVector(WORLD_UP, 0.1).addScaledVector(camDir, 1));

  // Gauges, in the direction of travel like the stick.
  const at = v => 50 + 50 * Math.max(-1, Math.min(1, v));
  $('lean').style.left = at(s.lean * s.travel / s.maxLean) + '%'; $('want').style.left = at(input.lean) + '%';
  $('ideal').style.left = at(s.balanced * s.travel / s.maxLean) + '%'; $('ideal').hidden = !$('hint').checked;
  $('left').style.width = input.left * 100 + '%'; $('right').style.width = input.right * 100 + '%';
  $('twist').style.left = at(input.twist ?? 0) + '%';
  $('slip').textContent = s.airborne || s.speed < 0.6 ? '' : Math.round(s.slipAngle * 57.3) + '° slip' + (s.skid > 0.5 ? ', skidding' : s.skid > 0.05 ? ', breaking loose' : '') + (Math.abs(s.pile) > 0.4 ? ', snow piling up' : '');
  $('strain').style.width = Math.min(1, s.strain) * 100 + '%'; $('strain').style.background = s.strain > 1 ? '#d43d2a' : s.strain > 0.6 ? '#d98a1f' : '#3c8f63';
  $('speed').textContent = Math.round(s.speed * 3.6) + ' km/h' + (s.travel < 0 ? ', switch' : '');
  $('time').textContent = lesson.active ? '' : (finished ? 'Finished in ' + finished.toFixed(1) : rideTime.toFixed(1)) + ' s' + (jump > 0.15 ? ', last jump ' + jump.toFixed(1) + ' s' : '');
}

// #trail=2 starts on that trail, and &at=100 that many metres along it.
const wanted = new URLSearchParams(location.hash.slice(1));
let startAt = wanted.has('trail') ? [+wanted.get('trail'), +(wanted.get('at') ?? 0)] : null;
mountain.onPick = at => { startAt = at; reset(); };
addEventListener('pagehide', () => mountain.press());
let hideFound = 0;
function lookAround(s) {
  const x = -s.pos.z, y = s.pos.x, name = mountain.discover(x, y);
  mountain.update(x, y); mountain.mark(x, y);
  if (name) { $('found').textContent = name; $('found').hidden = false; clearTimeout(hideFound); hideFound = setTimeout(() => { $('found').hidden = true; }, 3500); }
}

const DT = 1 / 120; let acc = 0, last = performance.now();
function tick(dt, input) {
  acc += dt;
  while (acc >= DT) { sim.step(input.lean, input.left, input.right, input.twist ?? 0); acc -= DT; }
  const s = read();
  if (!s.fall) rideTime += dt;
  if (s.airborne) jump = s.airTime;
  if (!finished && !s.fall && -s.pos.z > sim.courseLength()) finished = rideTime;
  if (s.fall && !lastFall) { lastFall = s.fall; saved = words(sim.coachLine()); $('why').textContent = FALLS[s.fall]; write('detail', saved || WHY[s.fall]); const [go, view] = [['Space', 'V'], ['✕', '□'], ['A', 'X']][device];
    write('again', (spot()[1] ? `[${go}] back to your spot   [${device ? 'D-pad up' : 'R'}] from the top` : `[${go}] go again`) + `   [${view}] look back`);
     lookBack(looking); $('msg').hidden = lesson.active; rumble(1, 1, 350); }
  const now = performance.now();
  if (!s.fall && now > rumbleAt && s.strain > 0.6) { rumble(s.catching ? 0.9 : 0, Math.min(1, (s.strain - 0.6) * 1.2), 90); rumbleAt = now + 80; }
  hear(doubles(sim.sounds(), 11));
  if (lesson.active) showLesson();
  showSpot(); draw(s, input, dt); return s;
}
function resize() { renderer.setSize(innerWidth, innerHeight); look.resize(); camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix(); }
addEventListener('resize', resize); resize(); tune(); choose(startAt ? MOUNTAIN : 0);
if (location.hash.includes('lesson')) nextLesson();
const manual = location.hash.includes('manual'); // stepped by a test instead of the clock
function frame(now) { const dt = Math.min(0.05, (now - last) / 1000); last = now; tick(dt, readInput(dt)); look.render(scene, camera); requestAnimationFrame(frame); }
if (manual) window.rig = { showFall, spot, saveSpot, mountain, renderer, startAt: (trail, at) => { startAt = [trail, at]; reset(); }, startLesson, nextLesson, again, lesson: () => lesson, choose, light, sim, tick, reset, read, readInput, camera, render: () => look.render(scene, camera) }; else requestAnimationFrame(frame);
