// Draws core/Cabin.h: the room, what stands in it and the stone, by Look/real.hlsl. What is real there goes into the picture as light
// of any strength with nothing in its fourth channel, and look.js puts it over the ink.
import * as THREE from 'three';
import stand from 'stand';
import realSource from '../../Look/real.hlsl';
import { HLSL } from './look.js';

const picture = async (url, repeat) => { const t = await new THREE.TextureLoader().loadAsync(url); t.flipY = false; t.anisotropy = 8; t.wrapS = t.wrapT = THREE.RepeatWrapping; return t; };

export class CabinView {
  constructor(sim, scene, ink, look, shape, conv) {
    Object.assign(this, { sim, look, conv, course: -1 });
    this.whole = new THREE.Group(); scene.add(this.whole);
    this.at = { gem: { value: new THREE.Vector4() }, turned: { value: 0 }, middle: { value: new THREE.Vector4() }, eye: { value: new THREE.Vector3() }, around: { value: new THREE.Vector4() } };
    this.room = new THREE.Mesh(shape(sim.cabinShape(0)), ink); this.outside = new THREE.Mesh(shape(sim.cabinShape(1)), ink); this.outside.castShadow = true; this.boards = new THREE.Mesh(shape(sim.cabinShape(3)), ink); this.boards.castShadow = true;
    this.gem = new THREE.Mesh(shape(sim.cabinShape(2)), this.real(`
      vec3 p = vLocal, d = turnedBy(-turned, vAt - eye); d = normalize(d);
      float k = around.w > 0.0 ? 1.0 : 0.0;
      gl_FragColor = vec4(k > 0.0 ? GemColour(p, normalize(vOwn), d, gem.w, seconds) : GemInk(normalize(vNormal_)), 1.0 - k);`, {}));
    this.whole.add(this.room, this.outside, this.boards, this.gem);
    if (stand.shape) this.makeStand();
  }
  // p on the simulation's axes. The body has vAt, the place, vNormal_, vLocal and vOwn, both in the shape's own axes, and vUv_.
  real(body, uniforms) {
    return new THREE.ShaderMaterial({ side: THREE.DoubleSide, blending: THREE.NoBlending, uniforms: { ...this.at, seconds: this.look.shared.seconds, noise: this.look.shared.noise, ...uniforms },
      vertexShader: `varying vec3 vAt, vNormal_, vLocal, vOwn; varying vec2 vUv_; vec3 sim(vec3 v) { return vec3(-v.z, v.x, v.y); }
        void main() { vec4 w = modelMatrix * vec4(position, 1.0); vAt = sim(w.xyz); vNormal_ = sim(mat3(modelMatrix) * normal); vLocal = sim(position); vOwn = sim(normal); vUv_ = uv; gl_Position = projectionMatrix * viewMatrix * w; }`,
      fragmentShader: `varying vec3 vAt, vNormal_, vLocal, vOwn; varying vec2 vUv_; uniform vec4 gem, middle, around; uniform vec3 eye; uniform float turned, seconds; uniform sampler2D noise;
        ${HLSL}
        #define NOISE(u) textureLod(noise, u, 0.0)
        #define DEPTH(u) 1.0
        ${realSource}
        vec3 turnedBy(float a, vec3 v) { return vec3(v.x * cos(a) - v.y * sin(a), v.x * sin(a) + v.y * cos(a), v.z); }
        ${Object.keys(uniforms).map(n => `uniform sampler2D ${n};`).join(' ')}
        void main() { ${body} }` });
  }
  async makeStand() {
    const b = Uint8Array.from(atob(stand.shape), c => c.charCodeAt(0)).buffer, [n, m] = new Uint32Array(b, 4, 2), v = new Float32Array(b, 12, n * 8), g = new THREE.BufferGeometry();
    const pos = new Float32Array(n * 3), nor = new Float32Array(n * 3), uv = new Float32Array(n * 2);
    for (let i = 0; i < n; i++) { const a = i * 8; pos.set([v[a + 1], v[a + 2], -v[a]], i * 3); nor.set([v[a + 4], v[a + 5], -v[a + 3]], i * 3); uv.set([v[a + 6], v[a + 7]], i * 2); }
    g.setAttribute('position', new THREE.BufferAttribute(pos, 3)); g.setAttribute('normal', new THREE.BufferAttribute(nor, 3)); g.setAttribute('uv', new THREE.BufferAttribute(uv, 2)); g.setIndex(new THREE.BufferAttribute(new Uint32Array(b, 12 + n * 32, m), 1));
    const [color, bumps, rough] = await Promise.all([stand.color, stand.normal, stand.rough].map(picture));
    this.stand = new THREE.Mesh(g, this.real(`
      vec3 paint = pow(texture2D(color, vUv_).rgb, vec3(2.2)), n = normalize(vNormal_), bump = texture2D(bumps, vUv_).rgb * 2.0 - 1.0; bump.y = -bump.y;
      float k = Reality(0.0, vAt - middle.xyz, middle.w);
      vec3 bent = Bumped(n, bump, dFdx(vAt), dFdy(vAt), dFdx(vUv_), dFdy(vUv_));
      vec3 c = k > 0.0 ? StoneColour(0.0, vAt - gem.xyz, bent, normalize(vAt - eye), paint, texture2D(rough, vUv_).g, gem.w, seconds) : vec3(0.0);
      gl_FragColor = vec4(mix(StoneInk(normalize(mix(n, bent, 0.6)), paint), c, k), 1.0 - k);`, { color: { value: color }, bumps: { value: bumps }, rough: { value: rough } }));
    this.whole.add(this.stand); this.course = -1;
  }
  // Once the camera is in its place.
  update(camera) {
    const c = new Float64Array(this.sim.memory.buffer, this.sim.cabin(), 42), { look } = this;
    const [there, x, y, z, yaw, inside, real, sx, sy, sz, gx, gy, gz, shown, glow, gemReal, turned, boards] = c;
    this.whole.visible = there > 0;
    look.gem = there || glow > 0 ? { at: [gx, gy, gz], yaw, walled: there > 0, glow, dim: inside ? 0.42 : 0, people: Array.from(c.slice(18, 42)) } : null;
    if (!there && !shown) return;
    this.whole.visible = true; this.room.visible = inside > 0; if (this.stand) this.stand.visible = inside > 0; this.outside.visible = there > 0 && !inside; this.boards.visible = boards > 0 && !inside; this.gem.visible = shown > 0;
    for (const m of [this.room, this.outside, this.boards]) { m.position.copy(this.conv(x, y, z)); m.rotation.y = -yaw; }
    if (this.stand) { this.stand.position.copy(this.conv(sx, sy, z)); this.stand.rotation.y = -yaw; }
    this.gem.position.copy(this.conv(gx, gy, gz)); this.gem.rotation.y = -turned;
    this.at.gem.value.set(gx, gy, gz, glow); this.at.turned.value = turned; this.at.middle.value.set(sx, sy, sz, real); this.at.around.value.set(gx, gy, gz, gemReal);
    const e = camera.position; this.at.eye.value.set(-e.z, e.x, e.y);
  }
}
