// Test page for BoardSim: input, drawing and feedback only. All physics is in core/BoardSim.h.
import * as THREE from 'three';
import wasmBase64 from 'wasm';

const bytes = Uint8Array.from(atob(wasmBase64), c => c.charCodeAt(0));
const { instance } = await WebAssembly.instantiate(bytes, {});
const sim = instance.exports;
sim._initialize?.();

const $ = id => document.getElementById(id);
const FALLS = ['', 'Washed out', 'Threw yourself over', 'Caught an edge'];
const WHY = ['', 'You leaned further than your edge could hold.',
  'Your edge dug in harder than your lean could match.', 'The leading edge dug in while you were sliding sideways.'];

// Simulation axes (X forward, Y right, Z up) to three.js (X right, Y up, Z back).
const conv = (x, y, z) => new THREE.Vector3(y, z, -x);
function read() {
  const v = new Float64Array(sim.memory.buffer, sim.state(), 16);
  return { pos: conv(v[0], v[1], v[2]), heading: conv(v[3], v[4], v[5]), edge: v[6], lean: v[7], speed: v[8],
    balanced: v[9], strain: v[10], slip: v[11], travel: v[12], fall: v[13], catching: v[14] > 0, maxLean: v[15] };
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
  const t = new THREE.CanvasTexture(c); t.wrapS = t.wrapT = THREE.RepeatWrapping; t.repeat.set(200, 200);
  t.anisotropy = 8; t.colorSpace = THREE.SRGBColorSpace; return t;
}
const snowMap = groomedSnow();
const hill = new THREE.Group(); scene.add(hill); // tilted to the slope; children use its flat local axes
const SIZE = 600;
const snow = new THREE.Mesh(new THREE.PlaneGeometry(SIZE, SIZE), new THREE.MeshStandardMaterial({ map: snowMap, roughness: 0.85 }));
snow.rotation.x = -Math.PI / 2; snow.receiveShadow = true; hill.add(snow);

const trees = new THREE.InstancedMesh(new THREE.ConeGeometry(1.5, 6, 8), new THREE.MeshStandardMaterial({ color: 0x2f4a3c, roughness: 1 }), 240);
trees.castShadow = true; trees.frustumCulled = false; hill.add(trees);
const rand = i => { const s = Math.sin(i * 127.1) * 43758.5453; return s - Math.floor(s); };
const treeAt = Array.from({ length: 240 }, (_, i) => ({ x: (i % 2 ? 1 : -1) * (22 + rand(i) * 45), z: rand(i + 500) * 400, k: 0.7 + rand(i + 900) * 0.8 }));

// Rider: board plus body that rolls about the board edge.
const rider = new THREE.Group(); scene.add(rider);
const mat = (color, roughness = 0.7) => new THREE.MeshStandardMaterial({ color, roughness });
const part = (geo, m, y, parent) => { const p = new THREE.Mesh(geo, m); p.position.y = y; p.castShadow = true; parent.add(p); return p; };
const deck = new THREE.Group(); rider.add(deck);
const deckMesh = part(new THREE.CapsuleGeometry(0.14, 1.28, 6, 16), mat(0xe4572e, 0.35), 0.03, deck);
deckMesh.rotation.x = Math.PI / 2; deckMesh.scale.set(1, 1, 0.14);
const body = new THREE.Group(); rider.add(body);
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
addEventListener('keydown', e => { if (e.target.tagName === 'INPUT' && e.code !== 'KeyR') return; keys.add(e.code); if (!e.repeat) press(e.code); if (e.code === 'KeyR' || e.code === 'Space') { reset(); e.preventDefault(); } });
addEventListener('keyup', e => keys.delete(e.code));
addEventListener('blur', () => keys.clear());
// Keyboard: each control keeps an analog value. A tap moves it one step, holding ramps it,
// and it eases back to 0 once released. It eases faster the higher it is, so a steady
// tapping rhythm settles at a steady partial amount, and faster tapping holds more.
const HOLD_AFTER = 0.1, RAMP = 1.6, CROSS = 5;
const axis = (neg, pos) => ({ neg, pos, value: 0, held: 0 });
const keyLean = axis('KeyA', 'KeyD'), keyFeet = axis('KeyJ', 'KeyL');
const limit = v => Math.max(-1, Math.min(1, v));
function press(code) {
  for (const a of [keyLean, keyFeet]) if (code === a.neg || code === a.pos) { a.value = limit(a.value + (code === a.pos ? 1 : -1) * +$('tap').value); a.held = 0; }
}
function updateKeys(a, dt) {
  const dir = (keys.has(a.pos) ? 1 : 0) - (keys.has(a.neg) ? 1 : 0);
  if (dir) {
    a.held += dt;
    if (a.held > HOLD_AFTER) a.value = limit(a.value + dir * (a.value * dir < 0 ? CROSS : RAMP) * dt); // changing sides is quick
  } else {
    a.value *= Math.exp(-$('ease').value * dt);
    if (Math.abs(a.value) < 0.01) a.value = 0;
  }
  return a.value;
}
let padWasDown = false, pad = null;
function readInput(dt) {
  pad = [...(navigator.getGamepads?.() ?? [])].find(p => p && p.mapping === 'standard') ?? [...(navigator.getGamepads?.() ?? [])].find(Boolean) ?? null;
  let lean = updateKeys(keyLean, dt);
  const feet = updateKeys(keyFeet, dt);
  let left = Math.max(0, -feet), right = Math.max(0, feet);
  if (pad) {
    const x = pad.axes[0] ?? 0, dead = 0.08;
    if (Math.abs(x) > dead) lean = Math.sign(x) * (Math.abs(x) - dead) / (1 - dead);
    left = Math.max(left, pad.buttons[6]?.value ?? 0); right = Math.max(right, pad.buttons[7]?.value ?? 0);
    const down = !!pad.buttons[0]?.pressed; if (down && !padWasDown) reset(); padWasDown = down;
  }
  $('pad').textContent = pad ? 'Gamepad connected' : 'No gamepad detected, using the keyboard.';
  return { lean, left, right };
}
let rumbleAt = 0;
function rumble(strong, weak, ms) { pad?.vibrationActuator?.playEffect?.('dual-rumble', { duration: ms, strongMagnitude: strong, weakMagnitude: weak })?.catch?.(() => {}); }

// ---------- run ----------
let slope = 0.14, fallTime = 0, lastFall = 0, tumble = 0, rideTime = 0, best = 0;
const camDir = new THREE.Vector3(0, 0, -1), up = new THREE.Vector3();
function reset() {
  slope = +$('slope').value * Math.PI / 180;
  sim.reset(slope, 2);
  hill.rotation.x = -slope; up.set(0, Math.cos(slope), -Math.sin(slope));
  camDir.set(0, -Math.sin(slope), -Math.cos(slope)); trailCount = 0; lastTrail.set(1e9, 0, 0);
  keyLean.value = keyFeet.value = 0; lastFall = 0; tumble = 0; rideTime = 0; stance();
  $('msg').hidden = true;
}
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
$('slope').oninput = $('goofy').onchange = () => { tune(); reset(); };
$('reset').onclick = e => { reset(); e.target.blur(); };

function draw(s, input, dt) {
  const fwd = s.heading.clone().normalize(), right = new THREE.Vector3().crossVectors(fwd, up).normalize();
  rider.position.copy(s.pos);
  rider.quaternion.setFromRotationMatrix(new THREE.Matrix4().makeBasis(right, up, fwd.clone().negate()));
  deck.rotation.z = -s.edge; deck.position.y = Math.abs(Math.sin(s.edge)) * 0.14;
  if (s.fall) tumble = Math.min(1, tumble + dt * 4);
  const wobble = s.fall ? 0 : Math.max(0, s.strain - 0.5) * 0.05 * Math.sin(performance.now() * 0.035);
  body.rotation.z = -(s.lean + wobble) - Math.sign(s.lean) * tumble * 0.3;
  arms.forEach((a, i) => { a.rotation.x = (i ? 1 : -1) * (1.1 + Math.min(0.5, s.strain * 0.3)); });
  legs.forEach(l => { l.scale.y = 1 - Math.min(0.15, Math.abs(s.edge) * 0.15); });

  if (s.pos.distanceTo(lastTrail) > 0.18 && !s.fall) {
    if (trailCount === TRAIL) { trailPos.copyWithin(0, 6); trailCount--; }
    const w = 0.05 + Math.min(0.6, Math.abs(s.slip) * 0.25), p = s.pos.clone().addScaledVector(up, 0.012);
    const move = lastTrail.x > 1e8 ? fwd : s.pos.clone().sub(lastTrail).normalize(), side = new THREE.Vector3().crossVectors(move, up);
    p.clone().addScaledVector(side, -w).toArray(trailPos, trailCount * 6); p.clone().addScaledVector(side, w).toArray(trailPos, trailCount * 6 + 3);
    trailCount++; lastTrail.copy(s.pos); trailGeo.setDrawRange(0, Math.max(0, trailCount - 1) * 6); trailGeo.attributes.position.needsUpdate = true;
  }
  const rate = s.fall ? s.speed * 1.5 : Math.min(8, s.speed * Math.abs(Math.sin(s.edge)) * 0.8 + Math.abs(s.slip) * 2);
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

  // The hill follows the rider; the texture and trees stay put in the world.
  const along = -s.pos.z / Math.cos(slope);
  snow.position.set(s.pos.x, 0, -along); snowMap.offset.set((s.pos.x / SIZE * 200) % 1, (along / SIZE * 200) % 1);
  const m = new THREE.Matrix4();
  treeAt.forEach((t, i) => { const ahead = ((t.z - along) % 400 + 400) % 400 - 40; m.makeScale(t.k, t.k, t.k).setPosition(t.x, 3 * t.k, -(along + ahead)); trees.setMatrixAt(i, m); });
  trees.instanceMatrix.needsUpdate = true;

  sun.position.copy(s.pos).add(new THREE.Vector3(-26, 17, -20)); sun.target.position.copy(s.pos);
  if (!s.fall) camDir.lerp(fwd.multiplyScalar(s.travel), 1 - Math.exp(-dt / 0.45)).normalize();
  camera.position.copy(s.pos).addScaledVector(camDir, -4.6).addScaledVector(up, 2.1);
  camera.up.copy(up); camera.lookAt(s.pos.clone().addScaledVector(up, 0.1).addScaledVector(camDir, 1));

  // Gauges, in the direction of travel like the stick.
  const at = v => 50 + 50 * Math.max(-1, Math.min(1, v));
  $('lean').style.left = at(s.lean * s.travel / s.maxLean) + '%'; $('want').style.left = at(input.lean) + '%';
  $('ideal').style.left = at(s.balanced * s.travel / s.maxLean) + '%'; $('ideal').hidden = !$('hint').checked;
  $('left').style.width = input.left * 100 + '%'; $('right').style.width = input.right * 100 + '%';
  $('strain').style.width = Math.min(1, s.strain) * 100 + '%'; $('strain').style.background = s.strain > 1 ? '#d43d2a' : s.strain > 0.6 ? '#d98a1f' : '#3c8f63';
  $('speed').textContent = Math.round(s.speed * 3.6) + ' km/h' + (s.travel < 0 ? ', switch' : '');
  $('time').textContent = rideTime.toFixed(1) + ' s up, best ' + best.toFixed(1) + ' s';
}

const DT = 1 / 120; let acc = 0, last = performance.now();
function tick(dt, input) {
  acc += dt;
  while (acc >= DT) { sim.step(input.lean, input.left, input.right); acc -= DT; }
  const s = read();
  if (!s.fall) { rideTime += dt; best = Math.max(best, rideTime); }
  if (s.fall && !lastFall) { lastFall = s.fall; $('why').textContent = FALLS[s.fall]; $('detail').textContent = WHY[s.fall]; $('msg').hidden = false; rumble(1, 1, 350); }
  const now = performance.now();
  if (!s.fall && now > rumbleAt && s.strain > 0.6) { rumble(s.catching ? 0.9 : 0, Math.min(1, (s.strain - 0.6) * 1.2), 90); rumbleAt = now + 80; }
  draw(s, input, dt); return s;
}
function resize() { renderer.setSize(innerWidth, innerHeight); camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix(); }
addEventListener('resize', resize); resize(); tune(); reset();
const manual = location.hash === '#manual'; // stepped by a test instead of the clock
function frame(now) { const dt = Math.min(0.05, (now - last) / 1000); last = now; tick(dt, readInput(dt)); renderer.render(scene, camera); requestAnimationFrame(frame); }
if (manual) window.rig = { tick, reset, read, readInput, render: () => renderer.render(scene, camera) }; else requestAnimationFrame(frame);
