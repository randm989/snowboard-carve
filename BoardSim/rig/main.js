// Test page for BoardSim: input, drawing and feedback only. All physics is in core/BoardSim.h.
import * as THREE from 'three';
import wasmBase64 from 'wasm';
import { Look } from './look.js';

const bytes = Uint8Array.from(atob(wasmBase64), c => c.charCodeAt(0));
const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: { fd_close: () => 0, fd_seek: () => 0, fd_write: () => 0 } });
const sim = instance.exports;
sim._initialize?.();

const $ = id => document.getElementById(id);
const FALLS = ['', 'Washed out', 'Threw yourself over', 'Caught an edge', 'Landed too hard', 'Hit something solid'];
const WHY = ['', 'You leaned further than your edge could hold you up.',
  'Your edge dug in harder than your lean could match.', 'You were sliding sideways and the leading side dug in. Tilt that side up by weighting the other edge.',
  'Your legs could not soak up the drop.', 'Trees, rocks and the sides of boxes stop you dead.'];
const NOTES = ['An even, gentle slope.',
  'Metal boxes down the left, jumps down the right. An edge finds nothing to hold on metal, so ride boxes flat.',
  'Soft snow, small bumps, a few low rocks, and trees that close in further down.',
  'Banked turns with rollers between them. The blue bank past halfway is icy.'];

// Simulation axes (X forward, Y right, Z up) to three.js (X right, Y up, Z back).
const conv = (x, y, z) => new THREE.Vector3(y, z, -x);
function read() {
  const v = new Float64Array(sim.memory.buffer, sim.state(), 26);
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
const camera = new THREE.PerspectiveCamera(62, 1, 0.1, 1200);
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
  const trunk = new THREE.InstancedMesh(new THREE.CylinderGeometry(0.2, 0.3, 2.4, 8), grey(0.04), places.length);
  const leaves = new THREE.InstancedMesh(new THREE.ConeGeometry(1.3, 5.5, 9), grey(0.09), places.length);
  const m = new THREE.Matrix4();
  places.forEach(([x, y], i) => {
    const k = 0.85 + rand(i) * 0.5, z = sim.hill(x, y);
    trunk.setMatrixAt(i, m.makeTranslation(conv(x, y, z + 0.9)));
    leaves.setMatrixAt(i, m.makeScale(k, k, k).setPosition(conv(x, y, z + 1.5 + 2.75 * k)));
  });
  for (const t of [trunk, leaves]) { t.castShadow = true; t.frustumCulled = false; world.add(t); }
}
const rand = i => { const v = Math.sin(i * 127.1) * 43758.5453; return v - Math.floor(v); };

function buildCourse(id) {
  courseId = id;
  world.traverse(o => { o.geometry?.dispose(); }); world.clear();
  const count = sim.load(id, +$('slope').value), length = sim.courseLength();
  sheet(-25, length + 120, -62, 62, id === 3 ? 0.8 : 1, (x, y) => sim.hill(x, y),
    snowMat, false);
  const trees = [];
  for (let i = 0; i < count; i++) {
    const [kind, x0, x1, y0, y1] = new Float64Array(sim.memory.buffer, sim.feature(i), 6);
    if (kind === KIND.trunk) { trees.push([(x0 + x1) / 2, (y0 + y1) / 2]); continue; }
    const e = 0.001;
    sheet(x0 + e, x1 - e, y0 + e, y1 - e, kind === KIND.rock ? 0.15 : 0.4, (x, y) => { const z = sim.height(x, y); return z > sim.hill(x, y) + 1e-6 ? z + 0.005 : z - 0.1; }, kind === KIND.box ? metalMat : kind === KIND.rock ? rockMat : snowMat, true);
  }
  for (let i = 0; i < 160; i++) trees.push([rand(i + 500) * (length + 110) - 10, (i % 2 ? 1 : -1) * (47 + rand(i) * 13)]); // lining the sides
  forest(trees);
  if (id === 3) for (let x = 14; x < length; x += 13.75) for (const k of [-1, 1]) pole(x, sim.centre(x) + k * 7.5, 0.03);
  for (let y = -10; y <= 10; y += 2) pole(length, (id === 3 ? sim.centre(length) : 0) + y, 0.03);
  document.querySelectorAll('#courses button').forEach((b, i) => b.setAttribute('aria-pressed', i === id));
  $('note').textContent = NOTES[id];
}

// Rider: board plus body that rolls about the board edge.
const rider = new THREE.Group(); scene.add(rider);
const part = (geo, m, y, parent) => { const p = new THREE.Mesh(geo, m); p.position.y = y; p.castShadow = true; parent.add(p); return p; };
const deck = new THREE.Group(); rider.add(deck);
const deckMesh = part(new THREE.CapsuleGeometry(0.14, 1.28, 6, 16), grey(0.03), 0.03, deck);
deckMesh.rotation.x = Math.PI / 2; deckMesh.scale.set(1, 1, 0.14);
const body = new THREE.Group(); body.rotation.order = 'ZYX'; rider.add(body); // hips turn inside the lean
const pants = grey(0.05), jacket = grey(0.08);
const legs = [-0.25, 0.25].map(z => { const l = part(new THREE.CapsuleGeometry(0.08, 0.62, 4, 10), pants, 0.42, body); l.position.z = z; l.rotation.x = z * 0.7; return l; });
part(new THREE.CapsuleGeometry(0.18, 0.42, 6, 14), jacket, 1.1, body);
const arms = [-1, 1].map(k => { const a = part(new THREE.CapsuleGeometry(0.06, 0.5, 4, 8), jacket, 1.2, body); a.position.z = k * 0.4; a.rotation.x = k * 1.1; return a; });
part(new THREE.SphereGeometry(0.14, 18, 14), grey(0.04), 1.58, body);
const goggles = part(new THREE.BoxGeometry(0.06, 0.09, 0.2), grey(0.5), 1.58, body);

// The scarf, the one thing in colour. It streams behind on the wind of the ride.
const rust = new THREE.MeshLambertMaterial({ color: new THREE.Color().setRGB(0.75, 0.16, 0.07, THREE.LinearSRGBColorSpace), side: THREE.DoubleSide });
const knot = part(new THREE.TorusGeometry(0.115, 0.06, 8, 16), rust, 1.42, body); knot.rotation.x = Math.PI / 2;
const TAIL = 9, tailPos = new Float32Array(TAIL * 6), tailGeo = new THREE.BufferGeometry(), tail = Array.from({ length: TAIL }, () => new THREE.Vector3());
tailGeo.setAttribute('position', new THREE.BufferAttribute(tailPos, 3));
const index = []; for (let i = 0; i < TAIL - 1; i++) { const a = i * 2; index.push(a, a + 1, a + 2, a + 1, a + 3, a + 2); }
tailGeo.setIndex(index);
const scarf = new THREE.Mesh(tailGeo, rust); scarf.frustumCulled = false; scarf.castShadow = true; scene.add(scarf);
function flyScarf(s, dt) {
  const root = knot.getWorldPosition(new THREE.Vector3()), gap = 0.09, t = performance.now() / 1000;
  if (tail[0].distanceTo(root) > 3) tail.forEach((p, i) => p.copy(root).addScaledVector(s.heading, -gap * i));
  tail[0].copy(root);
  for (let i = 1; i < TAIL; i++) {
    tail[i].y -= 0.6 * dt; tail[i].addScaledVector(WORLD_UP, Math.sin(t * 9 - i * 0.9) * Math.min(1, s.speed / 6) * 0.35 * dt);
    tail[i].sub(tail[i - 1]).setLength(gap).add(tail[i - 1]);
  }
  tail.forEach((p, i) => { const w = 0.05 + 0.045 * i / TAIL; p.toArray(tailPos, i * 6); tailPos[i * 6 + 1] += w; p.toArray(tailPos, i * 6 + 3); tailPos[i * 6 + 4] -= w; });
  tailGeo.attributes.position.needsUpdate = true; tailGeo.computeVertexNormals();
}

// ---------- input ----------
const keys = new Set();
addEventListener('keydown', e => { if (e.target.tagName === 'INPUT' && e.code !== 'KeyR') return; keys.add(e.code); if (!e.repeat) press(e.code); if (/^Digit[1-4]$/.test(e.code)) choose(+e.code[5] - 1); if (e.code === 'KeyR' || e.code === 'Space') { reset(); e.preventDefault(); } });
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
let lastFall = 0, tumble = 0, rideTime = 0, finished = 0, jump = 0;
const camDir = new THREE.Vector3(0, 0, -1), up = new THREE.Vector3(0, 1, 0), WORLD_UP = new THREE.Vector3(0, 1, 0), camFrom = new THREE.Vector3();
function reset() {
  sim.reset(2);
  const s = read(); up.copy(s.up); camDir.copy(s.heading); camFrom.copy(s.pos);
  keyLean.value = keyFeet.value = keyTwist.value = 0; lastFall = 0; tumble = 0; rideTime = 0; finished = 0; jump = 0; stance();
  $('msg').hidden = true;
}
function choose(id) { buildCourse(id); reset(); }
document.querySelectorAll('#courses button').forEach((b, i) => { b.onclick = () => { choose(i); b.blur(); }; });
// Stance only changes which way the rider faces and what each side is called.
function stance() {
  const goofy = $('goofy').checked, names = goofy ? ['Toes', 'Heels'] : ['Heels', 'Toes'];
  goggles.position.x = goofy ? -0.12 : 0.12;
  document.querySelectorAll('.leftName').forEach(e => { e.textContent = names[0]; });
  document.querySelectorAll('.rightName').forEach(e => { e.textContent = names[1]; });
}
function tune() {
  sim.tune(+$('balance').value, +$('bite').value, +$('sidecut').value);
  for (const id of ['slope', 'balance', 'bite', 'sidecut', 'tap', 'ease']) $(id + 'V').textContent = $(id).value;
}
for (const id of ['balance', 'bite', 'sidecut', 'tap', 'ease']) $(id).oninput = tune;
$('slope').onchange = () => { tune(); choose(courseId); };
$('goofy').onchange = e => { reset(); e.target.blur(); };
$('reset').onclick = e => { reset(); e.target.blur(); };

function draw(s, input, dt) {
  up.lerp(s.up, 1 - Math.exp(-dt / 0.05)).normalize();
  const fwd = s.heading.clone().normalize(), right = new THREE.Vector3().crossVectors(fwd, up).normalize();
  rider.position.copy(s.pos);
  rider.quaternion.setFromRotationMatrix(new THREE.Matrix4().makeBasis(right, up, fwd.clone().negate()));
  deck.rotation.z = -s.edge; deck.position.y = Math.abs(Math.sin(s.edge)) * 0.14 - sim.snowSink();
  if (s.fall) tumble = Math.min(1, tumble + dt * 4);
  const wobble = s.fall ? 0 : Math.max(0, s.strain - 0.5) * 0.05 * Math.sin(performance.now() * 0.035);
  body.rotation.y += (-(input.twist ?? 0) * 0.5 - body.rotation.y) * (1 - Math.exp(-dt / 0.08)); // hips lead the board
  body.rotation.z = -(s.lean + wobble) - Math.sign(s.lean) * tumble * 0.3;
  arms.forEach((a, i) => { a.rotation.x = (i ? 1 : -1) * (1.1 + Math.min(0.5, s.strain * 0.3)); });
  body.position.y = -Math.max(-0.05, Math.min(0.22, (s.load - 1) * 0.08)); // knees soak up load

  flyScarf(s, dt);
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
  if (s.airborne) jump = s.airTime;
  if (!finished && !s.fall && -s.pos.z > sim.courseLength()) finished = rideTime;
  if (s.fall && !lastFall) { lastFall = s.fall; $('why').textContent = FALLS[s.fall]; $('detail').textContent = WHY[s.fall]; $('msg').hidden = false; rumble(1, 1, 350); }
  const now = performance.now();
  if (!s.fall && now > rumbleAt && s.strain > 0.6) { rumble(s.catching ? 0.9 : 0, Math.min(1, (s.strain - 0.6) * 1.2), 90); rumbleAt = now + 80; }
  draw(s, input, dt); return s;
}
function resize() { renderer.setSize(innerWidth, innerHeight); look.resize(); camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix(); }
addEventListener('resize', resize); resize(); tune(); choose(0);
const manual = location.hash === '#manual'; // stepped by a test instead of the clock
function frame(now) { const dt = Math.min(0.05, (now - last) / 1000); last = now; tick(dt, readInput(dt)); look.render(scene, camera); requestAnimationFrame(frame); }
if (manual) window.rig = { choose, sim, tick, reset, read, readInput, camera, render: () => look.render(scene, camera) }; else requestAnimationFrame(frame);
