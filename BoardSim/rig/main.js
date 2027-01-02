// The game in a browser: input, drawing and feedback only. All physics is in core/BoardSim.h, and
// the menus and HUD are in core/GameUi.h. Add #tune to the address for the tuning panels.
import { rocks } from './rocks.js';
import * as THREE from 'three';
import wasmBase64 from 'wasm';
import models from 'models';
import kept from 'kept';
import mountainBin from 'mountain';
import filmUrl from 'film';
import { Look, HLSL } from './look.js';
import growSource from '../../Look/grow.hlsl';
import snapSource from '../../Look/snap.hlsl';
import bulbSource from '../../Look/bulbs.hlsl';
import cakedSource from '../../Look/caked.hlsl';
import decksSource from '../../Look/decks.hlsl';
import { answer, hear, around, letter, music, speak, tell, volume } from './sound.js';
import { Ui, isXbox, keyName } from './ui.js';
import { MountainView, vault } from './mountain.js';
import { LifeView } from './life.js';
import { RidersView } from './riders.js';
import { CabinView } from './cabin.js';

const unpack = (text, Type) => new Type(Uint8Array.from(atob(text), c => c.charCodeAt(0)).buffer);
const bytes = unpack(wasmBase64, Uint8Array);
const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: { fd_close: () => 0, fd_seek: () => 0, fd_write: () => 0 } });
const sim = instance.exports;
sim._initialize?.();
const rockLook = +(/rock=(\d)/.exec(location.hash)?.[1] ?? 0); // other looks for cliffs, to choose from: rig/rocks.js
sim.bareCliffs(rockLook);
// Numbers the simulation left at an address. Its memory can be replaced while it works, so the
// address is worked out before the memory is looked up.
const doubles = (address, count) => new Float64Array(sim.memory.buffer, address, count);
const words = address => { const b = new Uint8Array(sim.memory.buffer, address); return new TextDecoder().decode(b.subarray(0, b.indexOf(0))); };

const $ = id => document.getElementById(id);
// Simulation axes (X forward, Y right, Z up) to three.js (X right, Y up, Z back).
const conv = (x, y, z) => new THREE.Vector3(y, z, -x);
function read() {
  const v = doubles(sim.state(), 32);
  return { pos: conv(v[0], v[1], v[2]), heading: conv(v[3], v[4], v[5]), up: conv(v[6], v[7], v[8]), edge: v[9], lean: v[10], speed: v[11],
    balanced: v[12], strain: v[13], slip: v[14], travel: v[15], fall: v[16], catching: v[17] > 0, maxLean: v[18],
    airborne: v[19] > 0, airTime: v[20], load: v[21], course: built, hold: v[22], slipAngle: v[23], skid: v[24], pile: v[25], pitch: v[26], trim: v[27], sink: v[28], buried: v[29], nose: v[30], depth: v[31] };
}

// ---------- scene ----------
const renderer = new THREE.WebGLRenderer({ antialias: true });
renderer.setPixelRatio(Math.min(devicePixelRatio, 1.5));
renderer.shadowMap.enabled = true;
// Live shadows are sharp where something stands and softer the further they fall, as from a sun SUN_WIDE degrees across. Unreal has this built
// in (AScenery, r.Shadow.FilterMethod). First how far off whatever is in the way hangs, then the shadow over a circle that grows with it.
renderer.shadowMap.type = THREE.BasicShadowMap;
const SHADOW_REACH = 34, SHADOW_DEEP = 89, SUN_WIDE = 2.5;
{
  const chunk = THREE.ShaderChunk.shadowmap_pars_fragment, at = chunk.lastIndexOf('float getShadow( sampler2D'), hard = 'shadow = step( shadowCoord.z, depth );';
  if (at < 0 || chunk.indexOf(hard, at) < 0) console.warn('three.js draws its shadows in another way now, so they stay hard');
  else THREE.ShaderChunk.shadowmap_pars_fragment = chunk.slice(0, at) + chunk.slice(at).replace(hard, `
    const float spread = ${(Math.tan(SUN_WIDE / 2 * Math.PI / 180) * SHADOW_DEEP / (2 * SHADOW_REACH)).toFixed(5)}, texel = 1.0 / 4096.0;
    float turn = 6.2832 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))), gap = 0.0, found = 0.0;
    for (int i = 0; i < 12; i++) {
      float a = float(i) * 2.39996 + turn; vec2 off = vec2(cos(a), sin(a)) * sqrt((float(i) + 0.5) / 12.0) * 12.0 * texel;
      float up = shadowCoord.z - textureLod(shadowMap, shadowCoord.xy + off, 0.0).r; if (up > 0.0004) { gap += up; found += 1.0; }
    }
    if (found > 0.0) {
      float wide = clamp(gap / found * spread, 1.2 * texel, 30.0 * texel), lit = 0.0;
      for (int i = 0; i < 20; i++) { float a = float(i) * 2.39996 + turn; lit += step(shadowCoord.z - 0.0002, textureLod(shadowMap, shadowCoord.xy + vec2(cos(a), sin(a)) * sqrt((float(i) + 0.5) / 20.0) * wide, 0.0).r); }
      shadow = lit / 20.0;
    }`);
}
renderer.outputColorSpace = THREE.LinearSRGBColorSpace; // the ink pass works in display colours
document.body.prepend(renderer.domElement);
const scene = new THREE.Scene();
scene.background = new THREE.Color().setRGB(0.8, 0.8, 0.8, THREE.LinearSRGBColorSpace); // bare paper
const WORLD_UP = new THREE.Vector3(0, 1, 0);
const camera = new THREE.PerspectiveCamera(62, 1, 0.1, 6000);
const sky = new THREE.AmbientLight(0xffffff), toSun = new THREE.Vector3(); scene.add(sky);
const sun = new THREE.DirectionalLight(0xffffff);
sun.castShadow = true;
sun.shadow.mapSize.set(4096, 4096);
Object.assign(sun.shadow.camera, { left: -SHADOW_REACH, right: SHADOW_REACH, top: SHADOW_REACH, bottom: -SHADOW_REACH, // so animals beside the run have one too
  near: 1, far: 1 + SHADOW_DEEP });
sun.shadow.bias = -0.0005;
scene.add(sun, sun.target);
kept.forEach((model, i) => { if (!model) return; const b = Uint8Array.from(atob(model), c => c.charCodeAt(0)), at = sim.room(b.length); new Uint8Array(sim.memory.buffer).set(b, at); if (!sim.giveModel(i, at, b.length)) console.warn('model', i, 'could not be used'); });
const look = await Look.load(renderer, sim);
scene.add(look.patch, look.spray, look.flakes);
let lightId = 0, shadedAt = -1; // the light level the shadows were made for, or -1 before there are any
// The trees that hide the rider are drawn with a dry brush: x and z of each, and how thin. As many as RideCamera::thinMost.
const thinned = { value: Array.from({ length: 4 }, () => new THREE.Vector3()) };
const thinSource = `uniform vec3 thinned[4]; float ThinAt(vec2 foot) { for (int i = 0; i < 4; i++) if (thinned[i].z > 0.0 && distance(foot, thinned[i].xy) < 0.3) return thinned[i].z; return 0.0; }`;
// Trees that sway in a gust: where they stand, and how far they lean. See core/Gusts.h.
const shaken = { value: Array.from({ length: 8 }, () => new THREE.Vector4()) };
// Trees that fold: where they stand, how far over they are, and from how high up. See core/Snaps.h and Look/snap.hlsl.
const bent = { value: Array.from({ length: 8 }, () => new THREE.Vector4()) };
const bulbInk = new THREE.ShaderMaterial({ transparent: true, depthWrite: false, blending: THREE.CustomBlending, blendEquation: THREE.AddEquation, blendSrc: THREE.OneFactor, blendDst: THREE.OneMinusSrcAlphaFactor,
  uniforms: { seconds: look.shared.seconds, wash: look.ink.uniforms.wash, night: look.ink.uniforms.night, thinned, shaken },
  vertexShader: `attribute vec3 which; uniform float seconds, wash, night; uniform vec4 shaken[8]; ${thinSource} varying vec2 corner; varying vec3 paint;
    #undef saturate
    ${HLSL} ${bulbSource}
    void main() {
      vec3 foot = instanceMatrix[3].xyz; vec4 at = instanceMatrix * vec4(position, 1.0); float high = at.y - foot.y;
      for (int i = 0; i < 8; i++) if (distance(foot.xz, shaken[i].xy) < 0.3) at.xz += shaken[i].zw * high * high;
      vec4 p = viewMatrix * at; vec2 spot = vec2(-foot.z, foot.x);
      float away = length(p.xyz); p.xyz *= 1.0 - min(0.15, 0.5 * away) / away; // in front of the twig it hangs on
      p.xy += which.xy * BulbReach(away, BulbDusk(wash, night)); corner = which.xy;
      paint = BulbColour(which.z, spot) * BulbGlow(which.z, spot, seconds) * (1.0 - 0.8 * ThinAt(foot.xz));
      gl_Position = projectionMatrix * p;
    }`,
  fragmentShader: `uniform float wash, night; varying vec2 corner; varying vec3 paint;
    #undef saturate
    ${HLSL} ${bulbSource}
    void main() { gl_FragColor = BulbPaint(paint, length(corner), BulbDusk(wash, night)); }` });
function shadows() { // of the land and the trees, which never move
  shadedAt = sim.lightLevel();
  const from = sim.shade(lightId), size = Array.from(doubles(sim.shadeSize(), 5));
  look.setShade(new Uint8Array(sim.memory.buffer, from, size[0] * size[1] * 2).slice(), size);
}
function shine(at) {
  const [x, y, z, , facing, shade, mist, wash, snowfall, night, ...painted] = doubles(at, 15), fall = painted.pop(), turned = painted.pop();
  toSun.copy(conv(x, y, z)); sun.intensity = facing * Math.PI; sky.intensity = shade * Math.PI; // a Lambert surface gives back a pi-th
  look.setLight({ toSun: [x, y, z], painted, mist, wash, snowfall, night, turned, fall });
}
function light(i) { shine(sim.daylight(i)); lightId = i; shadows(); } // one of the times of day in core/Daylight.h
// On the open mountain the day goes by, as in core/DayClock.h. #hours=17.5 holds it at one time.
let hours = 0, lightAsked = false;
const held = { hours: Number(/hours=([\d.]+)/.exec(location.hash)?.[1] ?? NaN) };
function passTime() {
  const asked = sim.missionHours();
  hours = !isNaN(held.hours) ? held.hours : asked >= 0 ? asked : sim.hoursAt(Date.now() / 1000);
  sim.setHours(hours);
  if (sim.timePasses() && !lightAsked) shine(sim.pass(hours));
}
$('light').onchange = e => { lightAsked = true; light(e.target.selectedIndex); e.target.blur(); }; // until another course is drawn
const ui = await Ui.load($('ui'), sim);

// ---------- courses ----------
const KIND = { ramp: 0, lead: 1, box: 2, rock: 3, trunk: 4, rail: 5, boulder: 6, fallen: 7 };
// Plain greys: the ink pass turns the dark ones to ink and leaves the pale ones as paper.
const grey = v => new THREE.MeshLambertMaterial({ color: new THREE.Color().setRGB(v, v, v, THREE.LinearSRGBColorSpace), side: THREE.DoubleSide });
const snowMat = look.snow;
const metalMat = grey(0.12), dyeMat = grey(0.08), rockMat = new THREE.MeshLambertMaterial({ vertexColors: true, side: THREE.DoubleSide });
// A board takes the dye on a jump away with the snow it lay on.
dyeMat.onBeforeCompile = s => {
  Object.assign(s.uniforms, { track: look.shared.track, centre: look.shared.centre });
  s.vertexShader = 'varying vec2 vXY;\n' + s.vertexShader.replace('#include <begin_vertex>', '#include <begin_vertex>\n vXY = vec2(-position.z, position.x);');
  s.fragmentShader = 'varying vec2 vXY; uniform sampler2D track; uniform vec2 centre;\n' + s.fragmentShader.replace('void main() {', `void main() { vec2 off_ = abs(vXY - centre);
    if (max(off_.x, off_.y) < 20.0 && textureLod(track, vXY / 40.96, 0.0).r < -0.012) discard;`);
};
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
let gates = [];
// Frost that cloud and wind have built up on the trees near the summit, on the side the wind comes from.
const rimed = { value: 0 };
// `frost` is the tone of a coated branch. A whole tree in it would vanish against the snow, so the simple
// shapes further off, which have no dark undersides, take a greyer one.
// `grows`: the shape draws in to the next simpler one with distance, by Look/grow.hlsl.
const treeMaterial = (frost, grows) => { const m = new THREE.MeshLambertMaterial({ vertexColors: true }); m.onBeforeCompile = s => {
  s.uniforms.thinned = thinned; s.uniforms.rimed = rimed; s.uniforms.shaken = shaken; s.uniforms.snapped = bent;
  s.vertexShader = s.vertexShader.replace('#include <common>', `#include <common>
${thinSource} uniform float rimed; uniform vec4 shaken[8], snapped[8]; varying float vThin; varying vec3 vLimb;
#undef saturate
${HLSL} ${snapSource}
vec4 bentOf(vec3 foot) { for (int i = 0; i < 8; i++) if (snapped[i].w > 0.0 && distance(foot.xz, snapped[i].xy) < 0.3) return snapped[i]; return vec4(0.0); }
vec3 downhill(vec3 p) { return vec3(-p.z, p.x, p.y); }
vec3 onPage(vec3 p) { return vec3(p.y, p.z, -p.x); }` + (grows ? `
attribute vec4 growTo, growLook;
${growSource}` : ''))
    .replace('#include <beginnormal_vertex>', grows ? `vec3 middle_ = instanceMatrix[3].xyz + instanceMatrix[1].xyz * abs(growTo.w) * 0.85;
float in_ = DrawnIn(growTo.w * length(instanceMatrix[1].xyz), distance(middle_, cameraPosition), max(projectionMatrix[0][0], projectionMatrix[1][1]));
vec3 unfolded = Unfolded(growLook.xy), objectNormal = normalize(mix(normal, vec3(unfolded.y, unfolded.z, -unfolded.x), in_));
vColor.rgb = mix(vColor.rgb, vec3(0.04 + 0.5 * (1.0 - growLook.z) + 0.25 * growLook.w), in_);` : '#include <beginnormal_vertex>')
    .replace('#include <defaultnormal_vertex>', `
#ifdef USE_INSTANCING
vec4 bent_ = bentOf(instanceMatrix[3].xyz);
if (bent_.w > 0.0) { mat3 stands = mat3(instanceMatrix); objectNormal = inverse(stands) * onPage(SnapTurned(downhill(stands * objectNormal), SnapTurn(downhill(stands * position), bent_.z, bent_.w))); }
#endif
#include <defaultnormal_vertex>`)
    .replace('#include <begin_vertex>', `#include <begin_vertex>
${grows ? 'transformed += growTo.xyz * in_;' : ''}
vLimb = position;
#ifdef USE_INSTANCING
vec3 foot = instanceMatrix[3].xyz;
vThin = ThinAt(foot.xz);
for (int i = 0; i < 8; i++) if (distance(foot.xz, shaken[i].xy) < 0.3) { // a gust has it: the top goes furthest
  mat3 stands = mat3(instanceMatrix); float high = (stands * position).y;
  transformed += inverse(stands) * vec3(shaken[i].z, 0.0, shaken[i].w) * high * high;
}
if (bent_.w > 0.0) {
  mat3 stands = mat3(instanceMatrix);
  transformed = inverse(stands) * onPage(SnapPlaced(downhill(stands * transformed), downhill(stands * position), bent_.z, bent_.w));
}
if (rimed > 0.0) {
  float own = fract(sin(dot(floor(foot.xz * 4.0), vec2(12.9898, 78.233))) * 43758.5453);
  float high = 1.0 - smoothstep(280.0, 760.0, -foot.z - 1000.0 * smoothstep(1000.0, 1500.0, -foot.x) + 260.0 * (own - 0.5));
  vec3 out3 = normalize(mat3(instanceMatrix) * normal);
  float laden = clamp(rimed - 1.0, 0.0, 1.0), windward = mix(dot(out3, vec3(-0.835, 0.0, 0.55)) + 0.35 * out3.y, 0.9 * out3.y + 0.25 * own, laden); // snow that fell lies on top
  high = mix(high, 1.0, laden);
  vColor.rgb = mix(vColor.rgb, vec3(${frost}), high * min(rimed, 1.0) * smoothstep(-0.05, 0.35, windward));
}
#else
vThin = 0.0;
#endif`);
  s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>\nvarying float vThin; varying vec3 vLimb;\n#undef saturate\n${HLSL} ${growSource}`)
    .replace('#include <clipping_planes_fragment>', `#include <clipping_planes_fragment>
if (vThin > 0.0 && Held(vec3(vLimb.x, vLimb.z, vLimb.y)) < vThin * 0.84) discard;
`).replace('#include <color_fragment>', '#include <color_fragment>\ndiffuseColor.rgb = mix(diffuseColor.rgb, vec3(0.5), 0.75 * vThin); // and paler ink');
}; m.customProgramCacheKey = () => 'tree' + frost + !!grows; return m; };
const treeInk = treeMaterial('1.25'), farInk = treeMaterial('0.5'), growInk = treeMaterial('1.25', true);
const TREES = ['SM_Fir_Tall', 'SM_Fir_Slim', 'SM_Fir_Wide', 'SM_Fir_Young', 'SM_Pine_Twisted'], SWAPS = [0.30, 0.12]; // the shares of the picture where a tree changes shape
const treeShape = (name, level) => {
  const m = models.trees[`${name}_${level}`], g = geometry(m, 3000), ink = unpack(m.ink, Uint8Array), tone = new Float32Array(ink.length);
  for (let i = 0; i < ink.length; i += 3) tone.fill(0.04 + 0.5 * (1 - ink[i] / 255) + 0.25 * ink[i + 2] / 255, i, i + 3);
  g.setAttribute('color', new THREE.BufferAttribute(tone, 3));
  if (m.grow) { // for every point: the way to its place on the next simpler shape, the tree's size, and its normal and ink there
    const w = unpack(m.grow, Int16Array), n = w.length / 8, to = new Float32Array(n * 4), seen = new Float32Array(n * 4);
    for (let i = 0; i < n; i++) { const [x, y, z, size, ...rest] = Array.from(w.subarray(i * 8, i * 8 + 8), v => v / 3000); to.set([y, z, -x, size], i * 4); seen.set(rest, i * 4); }
    g.setAttribute('growTo', new THREE.BufferAttribute(to, 4)); g.setAttribute('growLook', new THREE.BufferAttribute(seen, 4));
  }
  return g;
};
const treeLevels = models.trees.SM_Fir_Tall_2 ? TREES.map(name => [0, 1, 2].map(level => treeShape(name, level))) : []; // older packs have no third shape
const treeShapes = TREES.map(name => treeShape(name, 1)).concat([2, 3].map(k => shape(sim.shapeKinds() + k))); // and those made in code
let built = 0; // the course the scene shows, counted by the simulation
const mountain = new MountainView(sim, mountainBin, scene, look.snow, treeShapes, treeInk, farInk, conv);
const MOUNTAIN = mountain.id;

// A grid over a rectangle of the course, following `heightAt`.
function rail(i, at = sim.railShape(i), tone = 0) {
  const all = doubles(at, 1 + doubles(at, 1)[0]), pos = [];
  for (let k = 1; k < all.length; k += 3) pos.push(...conv(all[k], all[k + 1], all[k + 2]).toArray());
  const geo = new THREE.BufferGeometry(); geo.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); geo.computeVertexNormals();
  if (tone) {  // lit as if level, like the deck of a straight box
    geo.setAttribute('color', new THREE.BufferAttribute(new Float32Array(pos.length).fill(tone), 3));
    geo.setAttribute('normal', new THREE.Float32BufferAttribute(pos.map((_, k) => k % 3 === 1 ? 1 : 0), 3));
  }
  const m = new THREE.Mesh(geo, tone ? rockMat : metalMat); m.castShadow = true; world.add(m);
}
function sheet(x0, x1, y0, y1, step, heightAt, material, skirt, toneAt) {
  const nx = Math.max(2, Math.ceil((x1 - x0) / step)), ny = Math.max(2, Math.ceil((y1 - y0) / step));
  const pos = [], ice = [], grey = [], worn = [], firm = [], idx = [], rim = skirt ? 1 : 0;
  for (let i = -rim; i <= nx + rim; i++) for (let j = -rim; j <= ny + rim; j++) {
    const ci = Math.max(0, Math.min(nx, i)), cj = Math.max(0, Math.min(ny, j)), side = ci !== i || cj !== j;
    const x = x0 + (x1 - x0) * ci / nx, y = y0 + (y1 - y0) * cj / ny;
    pos.push(...conv(x, y, side ? sim.hill(x, y) - 0.1 : heightAt(x, y)).toArray()); // the rim drops to the snow
    ice.push(skirt && !(material === snowMat && i > 0 && i < nx && j > 0 && j < ny) ? -1 : sim.ice(x, y)); grey.push(skirt ? 0 : sim.grey(x, y)); worn.push(material === snowMat ? sim.wornAt(x, y) : 0); firm.push(skirt ? 1 : sim.firmAt(x, y)); // below 0 stays where the fine patch lies: all of a shape on the hill, but only the rim of a jump
  }
  const row = ny + 1 + 2 * rim;
  for (let i = 0; i < nx + 2 * rim; i++) for (let j = 0; j < row - 1; j++) { const a = i * row + j; idx.push(a, a + 1, a + row, a + 1, a + row + 1, a + row); }
  let geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
  geo.setAttribute('ice', new THREE.Float32BufferAttribute(ice, 1));
  geo.setAttribute('grey', new THREE.Float32BufferAttribute(grey, 1));
  geo.setAttribute('worn', new THREE.Float32BufferAttribute(worn, 1));
  geo.setAttribute('firm', new THREE.Float32BufferAttribute(firm, 1));
  geo.setIndex(idx);
  if (skirt) geo = geo.toNonIndexed(); // crisp edges
  geo.computeVertexNormals();
  if (toneAt) {
    const p = geo.attributes.position, tone = new Float32Array(p.count * 3);
    for (let i = 0; i < p.count; i++) tone.fill(toneAt(-p.getZ(i), p.getX(i)), i * 3, i * 3 + 3);
    geo.setAttribute('color', new THREE.BufferAttribute(tone, 3));
  }
  const mesh = new THREE.Mesh(geo, material); mesh.receiveShadow = true; mesh.castShadow = !!skirt; if (skirt && material === snowMat) mesh.customDepthMaterial = look.jumpShade; world.add(mesh);
}

// Snow that heaves up in a scene, a sheet over what lies there. Its rim is under the snow.
let heave = null;
function drawSwell() {
  const [x, y, high, long, wide] = doubles(sim.swell(), 5);
  look.heaving = high > 0;
  if (heave) heave.visible = high > 0;
  if (!(high > 0)) return;
  const step = 0.25, nx = Math.ceil(2 * long / step), ny = Math.ceil(2 * wide / step);
  if (!heave) {
    const idx = [], n = (nx + 1) * (ny + 1), geo = new THREE.BufferGeometry();
    for (let i = 0; i < nx; i++) for (let j = 0; j < ny; j++) { const a = i * (ny + 1) + j; idx.push(a, a + 1, a + ny + 1, a + 1, a + ny + 2, a + ny + 1); }
    geo.setAttribute('position', new THREE.BufferAttribute(new Float32Array(n * 3), 3)); geo.setAttribute('ice', new THREE.BufferAttribute(new Float32Array(n), 1)); geo.setAttribute('worn', new THREE.BufferAttribute(new Float32Array(n), 1));
    geo.setIndex(idx); heave = new THREE.Mesh(geo, snowMat); heave.frustumCulled = false; heave.receiveShadow = true; scene.add(heave);
  }
  const p = heave.geometry.attributes.position;
  for (let i = 0; i <= nx; i++) for (let j = 0; j <= ny; j++) { const px = x + (2 * i / nx - 1) * long, py = y + (2 * j / ny - 1) * wide; p.setXYZ(i * (ny + 1) + j, py, sim.hill(px, py) + Math.min(0.012, sim.swellAt(px, py) - 0.03), -px); }
  p.needsUpdate = true; heave.geometry.computeVertexNormals();
}

function pole(x, y, color) {
  const m = new THREE.Mesh(new THREE.CylinderGeometry(0.05, 0.05, 1.8, 8), grey(color));
  m.position.copy(conv(x, y, sim.hill(x, y) + 0.9)); m.castShadow = true; world.add(m);
}

// Trees on the run come from the course, the rest from core/Scenery.h. Each is x, y, z, yaw, scale, kind.
const groves = []; // trees that change shape with distance: their places, and a mesh for each shape
function sortTrees() {
  const zoom = Math.max(camera.projectionMatrix.elements[0], camera.projectionMatrix.elements[5]), eye = camera.position;
  for (const { meshes, all, size } of groves) {
    const counts = [0, 0, 0];
    for (let i = 0; i < all.length; i += 16) {
      const k = Math.hypot(all[i + 4], all[i + 5], all[i + 6]) * size, share = zoom * k / Math.hypot(all[i + 12] - eye.x, all[i + 13] + 0.85 * k - eye.y, all[i + 14] - eye.z);
      const level = share > SWAPS[0] ? 0 : share > SWAPS[1] ? 1 : 2, to = meshes[level].instanceMatrix.array, at = counts[level]++ * 16;
      for (let j = 0; j < 16; j++) to[at + j] = all[i + j];
    }
    meshes.forEach((mesh, level) => { mesh.count = counts[level]; mesh.instanceMatrix.needsUpdate = true; });
  }
}
function forest(places) {
  groves.length = 0;
  const m = new THREE.Matrix4(), q = new THREE.Quaternion();
  treeShapes.forEach((shape, kind) => {
    const mine = places.filter(p => p[5] === kind), mesh = new THREE.InstancedMesh(shape, treeInk, mine.length);
    mine.forEach(([x, y, z, yaw, k], n) => mesh.setMatrixAt(n, m.compose(conv(x, y, z), q.setFromAxisAngle(WORLD_UP, -yaw), new THREE.Vector3(k, k, k))));
    if (treeLevels[kind]) {
      const meshes = treeLevels[kind].map(g => new THREE.InstancedMesh(g, growInk, mine.length));
      for (const one of meshes) { one.frustumCulled = false; world.add(one); }
      groves.push({ meshes, all: mesh.instanceMatrix.array, size: treeLevels[kind][0].attributes.growTo.getW(0) });
      return;
    }
    mesh.frustumCulled = false; world.add(mesh); // their shadows are in the shade map
  });
}

// ---------- the mountain around the run, from core/Scenery.h ----------
const CHAIR = 4, propInk = new THREE.MeshLambertMaterial({ vertexColors: true });
const ACROSS = new THREE.Vector3(1, 0, 0), placed = new THREE.Matrix4(), turned = new THREE.Quaternion(), tilted = new THREE.Quaternion(), sized = new THREE.Vector3();
let chairs = null;
function shape(i, snow) { return cut(sim.shapeVertices(i), sim.shapeVertexCount(i), sim.shapeIndices(i), sim.shapeIndexCount(i), snow); }
function cut(corners, n, indices, count, snow, iced) {
  const v = new Float32Array(sim.memory.buffer, corners, n * 7), g = new THREE.BufferGeometry();
  const pos = new Float32Array(n * 3), nor = new Float32Array(n * 3), tone = new Float32Array(n * 3);
  for (let k = 0; k < n; k++) { const a = k * 7; pos.set([v[a + 1], v[a + 2], -v[a]], k * 3); nor.set([v[a + 4], v[a + 5], -v[a + 3]], k * 3); tone.fill(v[a + 6], k * 3, k * 3 + 3); }
  g.setAttribute('position', new THREE.BufferAttribute(pos, 3)); g.setAttribute('normal', new THREE.BufferAttribute(nor, 3));
  if (snow) for (const [name, sign] of [['ice', 1], ['grey', -1]]) g.setAttribute(name, new THREE.BufferAttribute(iced ? Float32Array.from({ length: n }, (_, k) => Math.max(0, sign * v[k * 7 + 6])) : new Float32Array(n), 1)); else g.setAttribute('color', new THREE.BufferAttribute(tone, 3));
  g.setIndex(new THREE.BufferAttribute(new Uint32Array(sim.memory.buffer, indices, count).slice(), 1));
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
// Everything that stands in many places. On the mountain it casts live shadows, as there is no shade map there.
function props(shadows) {
  for (let i = 0; i < sim.shapeKinds(); i++) {
    const count = i === CHAIR ? sim.chairCount() : sim.placementCount(i); if (!count) continue;
    const mesh = new THREE.InstancedMesh(shape(i), propInk, count);
    if (i === CHAIR) chairs = mesh; else stand(mesh, sim.placementList(i), count);
    mesh.frustumCulled = false; mesh.castShadow = shadows; world.add(mesh);
  }
  // Ropes, fallen trees, tunnels and the like, made in one piece.
  const made = shape(sim.shapeKinds() + 1); if (!made.index?.count) return;
  const whole = new THREE.Mesh(made, propInk); whole.castShadow = shadows; world.add(whole);
}
function beside() {
  props(false);
  const kinds = sim.shapeKinds();
  const land = new THREE.Mesh(shape(kinds, true), snowMat); land.receiveShadow = true; land.frustumCulled = false;
  world.add(land);
}
// Christmas lights, from core/TreeLights.h. #month=12 shows them all year, and any other number takes them down.
const bulbs = new THREE.Group(); scene.add(bulbs);
const MONTH = +(new URLSearchParams(location.hash.slice(1)).get('month') ?? new Date().getMonth() + 1);
const strings = []; // a mesh for each kind of tree, made when first needed
function string(kind) {
  const n = sim.bulbCount(kind), at = new Int16Array(sim.memory.buffer, sim.bulbList(kind), n * 3), pos = [], which = [], idx = [], g = new THREE.BufferGeometry();
  for (let i = 0; i < n; i++) {
    for (let c = 0; c < 4; c++) { pos.push(at[i * 3 + 1] / 100, at[i * 3 + 2] / 100, -at[i * 3] / 100); which.push(c & 1 ? 1 : -1, c & 2 ? 1 : -1, i); }
    idx.push(i * 4, i * 4 + 1, i * 4 + 2, i * 4 + 1, i * 4 + 3, i * 4 + 2);
  }
  g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setAttribute('which', new THREE.Float32BufferAttribute(which, 3)); g.setIndex(idx);
  return g;
}
function hangLights() {
  bulbs.children.forEach(m => m.dispose()); bulbs.clear();
  const count = sim.litTrees(MONTH), all = doubles(sim.litList(), count * 6).slice(), one = new THREE.Matrix4();
  for (let kind = 0; sim.bulbCount(kind); kind++) {
    const mine = []; for (let i = 0; i < all.length; i += 6) if (all[i + 5] === kind) mine.push(all.subarray(i, i + 6));
    if (!mine.length) continue;
    const mesh = new THREE.InstancedMesh(strings[kind] ??= string(kind), bulbInk, mine.length);
    mine.forEach(([x, y, z, yaw, k], n) => mesh.setMatrixAt(n, one.compose(conv(x, y, z), turned.setFromAxisAngle(WORLD_UP, -yaw), sized.set(k, k, k))));
    mesh.frustumCulled = false; bulbs.add(mesh);
  }
  const long = sim.ribbon(), at = doubles(sim.litList(), long * 4), pos = [], which = [], idx = [];
  if (!long) return;
  for (let i = 0; i < long; i++) {
    for (const side of [-1, 1]) { pos.push(at[i * 4 + 1], at[i * 4 + 2], -at[i * 4] - 5000); which.push(side, 0, 1000); }
    if (at[i * 4 + 3]) idx.push(i * 2 - 2, i * 2 - 1, i * 2, i * 2 - 1, i * 2 + 1, i * 2);
  }
  const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setAttribute('which', new THREE.Float32BufferAttribute(which, 3)); g.setIndex(idx);
  const glowing = new THREE.InstancedMesh(g, bulbInk, 1); glowing.setMatrixAt(0, one.makeTranslation(0, 0, 5000)); // its foot, as the shader sees it, is where no tree sways
  glowing.frustumCulled = false; bulbs.add(glowing);
}
const life = new LifeView(sim, scene, propInk), others = new RidersView(sim, scene, propInk);
life.mesh.castShadow = true;
const cabin = new CabinView(sim, scene, propInk, look, a => { const [n, m, corners, indices] = doubles(a, 4); return cut(corners, n, indices, m); }, conv);
function runLift(seconds) { if (chairs) stand(chairs, sim.chairs(seconds), chairs.count); }

// Draws the course the simulation has made, unless it is already here.
function buildCourse() {
  if (built === sim.courseBuilt()) return;
  built = sim.courseBuilt(); look.course = null; // the fine snow under the rider is laid afresh too
  world.traverse(o => { if (o.isInstancedMesh) o.dispose(); if (!treeShapes.includes(o.geometry) && !treeLevels.flat().includes(o.geometry)) o.geometry?.dispose(); }); world.clear();
  const id = sim.courseId(), open = id === MOUNTAIN; mountain.show(open); look.onMountain = open; rimed.value = sim.courseFrosted(); look.shared.oldTracks.value = open ? 0 : 1; look.shared.high.value = sim.courseHigh(); look.shared.hole.value.x = 1e9; chairs = null;
  lightAsked = false; light(sim.lightFor(id)); $('light').selectedIndex = lightId;
  hangLights();
  if (open) { props(true); return; }
  const length = sim.courseLength();
  const snowy = sim.pathSheets(); look.patched = !sim.pathCount(); if (!look.patched) look.shared.oldTracks.value = 0; // they are drawn from above, and smear on steep snow
  // tracks on snow that hangs or stands on end are only drawn, not cut
  gates = [];
  for (let i = 0; i < sim.sheetCount(); i++) {
    const m = new THREE.Mesh(cut(sim.sheetCorners(i), sim.sheetCornerCount(i), sim.sheetIndices(i), sim.sheetIndexCount(i), i < snowy, true), i < snowy ? snowMat : propInk);
    m.castShadow = i >= snowy; m.receiveShadow = i < snowy; world.add(m); if (sim.sheetGate(i)) gates.push([i, m]);
  }
  if (!snowy) sheet(-25, length + 120, -sim.courseSide() - 17, sim.courseSide() + 17, 0.8, (x, y) => sim.hill(x, y), snowMat, false);
  const trees = [], count = sim.featureCount();
  for (let i = 0; i < count; i++) {
    const [kind, x0, x1, y0, y1] = doubles(sim.feature(i), 6);
    if (kind === KIND.trunk || kind === KIND.boulder || kind === KIND.fallen) continue; // core/Scenery.h draws those
    if (kind === KIND.rail || sim.bends(i)) { rail(i); if (kind === KIND.box) rail(i, sim.bentDeck(i), doubles(sim.boxDeck(i), 5)[4]); continue; }
    const e = 0.001;
    sheet(x0 + e, x1 - e, y0 + e, y1 - e, kind === KIND.rock ? 0.1 : 0.4, (x, y) => { const z = sim.height(x, y); return z > sim.hill(x, y) + 1e-6 ? z + (kind === KIND.rock ? sim.rockRise(i, x, y) : kind === KIND.box ? -0.014 : 0.005) : z - 0.1; }, kind === KIND.box ? metalMat : kind === KIND.rock ? rockMat : snowMat, true, kind === KIND.rock ? (x, y) => sim.rockTone(i, x, y) : null);
    if (kind === KIND.box) { const [a, b, c, d, tone] = doubles(sim.boxDeck(i), 5); sheet(a, b, c, d, 0.4, (x, y) => sim.height(x, y) + 0.001, rockMat, false, () => tone); }
    if (kind === KIND.ramp) { const paint = doubles(sim.lipPaint(i), 12).slice(); for (let k = 0; k < 12; k += 4) sheet(...paint.subarray(k, k + 4), 0.4, (x, y) => sim.height(x, y) + 0.02, dyeMat, false); }
  }
  for (let i = 0; i < sim.treeCount(); i++) trees.push(doubles(sim.tree(i), 6).slice());
  forest(trees); beside();
  for (let i = 0; i < sim.poleCount(); i++) { const [x, y] = doubles(sim.pole(i), 2); pole(x, y, 0.03); }
  if (rockLook) world.add(rocks(sim, rockLook, doubles));
  const dyed = [];
  for (let i = 0; i < sim.dyeCount(); i++) { const at = sim.dyeShape(i), all = doubles(at, 1 + doubles(at, 1)[0]); for (let k = 1; k < all.length; k += 3) dyed.push(...conv(all[k], all[k + 1], all[k + 2]).toArray()); }
  if (dyed.length) { const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(dyed, 3)); g.computeVertexNormals(); world.add(new THREE.Mesh(g, dyeMat)); }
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
  const [chosen, sx, sy] = doubles(sim.spot(), 3);
  if (chosen) for (const side of [-1, 1]) strip(sx - 0.15, sx + 0.15, sy + side * 0.9 - 0.17, sy + side * 0.9 + 0.17); // a dab of paint on each side
  for (let i = 0; i < sim.lessonMarkCount(); i++) {
    const [kind, x, y, length, width] = doubles(sim.lessonMark(i), 5), x0 = x - length / 2, x1 = x + length / 2, y0 = y - width / 2, y1 = y + width / 2, w = 0.3;
    flag(x0, y0); flag(x0, y1);
    if (kind === 2) strip(x0, x1, y0, y1); // a line to hop over
    if (kind !== 0) continue; // a gate is only its two poles
    flag(x1, y0); flag(x1, y1);
    strip(x0, x0 + 3 * w, y0, y1); strip(x1 - 3 * w, x1, y0, y1); // wide enough to see from the start
    strip(x0, x1, y0, y0 + w); strip(x0, x1, y1 - w, y1);
  }
}

// The rider: one skinned model, board and scarf included, with every bone placed by core/RiderPose.h.
const rider = new THREE.Group(); scene.add(rider);
let coat;
const deck = { value: 0 }, dye = { value: new THREE.Vector4() }, dyes = new Float32Array(sim.memory.buffer, sim.scarves(), 24).slice(); // its scarf, and with w at 0 as painted
const CAKED = sim.cakedCount(), caked = { cakedWhere: { value: new Float32Array(sim.memory.buffer, sim.cakedWhere(), CAKED * 4).slice() }, cakedOn: { value: new Float32Array(CAKED) } };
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
  // The red of its paint, which is only the scarf, can be dyed another colour in company. M_Rider in Look/make_look.py does the same.
  // Snow sticks to it by Look/caked.hlsl, and Look/decks.hlsl paints its board.
  coat.onBeforeCompile = s => { s.uniforms.dye = dye; s.uniforms.deck = deck; Object.assign(s.uniforms, caked);
    s.vertexShader = 'varying vec3 vRest;\n' + s.vertexShader.replace('#include <begin_vertex>', '#include <begin_vertex>\nvRest = vec3(-position.z, position.x, position.y);');
    s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>
uniform float deck; uniform vec4 dye, cakedWhere[${CAKED}]; uniform float cakedOn[${CAKED}]; varying vec3 vRest;\n#undef saturate\n${HLSL} ${cakedSource} ${decksSource}`).replace('#include <map_fragment>', `#include <map_fragment>
    float red = clamp((sampledDiffuseColor.r - max(sampledDiffuseColor.g, sampledDiffuseColor.b) * 1.35) * 5.0, 0.0, 1.0);
    diffuseColor.rgb = mix(diffuseColor.rgb, diffuse * dye.rgb * sampledDiffuseColor.r / 0.53, red * dye.a);
    diffuseColor.rgb = diffuse * DeckPaint(vRest, deck, diffuseColor.rgb / max(diffuse, vec3(0.001)));
    float thick = 0.0;
    for (int i = 0; i < ${CAKED}; i++) thick = max(thick, CakedAt(vRest, cakedWhere[i], cakedOn[i]));
    diffuseColor.rgb = mix(diffuseColor.rgb, diffuse * 1.1, CakedShows(vRest, thick));`); };
  mesh.castShadow = true; mesh.frustumCulled = false; rider.add(mesh);
  mesh.bind(new THREE.Skeleton(bones, bones.map((_, i) => new THREE.Matrix4().setPosition(conv(rest[i * 3], rest[i * 3 + 1], rest[i * 3 + 2]).negate()))), new THREE.Matrix4());
}
function pose(dt) {
  const v = doubles(sim.pose(dt), BONES * 7);
  caked.cakedOn.value.set(new Float32Array(sim.memory.buffer, sim.cakedOn(), CAKED));
  bones.forEach((b, i) => { const k = i * 7; b.position.set(v[k + 1], v[k + 2], -v[k]); b.quaternion.set(-v[k + 4], -v[k + 5], v[k + 3], v[k + 6]); });
  const wide = doubles(sim.stretch(), BONES * 3); // only a board's bones differ
  bones.forEach((b, i) => b.scale.set(wide[i * 3 + 1], wide[i * 3 + 2], wide[i * 3]));
  deck.value = sim.deck();
}

// ---------- input ----------
// Keys go by the names Unreal gives them, as in GameUi's settings.
const keys = new Set();
addEventListener('keydown', e => {
  const name = keyName(e.code);
  if (!name || e.target.tagName === 'INPUT' || e.metaKey || (e.ctrlKey && !/^Control/.test(e.code))) return; // the browser's own shortcuts
  e.preventDefault(); keys.add(name);
  if (e.repeat) return;
  usingPad = false; ui.key(name);
  if (!paused) press(name);
});
addEventListener('keyup', e => keys.delete(keyName(e.code)));
function away() { keys.clear(); if (!paused) ui.key('Escape'); } // nobody is at the controls, so hold the ride
addEventListener('blur', away);
document.addEventListener('visibilitychange', () => { if (document.hidden) away(); });
// Keyboard: each control keeps an analog value. A tap moves it one step, holding ramps it,
// and it eases back to 0 once released. It eases faster the higher it is, so a steady
// tapping rhythm settles at a steady partial amount, and faster tapping holds more.
const HOLD_AFTER = 0.1, RAMP = () => sim.uiTrial(0) ? 2 : 1.6, CROSS = () => sim.uiTrial(0) ? 10 : 5;
const axis = () => ({ neg: '', pos: '', value: 0, held: 0 });
const keyLean = axis(), keyFeet = axis(), keyTwist = axis(), keyFore = axis(), keyPress = axis();
const limit = v => Math.max(-1, Math.min(1, v));
function press(name) {
  for (const a of [keyLean, keyFeet, keyTwist, keyFore, keyPress]) if (name === a.neg || name === a.pos) { a.value = limit(a.value + (name === a.pos ? 1 : -1) * +$('tap').value); a.held = 0; }
}
function updateKeys(a, dt, release = +$('ease').value) {
  const dir = (keys.has(a.pos) ? 1 : 0) - (keys.has(a.neg) ? 1 : 0);
  if (dir) {
    a.held += dt;
    if (a.held > HOLD_AFTER) a.value = limit(a.value + dir * (a.value * dir < 0 ? CROSS() : RAMP()) * dt); // changing sides is quick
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
// 0 keyboard, 1 PlayStation, 2 Xbox, whichever was touched last.
let usingPad = false;
const device = () => !pad || !usingPad ? 0 : isXbox(pad) ? 2 : 1;
function readInput(dt) {
  let lean = updateKeys(keyLean, dt);
  const feet = updateKeys(keyFeet, dt);
  let twist = updateKeys(keyTwist, dt, 10); // lets go quickly, so the board stays where you turned it
  let fore = updateKeys(keyFore, dt);
  let front = updateKeys(keyPress, dt, 10);
  let left = Math.max(0, -feet), right = Math.max(0, feet);
  if (pad) {
    const stick = (x, other, dead = 0.08) => Math.abs(x ?? 0) > dead ? Math.sign(x) * (Math.abs(x) - dead) / (1 - dead) : other;
    const [l, t] = ui.settings.swapSticks ? [2, 0] : [0, 2];
    lean = stick(pad.axes[l], lean); 
    const across = pad.axes[t] ?? 0, up = -(pad.axes[t + 1] ?? 0);
    twist = sim.stickTwist(across, up) || twist; front = sim.stickFeet(across, up) || front;
    fore = stick(-(pad.axes[l + 1] ?? 0), fore);
    left = Math.max(left, pad.buttons[6]?.value ?? 0); right = Math.max(right, pad.buttons[7]?.value ?? 0);
    if (pad.buttons.some(b => b.pressed || b.value > 0.1) || [0, 1, 2, 3].some(i => Math.abs(pad.axes[i] ?? 0) > 0.3)) usingPad = true;
  }
  sim.hands(...[12, 13].map((key, i) => +(keys.has(ui.settings.keys[key]) || !!pad?.buttons[4 + i]?.pressed)));
  return { lean, left, right, twist, fore, feet: front };
}
// The PS5 controller's triggers and motors, over WebHID (Chrome and Edge, by cable). The browser asks
// once which device to use, and only after a click.
const SONY = [0x0ce6, 0x0df2].map(productId => ({ vendorId: 0x054c, productId }));
let hid = null, hidLast = '', hidAt = 0;
async function useHid(device) {
  if (!device || hid) return;
  try { if (!device.opened) await device.open(); hid = device; hidLast = ''; } catch (e) { console.warn('controller', e); }
}
const ours = d => SONY.some(f => f.vendorId === d.vendorId && f.productId === d.productId);
navigator.hid?.getDevices().then(all => useHid(all.find(ours))).catch(() => {});
navigator.hid?.addEventListener('connect', e => { if (ours(e.device)) useHid(e.device); });
navigator.hid?.addEventListener('disconnect', e => { if (e.device === hid) hid = null; });
$('feel').onclick = async () => { try { await useHid((await navigator.hid.requestDevice({ filters: SONY }))[0]); } catch (e) { console.warn('controller', e); } $('feel').blur(); };
function feelPad(riding, dt) {
  const offer = !hid && navigator.hid && !fakePad && !riding && /054c|dualsense/i.test(pad?.id ?? '');
  if ($('feel').hidden === !!offer) $('feel').hidden = !offer;
  const report = new Uint8Array(sim.memory.buffer, sim.padReport(riding ? 1 : 0, dt), 48), now = performance.now();
  if (!hid || now < hidAt) return;
  const text = report.join();
  if (text === hidLast) return;
  hidLast = text; hidAt = now + 15;
  hid.sendReport(report[0], report.slice(1)).catch(() => { hid = null; });
}
addEventListener('pagehide', () => { hid?.sendReport(2, new Uint8Array(sim.memory.buffer, sim.padReport(0, 0), 48).slice(1)).catch(() => {}); });
let rumbleAt = 0;
function rumble(strong, weak, ms) { if (hid) return; const k = ui.settings.rumble; if (k) pad?.vibrationActuator?.playEffect?.('dual-rumble', { duration: ms, strongMagnitude: strong * k, weakMagnitude: weak * k })?.catch?.(() => {}); }

// ---------- run ----------
// The best rides, kept from one visit to the next. #friends=3 brings that many scripted friends, and &net=0 to 3
// says how bad the connection to them is.
function keepGhosts() {
  const size = sim.ghostsSave(); if (!size) return;
  vault('readwrite', s => s.put(new Uint8Array(sim.memory.buffer, sim.tracksSaved(), size).slice(), 'ghosts')).catch(() => {}); // storage may be off
}
vault('readonly', s => s.get('ghosts')).then(kept => {
  if (!kept) return;
  const at = sim.room(kept.length); new Uint8Array(sim.memory.buffer).set(kept, at); sim.ghostsLoad(at, kept.length);
}).catch(() => {});
let lastFall = 0, paused = true;
const up = new THREE.Vector3(0, 1, 0);
function settle() { // the rider has just been put somewhere
  keepGhosts();
  if (!sim.returned() && mountain.press()) sim.standAgain(); // the snow under a saved spot stays as it was saved
  buildCourse();
  const s = read(); up.copy(s.up); sim.cameraRestart();
  keyLean.value = keyFeet.value = keyTwist.value = keyFore.value = keyPress.value = 0; lastFall = 0; acc = 0; drawMarks();
}
function applySettings() {
  const s = ui.settings;
  volume(0.8 * s.volume); // the loops are mixed for 0.8, here and in Unreal
  look.shared.steps.value = sim.snowSteps(); if (shadedAt >= 0 && shadedAt !== sim.lightLevel()) shadows();
  [keyLean.neg, keyLean.pos, keyFeet.neg, keyFeet.pos, keyTwist.neg, keyTwist.pos, , keyFore.pos, keyFore.neg, , keyPress.pos, keyPress.neg] = s.keys;
}
function tune() {
  sim.tune(+$('balance').value, +$('bite').value, +$('sidecut').value);
  for (const id of ['slope', 'balance', 'bite', 'sidecut', 'tap', 'ease']) $(id + 'V').textContent = $(id).value;
}
for (const id of ['balance', 'bite', 'sidecut', 'tap', 'ease']) $(id).oninput = tune;
$('slope').onchange = () => { tune(); sim.slope(+$('slope').value); settle(); };
$('reset').onclick = e => { sim.restart(); settle(); e.target.blur(); };
const showFall = (kind, toes) => { if (read().fall) { sim.restart(); settle(); } sim.showFall(kind, toes); }; // from wherever the rider is
['washed out', 'over-edged', 'caught edge', 'crumpled', 'collided', 'over the nose'].forEach((name, i) => { for (const side of ['heels', 'toes']) $('show').append(new Option(`${name}, ${side}`, `${i + 1} ${side}`)); });
$('show').onchange = e => { const [kind, side] = e.target.value.split(' '); showFall(+kind, side === 'toes' ? 1 : -1); e.target.selectedIndex = 0; e.target.blur(); };

function draw(s, dt) {
  up.lerp(s.up, 1 - Math.exp(-dt / 0.05)).normalize();
  const fwd = s.heading.clone().normalize(), right = new THREE.Vector3().crossVectors(fwd, up).normalize();
  rider.position.copy(s.pos); coat.color.setScalar(sim.onRider()); { const i = sim.worn(); dye.value.set(dyes[i * 3], dyes[i * 3 + 1], dyes[i * 3 + 2], i ? 1 : 0); }
  rider.quaternion.setFromRotationMatrix(new THREE.Matrix4().makeBasis(right, up, fwd.clone().negate()));
  pose(dt);
  rider.position.addScaledVector(up, -sim.snowSink());
  for (const [i, m] of gates) m.visible = !sim.sheetHidden(i); // a loop opens where the rider goes through it
  passTime(); life.update(dt, sim.liftTime()); { const t = doubles(sim.shaken(), 32); shaken.value.forEach((v, i) => v.set(t[i * 4 + 1], -t[i * 4], t[i * 4 + 3], -t[i * 4 + 2])); } { const t = doubles(sim.bent(), 32); bent.value.forEach((v, i) => v.set(t[i * 4 + 1], -t[i * 4], t[i * 4 + 2], t[i * 4 + 3])); } drawSwell(); look.update(s, camera); runLift(sim.liftTime()); lookAround(s); look.beckon(doubles(sim.beckon(dt), 5));

  sun.position.copy(s.pos).addScaledVector(toSun, 37); sun.target.position.copy(s.pos);
  const v = doubles(sim.cameraAt(dt), 26); // core/RideCamera.h
  camera.up.set(v[12], v[13], -v[11]);
  camera.position.copy(conv(v[0], v[1], v[2]));
  camera.lookAt(conv(v[3], v[4], v[5])); camera.rotateZ(-v[7] * Math.PI / 180);
  thinned.value.forEach((t, i) => t.set(v[15 + 3 * i], -v[14 + 3 * i], v[16 + 3 * i]));
  const lens = sim.lens(v[6], camera.aspect); // half a screen is a narrow one
  if (Math.abs(camera.fov - lens) > 0.01) { camera.fov = lens; camera.updateProjectionMatrix(); }
  others.update(dt, camera); cabin.update(camera); look.indoors = cabin.room.visible && cabin.whole.visible; look.passSnow(sim, camera, dt);
  look.setEvening(doubles(sim.evening(-camera.position.z, camera.position.x, camera.position.y), 14));
}


// #mission=4 goes straight to that one, once the mountain is here, and &scene=after to one of its scenes. #trail=2 starts on that trail, and &at=100 that many metres along it.
const wanted = new URLSearchParams(location.hash.slice(1));
if (wanted.has('mission')) sim.uiMission(+wanted.get('mission') - 1);
if (wanted.has('scene')) sim.uiScene(['before', 'during', 'after', 'lost', 'amid'].indexOf(wanted.get('scene')));
if (wanted.has('trail')) sim.startOn(+wanted.get('trail'), +(wanted.get('at') ?? 0));
if (wanted.has('friends')) { sim.wear(+(wanted.get('scarf') ?? 0)); sim.friends(+wanted.get('friends') || 3, +(wanted.get('net') ?? 2)); sim.top(); }
if (wanted.has('plan')) sim.friendsPlan(+wanted.get('plan'), +(wanted.get('said') ?? 0)); // with friends: 1 shows how a guest is asked about the next hill, 2 and 3 how the host waits
if (wanted.has('update')) sim.updateStage(+wanted.get('update')); // 1 to 4: a new version is out, is coming, is there, didn't come
if (wanted.has('half')) sim.split(+wanted.get('half')); // #course=3&friends=1&half=2 shows the menus as the second half of a split screen has them
addEventListener('pagehide', () => { mountain.press(); sim.ghostsOver(); keepGhosts(); });
function lookAround(s) {
  const x = -s.pos.z, y = s.pos.x, name = mountain.discover(x, y);
  mountain.update(x, y);
  if (name) ui.found(name);
}

const HEARD = 27; // what sim.sounds() gives: 12 loops, two pitches and 13 hits
const DT = 1 / 120; let acc = 0, last = performance.now();
function tick(dt, input) {
  acc += dt * sim.pace();
  while (acc >= DT) { sim.step(input.lean, input.left, input.right, input.twist, input.fore ?? 0, input.feet ?? 0); acc -= DT; }
  const s = read();
  if (s.fall && !lastFall) { lastFall = s.fall; rumble(1, 1, 350); }
  hear(doubles(sim.sounds(), HEARD).slice(), doubles(sim.lifeSounds(), 5));
  draw(s, dt);
}
function resize() { renderer.setSize(innerWidth, innerHeight); look.resize(); camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix(); }
addEventListener('resize', resize); resize(); tune(); applySettings(); settle();
for (const id of ['set', 'sound']) $(id).hidden = !location.hash.includes('tune');

// The opening film, if the page was built with one. A normal visit begins with it, and so does a test that asks with #film.
const film = $('film').firstElementChild, filmed = filmUrl && (!location.hash || wanted.has('film'));
if (filmed) {
  film.src = filmUrl; $('film').hidden = false; sim.uiFilm();
  film.play().catch(() => { film.muted = true; film.play().catch(() => {}); }); // a browser allows sound only after a click or key
}
function runFilm() {
  if ($('film').hidden) return 1;
  const picture = sim.uiFilmPicture(), sound = sim.uiFilmSound();
  $('film').style.opacity = picture; film.volume = 0.8 * ui.settings.volume * sound;
  if (!picture && !sound) { film.pause(); film.removeAttribute('src'); film.load(); $('film').hidden = true; }
  return 1 - sound; // what is left for the mountain's own
}

// The menus go first: they say whether the ride moves.
const QUIET = new Array(HEARD).fill(0); QUIET[12] = QUIET[13] = 1; // no loops, at normal pitch
const clicked = (room, rate, n) => { const at = sim.clicked(room, rate); return new Float32Array(sim.memory.buffer, at, n); };
function advance(dt) {
  findPad(); sim.device(device());
  sim.uiFilmLeft(film.currentTime > 0 && film.duration ? film.duration - film.currentTime : -1);
  ui.hold(keys.has(ui.settings.keys[6]), keys.has(ui.settings.keys[9]));
  sim.uiKeys(keys.has('D') - keys.has('A'), keys.has('S') - keys.has('W'));
  const now = ui.step(pad, dt), own = runFilm();
  paused = now.paused;
  if (now.settingsChanged) applySettings();
  if (now.placed) settle(); else if (now.marked) drawMarks();
  if (now.quit) close(); // a browser only allows this for a window that a page opened
  if (paused) { hear(QUIET); draw(read(), sim.telling() ? dt : 0); } else tick(dt, readInput(dt));
  feelPad(!paused, dt);
  if (!paused && performance.now() > rumbleAt) { const [heavy, light] = doubles(sim.motors(), 2); if (heavy + light > 0.02) { rumble(heavy, light, 60); rumbleAt = performance.now() + 50; } }
  const air = doubles(sim.air(sim.liftTime(), paused ? 1 : 0, dt), 91);
  around(air, own); // the wind goes on behind a menu
  music(doubles(sim.music(paused ? 1 : 0, own < 1 ? 1 : 0, dt), 3), tune => words(sim.musicFile(tune)), own);
  answer(doubles(sim.space(), 34).slice(), clicked);
  speak(doubles(sim.speech(), 13), clip => words(sim.clipName(clip)), paused ? 0 : own);
  { const pitch = sim.blip(); if (pitch) letter(pitch, own); }
  tell(sim.sceneVoice(), () => words(sim.sceneClip()), paused && !sim.telling() ? 0 : own);
  document.body.style.cursor = paused || location.hash ? '' : 'none';
}
// A photographer's picture (core/Photos.h): the ride as it is now, seen from where they stand, cut out of the middle of a frame nobody sees.
const photoEye = new THREE.PerspectiveCamera(), album = [];
function snap(x, y, z, tx, ty, tz, fov, shape) {
  photoEye.copy(camera); photoEye.up.set(0, 1, 0); photoEye.position.copy(conv(x, y, z)); photoEye.lookAt(conv(tx, ty, tz)); photoEye.fov = fov; photoEye.updateProjectionMatrix();
  others.update(0, photoEye); look.render(scene, photoEye);
  const from = renderer.domElement, to = document.createElement('canvas'); to.height = from.height; to.width = Math.round(from.height * shape);
  to.getContext('2d').drawImage(from, (from.width - to.width) / 2, 0, to.width, to.height, 0, 0, to.width, to.height);
  others.update(0, camera);
  return to;
}
function takePhotos() {
  const [i, ...from] = doubles(sim.photoToTake(), 9);
  if (i >= 0) ui.hang('photo' + i, album[i] = snap(...from));
  const keep = sim.photoToSave();
  if (keep >= 0 && album[keep]) album[keep].toBlob(b => { const a = document.createElement('a'); a.href = URL.createObjectURL(b); a.download = `Heelside ${keep + 1}.png`; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 1e4); });
}
function render() { takePhotos(); sortTrees(); look.fold(scene); look.render(scene, camera); ui.draw(); }
function frame(now) { const dt = Math.min(0.05, (now - last) / 1000); last = now; advance(dt); render(); requestAnimationFrame(frame); }

// With #manual a test moves the clock. `pad` is { lean, left, right, twist, press, id } or null, and
// press lists button numbers.
const setPad = p => {
  const b = Array.from({ length: 17 }, (_, i) => ({ pressed: !!p?.press?.includes(i), value: 0 }));
  if (p) { b[6].value = p.left ?? 0; b[7].value = p.right ?? 0; }
  const body = [p?.lean ?? 0, -(p?.fore ?? 0)], feet = [p?.twist ?? 0, -(p?.feet ?? 0)];  // on whichever sticks the settings put them
  const axes = ui.settings.swapSticks ? [...feet, ...body] : [...body, ...feet];
  if (p?.stickY !== undefined) axes[1] = p.stickY;  // for the menus, always the left one
  fakePad = p && { id: p.id ?? 'DualSense', mapping: 'standard', axes, buttons: b };
};
if (location.hash.includes('manual')) window.rig = { album, takePhotos, snap, bulbs, cabin, rider,
  held, hours: () => hours, groves, showFall, sim, camera, render, ui, light, mountain, renderer, pad: setPad,
  levels() { const all = []; for (let i = 0; sim.levelNumber(i); i++) all.push({ key: words(sim.levelKey(i)), number: sim.levelNumber(i) }); return all; },
  lookAt(number, x, speed = 8) { sim.lookAt(number, x, speed); settle(); for (let i = 0; i < 6; i++) tick(1 / 60, { lean: 0, left: 0, right: 0, twist: 0 }); },
  others() { return Array.from({ length: sim.riderCount() }, (_, i) => { const [x, y, z, doing, speed, id] = doubles(sim.rider(i), 6); return { x, y, z, doing, speed, id, who: words(sim.riderWords(i)) }; }); },
  getUp: () => sim.getUp(), style(i) { sim.cameraStyle(i); settle(); }, // one of the cameras, by its place in core/RideCamera.h
  look, startAt(trail, at) { sim.startOn(trail, at); settle(); },
  step(frames = 1, dt = 1 / 60) { for (let i = 0; i < frames; i++) advance(dt); return this.status(); },
  status() {
    const [time, finished, lesson, step, progress, passed, failed, stars] = doubles(sim.ride(), 8);
    return { ...read(), paused, time, finished, course: sim.courseId() + 1, spot: sim.spot() && doubles(sim.spot(), 1)[0] > 0, advice: words(sim.advice()), mission: (([id, passed, failed, stars, time]) => ({ id, passed: !!passed, failed: !!failed, stars, time, said: words(sim.missionWords()) }))(doubles(sim.mission(), 5)), lesson: { id: lesson, step, progress, passed: !!passed, failed: !!failed, stars } };
  },
}; else requestAnimationFrame(frame);
