// Test page for BoardSim: input, drawing and feedback only. All physics is in core/BoardSim.h.
import * as THREE from 'three';
import wasmBase64 from 'wasm';
import models from 'models';
import { Look } from './look.js';
import { hear } from './sound.js';

const unpack = (text, Type) => new Type(Uint8Array.from(atob(text), c => c.charCodeAt(0)).buffer);
const bytes = unpack(wasmBase64, Uint8Array);
const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: { fd_close: () => 0, fd_seek: () => 0, fd_write: () => 0 } });
const sim = instance.exports;
sim._initialize?.();
// Numbers the simulation left at an address. Its memory can be replaced while it works, so the
// address is worked out before the memory is looked up.
const doubles = (address, count) => new Float64Array(sim.memory.buffer, address, count);

const $ = id => document.getElementById(id);
const FALLS = ['', 'Washed out', 'Threw yourself over', 'Caught an edge', 'Landed too hard', 'Hit something solid'];
const WHY = ['', 'You leaned further than your edge could hold you up.',
  'Your edge dug in harder than your lean could match.', 'You were sliding sideways and the leading side dug in. Tilt that side up by weighting the other edge.',
  'Your legs could not soak up the drop.', 'Trees, rocks and the sides of boxes stop you dead.'];
const decoder = new TextDecoder();
function text(address) { const b = new Uint8Array(sim.memory.buffer, address); return decoder.decode(b.slice(0, b.indexOf(0))); }
// In play order; keys 1 to 9, then 0 and -.
const LEVELS = Array.from({ length: sim.levelCount() }, (_, i) => { const [key, name, teaches, note] = [0, 1, 2, 3].map(k => text(sim.levelText(i, k))); return { id: sim.levelId(i), key, name, teaches, note, press: '1234567890-'[i] ?? '' }; });

// Simulation axes (X forward, Y right, Z up) to three.js (X right, Y up, Z back).
const conv = (x, y, z) => new THREE.Vector3(y, z, -x);
function read() {
  const v = doubles(sim.state(), 26);
  return { pos: conv(v[0], v[1], v[2]), heading: conv(v[3], v[4], v[5]), up: conv(v[6], v[7], v[8]), edge: v[9], lean: v[10], speed: v[11],
    balanced: v[12], strain: v[13], slip: v[14], travel: v[15], fall: v[16], catching: v[17] > 0, maxLean: v[18],
    airborne: v[19] > 0, airTime: v[20], load: v[21], hold: v[22], slipAngle: v[23], skid: v[24], pile: v[25], course: built };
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
const camera = new THREE.PerspectiveCamera(62, 1, 0.1, 900); // the ink has faded out by then
scene.add(new THREE.AmbientLight(0xffffff, 1.6));
const sun = new THREE.DirectionalLight(0xffffff, 3.2);
sun.castShadow = true;
sun.shadow.mapSize.set(2048, 2048);
Object.assign(sun.shadow.camera, { left: -14, right: 14, top: 14, bottom: -14, near: 1, far: 90 });
sun.shadow.bias = -0.0005;
scene.add(sun, sun.target);
const look = await Look.load(renderer, sim);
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
// The same shapes for far away: points close together become one.
const farShapes = treeShapes.map(g => {
  const cell = 0.45, from = ['position', 'normal', 'color'].map(k => g.attributes[k].array), sums = [[], [], []], counts = [], ids = new Map(), to = [], index = [];
  for (let i = 0; i < from[0].length; i += 3) {
    const key = [0, 1, 2].map(k => Math.round(from[0][i + k] / cell)).join();
    if (!ids.has(key)) { ids.set(key, counts.length); counts.push(0); sums.forEach(s => s.push(0, 0, 0)); }
    const id = ids.get(key); to.push(id); counts[id]++;
    sums.forEach((s, a) => { for (let k = 0; k < 3; k++) s[id * 3 + k] += from[a][i + k]; });
  }
  const old = g.index.array, seen = new Set();
  for (let i = 0; i < old.length; i += 3) {
    const t = [to[old[i]], to[old[i + 1]], to[old[i + 2]]], key = [...t].sort().join();
    if (new Set(t).size === 3 && !seen.has(key)) { seen.add(key); index.push(...t); }
  }
  const far = new THREE.BufferGeometry();
  ['position', 'normal', 'color'].forEach((k, a) => far.setAttribute(k, new THREE.Float32BufferAttribute(sums[a].map((v, i) => v / counts[Math.floor(i / 3)]), 3)));
  far.setIndex(index); return far;
});
let courseId = 0, built = 0; // built counts the hills made, so the fine patch knows when to follow
const STRIP = 40; // metres of hill drawn, or skipped, together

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
  const add = g => { const mesh = new THREE.Mesh(g, material); mesh.receiveShadow = true; mesh.castShadow = !!skirt; world.add(mesh); };
  if (skirt) return add(geo);
  const all = geo.index.array, some = Math.ceil(STRIP / step) * (row - 1) * 6, box = new THREE.Box3(), v = new THREE.Vector3();
  for (let i = 0; i < all.length; i += some) { // strips share the points, so they meet without a seam
    const g = new THREE.BufferGeometry(), part = all.slice(i, i + some);
    for (const k in geo.attributes) g.setAttribute(k, geo.attributes[k]);
    g.setIndex(new THREE.BufferAttribute(part, 1));
    box.makeEmpty(); for (const p of part) box.expandByPoint(v.fromBufferAttribute(geo.attributes.position, p));
    g.boundingSphere = box.getBoundingSphere(new THREE.Sphere()); add(g);
  }
}

const poleShape = new THREE.CylinderGeometry(0.05, 0.05, 1.8, 8), poleMat = grey(0.03);
function putPoles() {
  const mesh = new THREE.InstancedMesh(poleShape, poleMat, sim.poleCount()), m = new THREE.Matrix4();
  for (let i = 0; i < mesh.count; i++) { const [x, y] = doubles(sim.pole(i), 2).slice(); mesh.setMatrixAt(i, m.setPosition(conv(x, y, sim.hill(x, y) + 0.9))); }
  mesh.castShadow = true; world.add(mesh);
}

function forest(places) {
  const m = new THREE.Matrix4(), q = new THREE.Quaternion(), kinds = places.map((_, i) => { const r = rand(i * 3 + 7); return r > 0.955 ? 4 : r > 0.8 ? 3 : Math.floor(rand(i + 31) * 3); });
  const clumps = new Map(); // by strip, each with a full and a far version
  places.forEach(([x], i) => { const s = Math.floor(x / STRIP); if (!clumps.has(s)) clumps.set(s, []); clumps.get(s).push(i); });
  for (const [s, members] of clumps) {
    const lod = new THREE.LOD(), x = (s + 0.5) * STRIP, middle = conv(x, 0, sim.hill(x, 0)); lod.position.copy(middle); world.add(lod);
    const near = new THREE.Group(), far = new THREE.Group(); lod.addLevel(near, 0); lod.addLevel(far, 110);
    treeShapes.forEach((shape, kind) => {
      const mine = members.filter(i => kinds[i] === kind); if (!mine.length) return;
      for (const [group, g] of [[near, shape], [far, farShapes[kind]]]) {
        const mesh = new THREE.InstancedMesh(g, treeInk, mine.length);
        mine.forEach((i, n) => { const [x, y] = places[i], k = 0.85 + rand(i) * 0.35; mesh.setMatrixAt(n, m.compose(conv(x, y, sim.hill(x, y)).sub(middle), q.setFromAxisAngle(WORLD_UP, rand(i + 90) * 6.3), new THREE.Vector3(k, k, k))); });
        mesh.castShadow = true; group.add(mesh);
      }
    });
  }
}
const rand = i => { const v = Math.sin(i * 127.1) * 43758.5453; return v - Math.floor(v); };

function buildCourse(id) {
  courseId = id; built++;
  world.traverse(o => { if (o.isInstancedMesh) o.dispose(); else o.geometry?.dispose(); }); world.clear();
  const count = sim.load(id, +$('slope').value), length = sim.courseLength();
  let narrow = Infinity; for (let x = 0; x < length; x += 10) narrow = Math.min(narrow, sim.half(x));
  sheet(-25, length + 120, -62, 62, narrow < 12 ? 0.8 : 1, (x, y) => sim.hill(x, y),
    snowMat, false);
  const trees = [];
  for (let i = 0; i < count; i++) {
    const [kind, x0, x1, y0, y1] = doubles(sim.feature(i), 6);
    if (kind === KIND.trunk) { trees.push([(x0 + x1) / 2, (y0 + y1) / 2]); continue; }
    const e = 0.001;
    sheet(x0 + e, x1 - e, y0 + e, y1 - e, kind === KIND.rock ? 0.15 : 0.4, (x, y) => { const z = sim.height(x, y); return z > sim.hill(x, y) + 1e-6 ? z + 0.005 : z - 0.1; }, kind === KIND.box ? metalMat : kind === KIND.rock ? rockMat : snowMat, true);
  }
  for (let i = 0; i < 160 * (length + 110) / 510; i++) trees.push([rand(i + 500) * (length + 110) - 10, (i % 2 ? 1 : -1) * (47 + rand(i) * 13)]); // lining the sides
  forest(trees);
  putPoles();
  document.querySelectorAll('#courses button').forEach((b, i) => b.setAttribute('aria-pressed', LEVELS[i].id === id));
  const level = LEVELS.find(l => l.id === id); $('note').replaceChildren(Object.assign(document.createElement('b'), { textContent: level.teaches + '. ' }), level.note);
  SECTIONS = Array.from({ length: sim.sectionCount() }, (_, i) => ({ x: sim.sectionAt(i), name: text(sim.sectionText(i, 0)), hint: text(sim.sectionText(i, 1)) }));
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
const keys = new Set();
addEventListener('keydown', e => { if (e.target.tagName === 'INPUT' && e.code !== 'KeyR') return; keys.add(e.code); if (!e.repeat) press(e.code); const picked = LEVELS.find(l => l.press && (e.code === 'Digit' + l.press || (l.press === '-' && e.code === 'Minus'))); if (picked && !e.repeat) choose(picked.id); if (e.code === 'KeyR' || e.code === 'Space') { reset(); e.preventDefault(); } });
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
let padWasDown = false, pad = null;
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
    const down = !!pad.buttons[0]?.pressed; if (down && !padWasDown) reset(); padWasDown = down;
  }
  $('pad').textContent = pad ? 'Gamepad connected' : 'No gamepad detected, using the keyboard.';
  return { lean, left, right, twist };
}
let rumbleAt = 0;
function rumble(strong, weak, ms) { pad?.vibrationActuator?.playEffect?.('dual-rumble', { duration: ms, strongMagnitude: strong, weakMagnitude: weak })?.catch?.(() => {}); }

// ---------- run ----------
let lastFall = 0, rideTime = 0, finished = 0, jump = 0;
const camDir = new THREE.Vector3(0, 0, -1), up = new THREE.Vector3(0, 1, 0), camFrom = new THREE.Vector3();
let SECTIONS = [], section = -1, cueFor = 0; // the last section announced, and how much longer it shows
function reset() { sim.reset(2); begin(); }
// Sets the rider down at x on the line, or on open snow beside it.
function place(x, speed = 6) {
  const blocked = y => { let n = 0; for (let a = -6; a <= 6; a += 0.5) for (let b = -2; b <= 2; b += 0.5) n += sim.height(x + a, y + b) > sim.hill(x + a, y + b); return n; };
  const c = sim.centre(x), spots = Array.from({ length: 31 }, (_, i) => c + (i % 2 ? 1 : -1) * Math.ceil(i / 2) * 0.5), most = Math.min(...spots.map(blocked)), y = spots.find(y => blocked(y) === most);
  sim.place(x, y, speed); begin();
}
function begin() {
  const s = read(); up.copy(s.up); camDir.copy(s.heading); camFrom.copy(s.pos);
  keyLean.value = keyFeet.value = keyTwist.value = 0; lastFall = 0; rideTime = 0; finished = 0; jump = 0; section = -1; cueFor = 0; stance();
  $('msg').hidden = true;
}
function choose(id) { buildCourse(id); reset(); }
LEVELS.forEach(l => { const b = document.createElement('button'); b.textContent = l.press + ' ' + l.name; b.onclick = () => { choose(l.id); b.blur(); }; $('levels').append(b); });
// Says a section's name and hint once, as the rider reaches it.
function announce(x, dt) {
  const at = SECTIONS.findLastIndex(s => s.x <= x);
  if (at > section) { section = at; cueFor = 5; const [name, hint] = $('cue').children; name.textContent = SECTIONS[at].name + '.'; hint.textContent = SECTIONS[at].hint; }
  cueFor -= dt; $('cue').hidden = cueFor <= 0 || !$('msg').hidden;
}
// Stance only changes which way the rider faces and what each side is called.
function stance() {
  const goofy = $('goofy').checked, names = goofy ? ['Toes', 'Heels'] : ['Heels', 'Toes'];
  sim.rider(goofy ? 1 : 0, $('twos').checked ? 12 : 0);
  document.querySelectorAll('.leftName').forEach(e => { e.textContent = names[0]; });
  document.querySelectorAll('.rightName').forEach(e => { e.textContent = names[1]; });
}
function tune() {
  sim.tune(+$('balance').value, +$('bite').value, +$('sidecut').value);
  for (const id of ['slope', 'balance', 'bite', 'sidecut', 'tap', 'ease']) $(id + 'V').textContent = $(id).value;
}
for (const id of ['balance', 'bite', 'sidecut', 'tap', 'ease']) $(id).oninput = tune;
$('slope').onchange = () => { tune(); choose(courseId); };
$('twos').onchange = e => { stance(); e.target.blur(); };
$('goofy').onchange = e => { reset(); e.target.blur(); };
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

  // Gauges, in the direction of travel like the stick.
  const at = v => 50 + 50 * Math.max(-1, Math.min(1, v));
  $('lean').style.left = at(s.lean * s.travel / s.maxLean) + '%'; $('want').style.left = at(input.lean) + '%';
  $('ideal').style.left = at(s.balanced * s.travel / s.maxLean) + '%'; $('ideal').hidden = !$('hint').checked;
  $('left').style.width = input.left * 100 + '%'; $('right').style.width = input.right * 100 + '%';
  $('twist').style.left = at(input.twist ?? 0) + '%';
  $('slip').textContent = s.airborne || s.speed < 0.6 ? '' : Math.round(s.slipAngle * 57.3) + '° slip' + (s.skid > 0.5 ? ', skidding' : s.skid > 0.05 ? ', breaking loose' : '') + (Math.abs(s.pile) > 0.4 ? ', snow piling up' : '');
  $('strain').style.width = Math.min(1, s.strain) * 100 + '%'; $('strain').style.background = s.strain > 1 ? '#d43d2a' : s.strain > 0.6 ? '#d98a1f' : '#3c8f63';
  $('speed').textContent = Math.round(s.speed * 3.6) + ' km/h' + (s.travel < 0 ? ', switch' : '');
  $('time').textContent = (finished ? 'Finished in ' + finished.toFixed(1) : rideTime.toFixed(1)) + ' s' + (jump > 0.15 ? ', last jump ' + jump.toFixed(1) + ' s' : '');
}

const DT = 1 / 120; let acc = 0, last = performance.now();
function tick(dt, input) {
  acc += dt;
  while (acc >= DT) { sim.step(input.lean, input.left, input.right, input.twist ?? 0); acc -= DT; }
  const s = read();
  if (!s.fall) rideTime += dt;
  announce(-s.pos.z, dt);
  if (s.airborne) jump = s.airTime;
  if (!finished && !s.fall && -s.pos.z > sim.courseLength()) finished = rideTime;
  if (s.fall && !lastFall) { lastFall = s.fall; $('why').textContent = FALLS[s.fall]; $('detail').textContent = WHY[s.fall]; $('msg').hidden = false; rumble(1, 1, 350); }
  const now = performance.now();
  if (!s.fall && now > rumbleAt && s.strain > 0.6) { rumble(s.catching ? 0.9 : 0, Math.min(1, (s.strain - 0.6) * 1.2), 90); rumbleAt = now + 80; }
  hear(doubles(sim.sounds(), 11));
  draw(s, input, dt); return s;
}
function resize() { renderer.setSize(innerWidth, innerHeight); look.resize(); camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix(); }
addEventListener('resize', resize); resize(); tune(); choose(LEVELS[0].id);
const manual = location.hash === '#manual'; // stepped by a test instead of the clock
function frame(now) { const dt = Math.min(0.05, (now - last) / 1000); last = now; tick(dt, readInput(dt)); look.render(scene, camera); requestAnimationFrame(frame); }
if (manual) window.rig = { choose, place, levels: LEVELS, sim, tick, reset, read, readInput, camera, renderer, look, render: () => look.render(scene, camera) }; else requestAnimationFrame(frame);
