// The game in a browser: input, drawing and feedback only. All physics is in core/BoardSim.h, and
// the menus and HUD are in core/GameUi.h. Add #tune to the address for the tuning panels.
import * as THREE from 'three';
import wasmBase64 from 'wasm';
import models from 'models';
import { Look } from './look.js';
import { hear, volume } from './sound.js';
import { Ui, keyName } from './ui.js';

const unpack = (text, Type) => new Type(Uint8Array.from(atob(text), c => c.charCodeAt(0)).buffer);
const bytes = unpack(wasmBase64, Uint8Array);
const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: { fd_close: () => 0, fd_seek: () => 0, fd_write: () => 0 } });
const sim = instance.exports;
sim._initialize?.();
// Numbers the simulation left at an address. Its memory can be replaced while it works, so the
// address is worked out before the memory is looked up.
const doubles = (address, count) => new Float64Array(sim.memory.buffer, address, count);

const $ = id => document.getElementById(id);
// Simulation axes (X forward, Y right, Z up) to three.js (X right, Y up, Z back).
const conv = (x, y, z) => new THREE.Vector3(y, z, -x);
function read() {
  const v = doubles(sim.state(), 26);
  return { pos: conv(v[0], v[1], v[2]), heading: conv(v[3], v[4], v[5]), up: conv(v[6], v[7], v[8]), edge: v[9], lean: v[10], speed: v[11],
    balanced: v[12], strain: v[13], slip: v[14], travel: v[15], fall: v[16], catching: v[17] > 0, maxLean: v[18],
    airborne: v[19] > 0, airTime: v[20], load: v[21], hold: v[22], slipAngle: v[23], skid: v[24], pile: v[25] };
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
const camera = new THREE.PerspectiveCamera(62, 1, 0.1, 1200);
scene.add(new THREE.AmbientLight(0xffffff, 1.6));
const sun = new THREE.DirectionalLight(0xffffff, 3.2);
sun.castShadow = true;
sun.shadow.mapSize.set(2048, 2048);
Object.assign(sun.shadow.camera, { left: -14, right: 14, top: 14, bottom: -14, near: 1, far: 90 });
sun.shadow.bias = -0.0005;
scene.add(sun, sun.target);
const look = await Look.load(renderer, sim);
const ui = await Ui.load($('ui'), sim);
scene.add(look.patch, look.spray);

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
let courseId = 0;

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

function forest(places) {
  const m = new THREE.Matrix4(), q = new THREE.Quaternion(), kinds = places.map((_, i) => { const r = rand(i * 3 + 7); return r > 0.955 ? 4 : r > 0.8 ? 3 : Math.floor(rand(i + 31) * 3); });
  treeShapes.forEach((shape, kind) => {
    const mine = places.map((p, i) => [...p, i]).filter(([, , i]) => kinds[i] === kind), mesh = new THREE.InstancedMesh(shape, treeInk, mine.length);
    mine.forEach(([x, y, i], n) => { const k = 0.85 + rand(i) * 0.35; mesh.setMatrixAt(n, m.compose(conv(x, y, sim.hill(x, y)), q.setFromAxisAngle(WORLD_UP, rand(i + 90) * 6.3), new THREE.Vector3(k, k, k))); });
    mesh.castShadow = true; mesh.frustumCulled = false; world.add(mesh);
  });
}
const rand = i => { const v = Math.sin(i * 127.1) * 43758.5453; return v - Math.floor(v); };

function buildCourse(id) {
  courseId = id;
  world.traverse(o => { if (!o.isInstancedMesh) o.geometry?.dispose(); }); world.clear();
  const count = sim.load(id, +$('slope').value), length = sim.courseLength();
  sheet(-25, length + 120, -62, 62, id === 3 ? 0.8 : 1, (x, y) => sim.hill(x, y),
    snowMat, false);
  const trees = [];
  for (let i = 0; i < count; i++) {
    const [kind, x0, x1, y0, y1] = doubles(sim.feature(i), 6);
    if (kind === KIND.trunk) { trees.push([(x0 + x1) / 2, (y0 + y1) / 2]); continue; }
    const e = 0.001;
    sheet(x0 + e, x1 - e, y0 + e, y1 - e, kind === KIND.rock ? 0.15 : 0.4, (x, y) => { const z = sim.height(x, y); return z > sim.hill(x, y) + 1e-6 ? z + 0.005 : z - 0.1; }, kind === KIND.box ? metalMat : kind === KIND.rock ? rockMat : snowMat, true);
  }
  for (let i = 0; i < 160; i++) trees.push([rand(i + 500) * (length + 110) - 10, (i % 2 ? 1 : -1) * (47 + rand(i) * 13)]); // lining the sides
  forest(trees);
  if (id === 3) for (let x = 14; x < length; x += 13.75) for (const k of [-1, 1]) pole(x, sim.centre(x) + k * 7.5, 0.03);
  for (let y = -10; y <= 10; y += 2) pole(length, (id === 3 ? sim.centre(length) : 0) + y, 0.03);
}

// The rider: one skinned model, board and scarf included, with every bone placed by core/RiderPose.h.
const rider = new THREE.Group(); scene.add(rider);
const BONES = sim.boneCount(), rest = doubles(sim.restBones(), BONES * 3).slice();
const bones = Array.from({ length: BONES }, () => { const b = new THREE.Bone(); rider.add(b); return b; });
{
  const g = geometry(models.rider, 10000), weight = Float32Array.from(unpack(models.rider.weight, Uint8Array));
  for (let i = 0; i < weight.length; i += 4) { const all = weight[i] + weight[i + 1] + weight[i + 2] + weight[i + 3]; for (let k = 0; k < 4; k++) weight[i + k] /= all; }
  g.setAttribute('uv', new THREE.BufferAttribute(unpack(models.rider.uv, Uint16Array), 2, true));
  g.setAttribute('skinIndex', new THREE.BufferAttribute(unpack(models.rider.joint, Uint8Array), 4));
  g.setAttribute('skinWeight', new THREE.BufferAttribute(weight, 4));
  const paint = await new THREE.TextureLoader().loadAsync(models.paint); paint.anisotropy = 8; // already in display colours
  const mesh = new THREE.SkinnedMesh(g, new THREE.MeshLambertMaterial({ map: paint }));
  mesh.castShadow = true; mesh.frustumCulled = false; rider.add(mesh);
  mesh.bind(new THREE.Skeleton(bones, bones.map((_, i) => new THREE.Matrix4().setPosition(conv(rest[i * 3], rest[i * 3 + 1], rest[i * 3 + 2]).negate()))), new THREE.Matrix4());
}
function pose(input, dt) {
  const v = doubles(sim.pose(input.lean, input.left, input.right, input.twist ?? 0, dt), BONES * 7);
  bones.forEach((b, i) => { const k = i * 7; b.position.set(v[k + 1], v[k + 2], -v[k]); b.quaternion.set(-v[k + 4], -v[k + 5], v[k + 3], v[k + 6]); });
}

// ---------- input ----------
// Keys go by the names Unreal gives them, as in GameUi's settings.
const keys = new Set();
addEventListener('keydown', e => {
  const name = keyName(e.code);
  if (!name || e.target.tagName === 'INPUT' || e.metaKey || (e.ctrlKey && !/^Control/.test(e.code))) return; // the browser's own shortcuts
  e.preventDefault(); keys.add(name);
  if (e.repeat) return;
  ui.key(name); if (!paused) press(name);
});
addEventListener('keyup', e => keys.delete(keyName(e.code)));
addEventListener('blur', () => keys.clear());
// Keyboard: each control keeps an analog value. A tap moves it one step, holding ramps it,
// and it eases back to 0 once released. It eases faster the higher it is, so a steady
// tapping rhythm settles at a steady partial amount, and faster tapping holds more.
const HOLD_AFTER = 0.1, RAMP = 1.6, CROSS = 5;
const axis = () => ({ neg: '', pos: '', value: 0, held: 0 });
const keyLean = axis(), keyFeet = axis(), keyTwist = axis();
const limit = v => Math.max(-1, Math.min(1, v));
function press(name) {
  for (const a of [keyLean, keyFeet, keyTwist]) if (name === a.neg || name === a.pos) { a.value = limit(a.value + (name === a.pos ? 1 : -1) * +$('tap').value); a.held = 0; }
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
let pad = null, fakePad = null; // a test can hold the fake one
function findPad() {
  const all = [...(navigator.getGamepads?.() ?? [])].filter(Boolean);
  pad = fakePad ?? all.find(p => p.mapping === 'standard') ?? all[0] ?? null;
}
function readInput(dt) {
  let lean = updateKeys(keyLean, dt);
  const feet = updateKeys(keyFeet, dt);
  let twist = updateKeys(keyTwist, dt, 10); // lets go quickly, so the board stays where you turned it
  let left = Math.max(0, -feet), right = Math.max(0, feet);
  if (pad) {
    const dead = 0.08, stick = (x, other) => Math.abs(x ?? 0) > dead ? Math.sign(x) * (Math.abs(x) - dead) / (1 - dead) : other;
    const [l, t] = ui.settings.swapSticks ? [2, 0] : [0, 2];
    lean = stick(pad.axes[l], lean); twist = stick(pad.axes[t], twist);
    left = Math.max(left, pad.buttons[6]?.value ?? 0); right = Math.max(right, pad.buttons[7]?.value ?? 0);
  }
  return { lean, left, right, twist };
}
let rumbleAt = 0;
function rumble(strong, weak, ms) { const k = ui.settings.rumble; if (k) pad?.vibrationActuator?.playEffect?.('dual-rumble', { duration: ms, strongMagnitude: strong * k, weakMagnitude: weak * k })?.catch?.(() => {}); }

// ---------- run ----------
let lastFall = 0, rideTime = 0, finished = 0, paused = true;
const HANDS_OFF = { lean: 0, left: 0, right: 0, twist: 0 }; let input = HANDS_OFF;
const camDir = new THREE.Vector3(0, 0, -1), up = new THREE.Vector3(0, 1, 0), camFrom = new THREE.Vector3();
function reset() {
  sim.reset(2);
  const s = read(); up.copy(s.up); camDir.copy(s.heading); camFrom.copy(s.pos);
  keyLean.value = keyFeet.value = keyTwist.value = 0; lastFall = 0; rideTime = 0; finished = 0; input = { ...HANDS_OFF };
}
function choose(id) { buildCourse(id); reset(); }
function applySettings() {
  const s = ui.settings;
  sim.rider(s.goofy ? 1 : 0, s.onTwos ? 12 : 0);
  volume(0.8 * s.volume); // the loops are mixed for 0.8, here and in Unreal
  [keyLean.neg, keyLean.pos, keyFeet.neg, keyFeet.pos, keyTwist.neg, keyTwist.pos] = s.keys;
}
function tune() {
  sim.tune(+$('balance').value, +$('bite').value, +$('sidecut').value);
  for (const id of ['slope', 'balance', 'bite', 'sidecut', 'tap', 'ease']) $(id + 'V').textContent = $(id).value;
}
for (const id of ['balance', 'bite', 'sidecut', 'tap', 'ease']) $(id).oninput = tune;
$('slope').onchange = () => { tune(); choose(courseId); };
$('reset').onclick = e => { reset(); e.target.blur(); };

function draw(s, input, dt) {
  up.lerp(s.up, 1 - Math.exp(-dt / 0.05)).normalize();
  const fwd = s.heading.clone().normalize(), right = new THREE.Vector3().crossVectors(fwd, up).normalize();
  rider.position.copy(s.pos);
  rider.quaternion.setFromRotationMatrix(new THREE.Matrix4().makeBasis(right, up, fwd.clone().negate()));
  pose(input, dt);
  rider.position.addScaledVector(up, -sim.snowSink());
  look.update(s, camera);

  sun.position.copy(s.pos).add(new THREE.Vector3(-26, 17, -20)); sun.target.position.copy(s.pos);
  // Follow where the rider is going, not where the board points, so a stop keeps the hill in view.
  const moved = s.pos.clone().sub(camFrom); camFrom.copy(s.pos);
  if (!s.fall && dt > 0 && s.speed > 1 && moved.lengthSq() > 1e-8) camDir.lerp(moved.normalize(), 1 - Math.exp(-dt / 0.45)).normalize();
  camera.position.copy(s.pos).addScaledVector(camDir, -4.6).addScaledVector(WORLD_UP, 2.2);
  camera.position.y = Math.max(camera.position.y, sim.hill(-camera.position.z, camera.position.x) + 0.9); // stay out of the banks
  camera.lookAt(s.pos.clone().addScaledVector(WORLD_UP, 0.1).addScaledVector(camDir, 1));
}

const DT = 1 / 120; let acc = 0, last = performance.now();
function tick(dt, input) {
  acc += dt;
  while (acc >= DT) { sim.step(input.lean, input.left, input.right, input.twist ?? 0); acc -= DT; }
  const s = read();
  if (!s.fall) rideTime += dt;
  if (!finished && !s.fall && -s.pos.z > sim.courseLength()) finished = rideTime;
  if (s.fall && !lastFall) { lastFall = s.fall; rumble(1, 1, 350); }
  const now = performance.now();
  if (!s.fall && now > rumbleAt && s.strain > 0.6) { rumble(s.catching ? 0.9 : 0, Math.min(1, (s.strain - 0.6) * 1.2), 90); rumbleAt = now + 80; }
  hear(doubles(sim.sounds(), 11));
  draw(s, input, dt); return s;
}
function resize() { renderer.setSize(innerWidth, innerHeight); look.resize(); camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix(); }
addEventListener('resize', resize); resize(); tune(); applySettings(); choose(0);
for (const id of ['set', 'sound']) $(id).hidden = !location.hash.includes('tune');

// The menus go first: they say whether the ride moves.
const QUIET = new Array(11).fill(0); QUIET[7] = 1; // no loops, at normal pitch
const showRide = () => sim.uiRide(input.lean, input.left, input.right, input.twist, rideTime, finished);
function advance(dt) {
  findPad(); showRide();
  const asked = ui.step(pad, dt);
  paused = asked.paused;
  if (asked.settingsChanged) applySettings();
  if (asked.course) choose(asked.course - 1); else if (asked.restart) reset();
  if (paused) { hear(QUIET); draw(read(), input, 0); } else { input = readInput(dt); tick(dt, input); }
  document.body.style.cursor = paused || location.hash ? '' : 'none';
}
function render() { look.render(scene, camera); showRide(); ui.draw(); }
function frame(now) { const dt = Math.min(0.05, (now - last) / 1000); last = now; advance(dt); render(); requestAnimationFrame(frame); }

// With #manual a test moves the clock. `pad` is { lean, left, right, twist, press } or null, and
// press lists button numbers.
const setPad = p => {
  const b = Array.from({ length: 17 }, (_, i) => ({ pressed: !!p?.press?.includes(i), value: 0 }));
  if (p) { b[6].value = p.left ?? 0; b[7].value = p.right ?? 0; }
  fakePad = p && { mapping: 'standard', axes: [p.lean ?? 0, p.stickY ?? 0, p.twist ?? 0, 0], buttons: b };
};
if (location.hash.includes('manual')) window.rig = {
  choose, sim, reset, read, camera, render, ui, pad: setPad,
  step(frames = 1, dt = 1 / 60) { for (let i = 0; i < frames; i++) advance(dt); return this.status(); },
  status: () => ({ ...read(), paused, time: rideTime, finished, course: courseId, input: { ...input } }),
}; else requestAnimationFrame(frame);
