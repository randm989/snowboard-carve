// Test page for BoardSim: input, drawing and feedback only. All physics is in core/BoardSim.h.
import * as THREE from 'three';
import wasmBase64 from 'wasm';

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
renderer.toneMapping = THREE.ACESFilmicToneMapping;
document.body.prepend(renderer.domElement);
const scene = new THREE.Scene();
scene.background = new THREE.Color(0xb9cfe6);
scene.fog = new THREE.Fog(0xb9cfe6, 60, 260);
const camera = new THREE.PerspectiveCamera(62, 1, 0.1, 600);
scene.add(new THREE.HemisphereLight(0x9dbdf0, 0xdfe8f5, 1.5));
const sun = new THREE.DirectionalLight(0xffd9a8, 3.2);
sun.castShadow = true;
sun.shadow.mapSize.set(2048, 2048);
Object.assign(sun.shadow.camera, { left: -14, right: 14, top: 14, bottom: -14, near: 1, far: 90 });
sun.shadow.bias = -0.0005;
scene.add(sun, sun.target);

function groomedSnow() {
  const c = document.createElement('canvas'); c.width = c.height = 256;
  const g = c.getContext('2d'); g.fillStyle = '#eef3fa'; g.fillRect(0, 0, 256, 256);
  for (let x = 0; x < 256; x += 8) { g.fillStyle = 'rgba(120,150,195,.28)'; g.fillRect(x, 0, 3, 256); }
  for (let i = 0; i < 2500; i++) { g.fillStyle = `rgba(110,140,190,${Math.random() * 0.16})`; g.fillRect(Math.random() * 256, Math.random() * 256, 2, 3); }
  const t = new THREE.CanvasTexture(c); t.wrapS = t.wrapT = THREE.RepeatWrapping; 
  t.anisotropy = 8; t.colorSpace = THREE.SRGBColorSpace; return t;
}
const snowMap = groomedSnow();

// ---------- courses ----------
const KIND = { ramp: 0, lead: 1, box: 2, rock: 3, trunk: 4 };
const TINT = { snow: [1, 1, 1], ice: [0.5, 0.74, 1], shaped: [0.86, 0.92, 1], rock: [0.4, 0.4, 0.43] };
const snowMat = new THREE.MeshStandardMaterial({ map: snowMap, roughness: 0.85, vertexColors: true, side: THREE.DoubleSide });
const metalMat = new THREE.MeshStandardMaterial({ color: 0x8794a6, roughness: 0.3, metalness: 0.55, side: THREE.DoubleSide });
const world = new THREE.Group(); scene.add(world);
let courseId = 0;

// A grid over a rectangle of the course, following `heightAt`.
function sheet(x0, x1, y0, y1, step, heightAt, tint, material, skirt) {
  const nx = Math.max(2, Math.ceil((x1 - x0) / step)), ny = Math.max(2, Math.ceil((y1 - y0) / step));
  const pos = [], uv = [], col = [], idx = [], rim = skirt ? 1 : 0;
  for (let i = -rim; i <= nx + rim; i++) for (let j = -rim; j <= ny + rim; j++) {
    const ci = Math.max(0, Math.min(nx, i)), cj = Math.max(0, Math.min(ny, j)), side = ci !== i || cj !== j;
    const x = x0 + (x1 - x0) * ci / nx, y = y0 + (y1 - y0) * cj / ny;
    pos.push(...conv(x, y, side ? sim.hill(x, y) - 0.1 : heightAt(x, y)).toArray()); // the rim drops to the snow
    uv.push(y / 3, x / 3); col.push(...tint(x, y));
  }
  const row = ny + 1 + 2 * rim;
  for (let i = 0; i < nx + 2 * rim; i++) for (let j = 0; j < row - 1; j++) { const a = i * row + j; idx.push(a, a + 1, a + row, a + 1, a + row + 1, a + row); }
  let geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
  geo.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2));
  geo.setAttribute('color', new THREE.Float32BufferAttribute(col, 3));
  geo.setIndex(idx);
  if (skirt) geo = geo.toNonIndexed(); // crisp edges
  geo.computeVertexNormals();
  const mesh = new THREE.Mesh(geo, material); mesh.receiveShadow = true; mesh.castShadow = !!skirt; world.add(mesh);
}

function pole(x, y, color) {
  const m = new THREE.Mesh(new THREE.CylinderGeometry(0.05, 0.05, 1.8, 8), new THREE.MeshStandardMaterial({ color }));
  m.position.copy(conv(x, y, sim.hill(x, y) + 0.9)); m.castShadow = true; world.add(m);
}

function forest(places) {
  const trunk = new THREE.InstancedMesh(new THREE.CylinderGeometry(0.2, 0.3, 2.4, 8), new THREE.MeshStandardMaterial({ color: 0x4b382c, roughness: 1 }), places.length);
  const leaves = new THREE.InstancedMesh(new THREE.ConeGeometry(1.3, 5.5, 9), new THREE.MeshStandardMaterial({ color: 0x2f4a3c, roughness: 1 }), places.length);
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
    (x, y) => { const k = sim.ice(x, y); return TINT.snow.map((c, i) => c + (TINT.ice[i] - c) * k); }, snowMat, false);
  const trees = [];
  for (let i = 0; i < count; i++) {
    const [kind, x0, x1, y0, y1] = new Float64Array(sim.memory.buffer, sim.feature(i), 6);
    if (kind === KIND.trunk) { trees.push([(x0 + x1) / 2, (y0 + y1) / 2]); continue; }
    const e = 0.001, tint = () => kind === KIND.rock ? TINT.rock : TINT.shaped;
    sheet(x0 + e, x1 - e, y0 + e, y1 - e, kind === KIND.rock ? 0.15 : 0.4, (x, y) => { const z = sim.height(x, y); return z > sim.hill(x, y) + 1e-6 ? z + 0.005 : z - 0.1; }, tint, kind === KIND.box ? metalMat : snowMat, true);
  }
  for (let i = 0; i < 160; i++) trees.push([rand(i + 500) * (length + 110) - 10, (i % 2 ? 1 : -1) * (47 + rand(i) * 13)]); // lining the sides
  forest(trees);
  if (id === 3) for (let x = 14; x < length; x += 13.75) for (const k of [-1, 1]) pole(x, sim.centre(x) + k * 7.5, k < 0 ? 0xd43d2a : 0x2a62d4);
  for (let y = -10; y <= 10; y += 2) pole(length, (id === 3 ? sim.centre(length) : 0) + y, y % 4 ? 0x20242c : 0xe4572e);
  document.querySelectorAll('#courses button').forEach((b, i) => b.setAttribute('aria-pressed', i === id));
  $('note').textContent = NOTES[id];
}

// Rider: board plus body that rolls about the board edge.
const rider = new THREE.Group(); scene.add(rider);
const mat = (color, roughness = 0.7) => new THREE.MeshStandardMaterial({ color, roughness });
const part = (geo, m, y, parent) => { const p = new THREE.Mesh(geo, m); p.position.y = y; p.castShadow = true; parent.add(p); return p; };
const deck = new THREE.Group(); rider.add(deck);
const deckMesh = part(new THREE.CapsuleGeometry(0.14, 1.28, 6, 16), mat(0xe4572e, 0.35), 0.03, deck);
deckMesh.rotation.x = Math.PI / 2; deckMesh.scale.set(1, 1, 0.14);
const heap = new THREE.Mesh(new THREE.SphereGeometry(1, 20, 10), mat(0xffffff, 0.95)); heap.castShadow = heap.receiveShadow = true; rider.add(heap); // snow against the leading side
const body = new THREE.Group(); body.rotation.order = 'ZYX'; rider.add(body); // hips turn inside the lean
const pants = mat(0x2b3a55), jacket = mat(0xf2b134);
const legs = [-0.25, 0.25].map(z => { const l = part(new THREE.CapsuleGeometry(0.08, 0.62, 4, 10), pants, 0.42, body); l.position.z = z; l.rotation.x = z * 0.7; return l; });
part(new THREE.CapsuleGeometry(0.18, 0.42, 6, 14), jacket, 1.1, body);
const arms = [-1, 1].map(k => { const a = part(new THREE.CapsuleGeometry(0.06, 0.5, 4, 8), jacket, 1.2, body); a.position.z = k * 0.4; a.rotation.x = k * 1.1; return a; });
part(new THREE.SphereGeometry(0.14, 18, 14), mat(0x1d1f27, 0.3), 1.58, body);
const goggles = part(new THREE.BoxGeometry(0.06, 0.09, 0.2), mat(0x6fd3ff, 0.1), 1.58, body);

// Track left in the snow, wider when skidding.
const TRAIL = 900, trailPos = new Float32Array(TRAIL * 6), trailGeo = new THREE.BufferGeometry();
trailGeo.setAttribute('position', new THREE.BufferAttribute(trailPos, 3));
const index = []; for (let i = 0; i < TRAIL - 1; i++) { const a = i * 2; index.push(a, a + 1, a + 2, a + 1, a + 3, a + 2); }
trailGeo.setIndex(index);
const trail = new THREE.Mesh(trailGeo, new THREE.MeshBasicMaterial({ color: 0x7f9cc6, transparent: true, opacity: 0.55, side: THREE.DoubleSide, depthWrite: false }));
trail.frustumCulled = false; scene.add(trail);
let trailCount = 0; const lastTrail = new THREE.Vector3();

// Spray.
const SPRAY = 500, spPos = new Float32Array(SPRAY * 3).fill(-9999), spVel = Array.from({ length: SPRAY }, () => new THREE.Vector3()), spLife = new Float32Array(SPRAY);
const spGeo = new THREE.BufferGeometry(); spGeo.setAttribute('position', new THREE.BufferAttribute(spPos, 3));
const spray = new THREE.Points(spGeo, new THREE.PointsMaterial({ color: 0xffffff, size: 0.07, transparent: true, opacity: 0.85 }));
spray.frustumCulled = false; scene.add(spray); let spNext = 0;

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
  trailCount = 0; lastTrail.set(1e9, 0, 0);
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
  deck.rotation.z = -s.edge; deck.position.y = Math.abs(Math.sin(s.edge)) * 0.14;
  const pile = Math.min(1.2, Math.abs(s.pile)); heap.visible = pile > 0.04 && !s.airborne;
  heap.scale.set(0.05 + pile * 0.16, 0.02 + pile * 0.2, 0.62); heap.position.set(Math.sign(s.pile) * (0.15 + pile * 0.08), 0, 0);
  if (s.fall) tumble = Math.min(1, tumble + dt * 4);
  const wobble = s.fall ? 0 : Math.max(0, s.strain - 0.5) * 0.05 * Math.sin(performance.now() * 0.035);
  body.rotation.y += (-(input.twist ?? 0) * 0.5 - body.rotation.y) * (1 - Math.exp(-dt / 0.08)); // hips lead the board
  body.rotation.z = -(s.lean + wobble) - Math.sign(s.lean) * tumble * 0.3;
  arms.forEach((a, i) => { a.rotation.x = (i ? 1 : -1) * (1.1 + Math.min(0.5, s.strain * 0.3)); });
  body.position.y = -Math.max(-0.05, Math.min(0.22, (s.load - 1) * 0.08)); // knees soak up load

  if (s.pos.distanceTo(lastTrail) > 0.18 && !s.fall) {
    if (trailCount === TRAIL) { trailPos.copyWithin(0, 6); trailCount--; }
    const w = s.airborne || s.hold === 0 ? 0 : 0.05 + Math.min(0.6, Math.abs(s.slip) * 0.25), p = s.pos.clone().addScaledVector(up, 0.012);
    const move = lastTrail.x > 1e8 ? fwd : s.pos.clone().sub(lastTrail).normalize(), side = new THREE.Vector3().crossVectors(move, up);
    p.clone().addScaledVector(side, -w).toArray(trailPos, trailCount * 6); p.clone().addScaledVector(side, w).toArray(trailPos, trailCount * 6 + 3);
    trailCount++; lastTrail.copy(s.pos); trailGeo.setDrawRange(0, Math.max(0, trailCount - 1) * 6); trailGeo.attributes.position.needsUpdate = true;
  }
  const rate = s.airborne || s.hold === 0 ? 0 : s.fall ? s.speed * 1.5 : Math.min(8, s.speed * Math.abs(Math.sin(s.edge)) * 0.8 + Math.abs(s.slip) * 2);
  for (let n = rate * dt * 60 + Math.random(); n > 1; n--) {
    const i = spNext = (spNext + 1) % SPRAY;
    s.pos.clone().addScaledVector(fwd, (Math.random() - 0.5) * 1.2).addScaledVector(right, Math.sign(s.edge) * 0.12).toArray(spPos, i * 3);
    spVel[i].copy(right).multiplyScalar(-Math.sign(s.edge) * (0.5 + Math.random() * 2)).addScaledVector(up, 0.5 + Math.random() * 1.5); spLife[i] = 0.7;
  }
  for (let i = 0; i < SPRAY; i++) if (spLife[i] > 0) {
    spLife[i] -= dt; spVel[i].y -= 6 * dt;
    if (spLife[i] <= 0) spPos[i * 3 + 1] = -9999; else for (let k = 0; k < 3; k++) spPos[i * 3 + k] += spVel[i].getComponent(k) * dt;
  }
  spGeo.attributes.position.needsUpdate = true;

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
function resize() { renderer.setSize(innerWidth, innerHeight); camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix(); }
addEventListener('resize', resize); resize(); tune(); choose(0);
const manual = location.hash === '#manual'; // stepped by a test instead of the clock
function frame(now) { const dt = Math.min(0.05, (now - last) / 1000); last = now; tick(dt, readInput(dt)); renderer.render(scene, camera); requestAnimationFrame(frame); }
if (manual) window.rig = { choose, sim, tick, reset, read, readInput, render: () => renderer.render(scene, camera) }; else requestAnimationFrame(frame);
