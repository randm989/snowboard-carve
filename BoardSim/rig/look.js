// Draws the page in ink. The look itself is in Look/ink.hlsl and Look/snow.hlsl, which Unreal
// compiles too; this gives them their textures and turns the few HLSL words into GLSL.
import * as THREE from 'three';
import inkSource from '../../Look/ink.hlsl';
import snowSource from '../../Look/snow.hlsl';
import realSource from '../../Look/real.hlsl';
import skySource from '../../Look/sky.hlsl';
import flakeSource from '../../Look/flakes.hlsl';
import wornSource from '../../Look/worn.hlsl';
import groomSource from '../../Look/groom.hlsl';
import foldSource from '../../Look/fold.hlsl';
import spraySource from '../../Look/spray.hlsl';
import powderSource from '../../Look/powder.hlsl';
import noiseUrl from '../../Look/noise.png';
import splatUrl from '../../Look/splats.png';
import bristleUrl from '../../Look/bristles.png';

const SIZE = 1024, CELL = 0.04, REACH = SIZE * CELL, PATCH = 8, FINE = 0.05, GRAINS = 1500 + 720, FLAKES = 4000;
const IN_HOLE = `vec2 inHole = abs(vXY - hole); if (vIce > -0.5 && max(inHole.x, inHole.y) < ${(PATCH / 2 - 0.1).toFixed(1)}) discard;`; // the fine patch lies here
export const HLSL = `
#define float2 vec2
#define float3 vec3
#define float4 vec4
#define fmod mod
#define lerp mix
#define frac fract
#define ddx dFdx
#define ddy dFdy
#define atan2(y, x) atan(y, x)
#define saturate(x) clamp(x, 0.0, 1.0)
#define TEX float unused
#define TEXARGS 0.0
`;
const texture = async (url, repeat) => {
  const t = await new THREE.TextureLoader().loadAsync(url);
  if (repeat) t.wrapS = t.wrapT = THREE.RepeatWrapping;
  t.flipY = false; t.premultiplyAlpha = false; t.anisotropy = 8;
  return t;
};

export class Look {
  static async load(renderer, sim) { return new Look(renderer, sim, await texture(noiseUrl, true), await texture(splatUrl, false), await texture(bristleUrl, true)); }

  constructor(renderer, sim, noise, splats, bristles) {
    this.renderer = renderer; this.sim = sim;
    const gl = renderer.getContext(); gl.getExtension('OES_texture_float_linear');
    this.cells = new Float32Array(SIZE * SIZE * 2);
    this.track = new THREE.DataTexture(this.cells, SIZE, SIZE, THREE.RGFormat, THREE.FloatType);
    this.track.wrapS = this.track.wrapT = THREE.RepeatWrapping; this.track.minFilter = this.track.magFilter = THREE.LinearFilter;
    this.from = SIZE; this.to = -1; // rows waiting to be sent
    this.shared = { track: { value: this.track }, noise: { value: noise }, bristles: { value: bristles }, centre: { value: new THREE.Vector2() }, middle: { value: new THREE.Vector2() }, board: { value: new THREE.Vector2() }, hole: { value: new THREE.Vector2(1e9, 0) }, toSun: { value: new THREE.Vector3(0, 0, 1) }, seconds: { value: 0 }, shade: { value: null }, shadeFrame: { value: new THREE.Vector4() }, oldTracks: { value: 1 }, high: { value: 0 }, steps: { value: 0 }, evening: { value: new THREE.Vector2() }, lamps: { value: [0, 1, 2].map(() => new THREE.Vector4()) } };

    this.foldTable = new THREE.DataTexture(new Float32Array(sim.foldCount() * 28), 7, sim.foldCount(), THREE.RGBAFormat, THREE.FloatType); this.folds = { value: 0 }; this.foldHalf = { value: 16 }; this.sea = { value: new THREE.Vector3() }; this.shared.sea = this.sea;
    this.snow = this.snowMaterial(false);
    // A jump casts no shadow where the fine patch lies in its place, or every track on it would be in shade.
    this.jumpShade = new THREE.MeshDepthMaterial({ depthPacking: THREE.RGBADepthPacking, side: THREE.DoubleSide });
    this.jumpShade.onBeforeCompile = s => {
      s.uniforms.hole = this.shared.hole;
      s.vertexShader = `attribute float ice; varying float vIce; varying vec2 vXY;\n` + s.vertexShader.replace('#include <begin_vertex>', `#include <begin_vertex>
        vXY = vec2(-position.z, position.x); vIce = ice;`);
      s.fragmentShader = `varying float vIce; varying vec2 vXY; uniform vec2 hole;\n` + s.fragmentShader.replace('void main() {', `void main() { ${IN_HOLE}`);
    };
    const side = PATCH / FINE + 1, geo = new THREE.BufferGeometry(), index = [];
    geo.setAttribute('position', new THREE.BufferAttribute(new Float32Array(side * side * 3), 3));
    geo.setAttribute('normal', new THREE.BufferAttribute(new Float32Array(side * side * 3), 3));
    geo.setAttribute('ice', new THREE.BufferAttribute(new Float32Array(side * side), 1));
    geo.setAttribute('worn', new THREE.BufferAttribute(new Float32Array(side * side), 1));
    geo.setAttribute('grey', new THREE.BufferAttribute(new Float32Array(side * side), 1));
    geo.setAttribute('firm', new THREE.BufferAttribute(new Float32Array(side * side), 1));
    geo.setAttribute('bed', new THREE.BufferAttribute(new Float32Array(side * side * 4), 4));
    for (let i = 0; i < side - 1; i++) for (let j = 0; j < side - 1; j++) { const a = i * side + j; index.push(a, a + 1, a + side, a + 1, a + side + 1, a + side); }
    geo.setIndex(index); this.side = side;
    this.patch = new THREE.Mesh(geo, this.snowMaterial(true)); this.patch.frustumCulled = false; this.patch.receiveShadow = true;

    const flying = new THREE.BufferGeometry();
    flying.setAttribute('position', new THREE.BufferAttribute(new Float32Array(GRAINS * 3), 3));
    flying.setAttribute('kind', new THREE.BufferAttribute(new Float32Array(GRAINS * 3), 3)); // volume, age, id
    flying.setAttribute('going', new THREE.BufferAttribute(new Float32Array(GRAINS * 3), 3)); // velocity
    this.spray = new THREE.Points(flying, new THREE.ShaderMaterial({ depthWrite: false, transparent: true, // paint has no outline
      uniforms: { splats: { value: splats }, tall: { value: 1 }, rider: { value: new THREE.Vector3() } },
      vertexShader: `attribute vec3 kind, going; uniform vec3 rider; uniform float tall; varying vec2 sheet, turn; varying vec2 paint; varying float thin;
        ${HLSL} ${spraySource}
        void main() {
          thin = ClumpStretch(kind.x, length(going), kind.z); vec2 way = (modelViewMatrix * vec4(going, 0.0)).xy + vec2(1e-5, 0.0); turn = normalize(way); vec4 look = Clump(kind.x, kind.y, kind.z); sheet = look.zw * 0.25; paint = vec2(ClumpInk(kind.x, kind.z), look.y);
          vec4 p = modelViewMatrix * vec4(position, 1.0); gl_Position = projectionMatrix * p;
          if (Powder(kind.x, kind.z)) { vec3 to = (modelViewMatrix * vec4(rider, 1.0)).xyz, line = normalize(to); float along = dot(p.xyz, line); paint.y *= PowderClears(length(p.xyz - line * along), along, length(to), look.x); }
          gl_PointSize = clamp(look.x * projectionMatrix[1][1] * tall * 0.5 / -p.z, 1.5, kind.x < 0.0 ? 420.0 : 200.0);
        }`,
      fragmentShader: `uniform sampler2D splats; varying vec2 sheet, turn, paint; varying float thin;
        ${HLSL} ${spraySource} ${powderSource}
        void main() {
          vec2 q = vec2(gl_PointCoord.x - 0.5, 0.5 - gl_PointCoord.y); q = vec2(q.x * turn.x + q.y * turn.y, (q.y * turn.x - q.x * turn.y) * thin) + 0.5;
          if (min(q.x, q.y) < 0.02 || max(q.x, q.y) > 0.98) discard;
          gl_FragColor = vec4(vec3(paint.x), IsPowder(paint.x) ? PowderPaint(sheet + q * 0.25, paint.y) : ClumpPaint(texture2D(splats, sheet + q * 0.25).r, paint.y, paint.x));
        }` }));
    this.spray.frustumCulled = false; this.spray.renderOrder = 1;

    // Falling snow: every flake is a number, and Look/flakes.hlsl does the rest.
    const falling = new THREE.BufferGeometry();
    falling.setAttribute('position', new THREE.BufferAttribute(Float32Array.from({ length: FLAKES * 3 }, (_, i) => i % 3 ? 0 : i / 3), 3));
    this.flakes = new THREE.Points(falling, new THREE.ShaderMaterial({ depthWrite: false, transparent: true,
      uniforms: { eye: { value: new THREE.Vector3() }, eyeSpeed: { value: new THREE.Vector3() }, seconds: { value: 0 }, snowfall: { value: 0 }, tall: { value: 1 }, pace: { value: 1 } },
      vertexShader: `uniform vec3 eye, eyeSpeed; uniform float seconds, snowfall, tall, pace; varying vec2 turn, paint; varying float thin;
        ${HLSL} ${flakeSource}
        void main() {
          vec3 from = FlakeFrom(position.x, eye, seconds), drift = FlakeDrift(position.x, eyeSpeed, pace);
          vec4 look = FlakeLook(position.x, position.x / ${FLAKES.toFixed(1)}, snowfall, length(drift), length(from), pace); thin = look.y; paint = look.zw;
          vec4 p = viewMatrix * vec4(cameraPosition + vec3(from.y, from.z, -from.x), 1.0); gl_Position = projectionMatrix * p;
          vec4 q = projectionMatrix * (p + viewMatrix * vec4(vec3(drift.y, drift.z, -drift.x) * 0.01, 0.0));
          turn = normalize(q.xy / q.w - gl_Position.xy / gl_Position.w + vec2(1e-6, 0.0)); // along its path on the screen
          gl_PointSize = clamp(look.x * thin * projectionMatrix[1][1] * tall * 0.5 / max(-p.z, 0.1), 2.0 * min(thin, 2.0), 90.0);
          if (paint.y < 0.01) gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        }`,
      fragmentShader: `varying vec2 turn, paint; varying float thin;
        void main() {
          vec2 q = vec2(gl_PointCoord.x - 0.5, 0.5 - gl_PointCoord.y); q = vec2(q.x * turn.x + q.y * turn.y, (q.y * turn.x - q.x * turn.y) * thin);
          float solid = paint.y * smoothstep(0.5, 0.3, length(q)); if (solid < 0.02) discard;
          gl_FragColor = vec4(vec3(paint.x), solid);
        }` }));
    this.flakes.frustumCulled = false; this.flakes.renderOrder = 2; this.eyeWas = new THREE.Vector3(); this.eyeTime = 0;

    this.target = new THREE.WebGLRenderTarget(1, 1, { type: THREE.HalfFloatType, samples: 4 });
    this.target.depthTexture = new THREE.DepthTexture(1, 1, THREE.FloatType);
    this.ink = new THREE.ShaderMaterial({ depthTest: false, depthWrite: false,
      uniforms: { picture: { value: this.target.texture }, depths: { value: this.target.depthTexture }, noise: { value: noise }, pixel: { value: new THREE.Vector2() }, seconds: { value: 0 }, ends: { value: new THREE.Vector2() },
        ahead: { value: new THREE.Vector3() }, across: { value: new THREE.Vector3() }, upward: { value: new THREE.Vector3() }, toSun: { value: new THREE.Vector3(1, 0, 0) }, mist: { value: 0 }, wash: { value: 0 }, night: { value: 0 }, turned: { value: 0 }, fall: { value: 0.15 }, place: { value: new THREE.Vector4() }, beckon: { value: 0 }, gem: { value: new THREE.Vector4() }, way: { value: new THREE.Vector2(1, 0) }, dim: { value: 0 }, solid: { value: 0 }, eye: { value: new THREE.Vector3() }, people: { value: Array.from({ length: 6 }, () => new THREE.Vector4()) } },
      vertexShader: 'varying vec2 at; void main() { at = uv; gl_Position = vec4(position.xy, 0.0, 1.0); }',
      fragmentShader: `varying vec2 at; uniform sampler2D picture, depths, noise; uniform vec2 pixel, ends; uniform float seconds, mist, wash, night, turned, fall; uniform vec3 ahead, across, upward, toSun, eye; uniform vec2 way; uniform vec4 place, gem, people[6]; uniform float beckon, dim, solid; ${HLSL}
        #define NOISE(u) textureLod(noise, u, 0.0)
        #define SCENE(u) texture2D(picture, u).rgb
        #define DEPTH(u) (ends.x * ends.y / (ends.y - texture2D(depths, u).r * (ends.y - ends.x)))
        ${skySource}
        ${inkSource}
        ${realSource}
        void main() { vec3 inked = Ink(0.0, at, pixel, seconds, normalize(ahead + (at.x * 2.0 - 1.0) * across + (at.y * 2.0 - 1.0) * upward), toSun, mist, wash, night, turned, fall, ahead, place, beckon); vec4 c = texture2D(picture, at);
          gl_FragColor = vec4(Shine(0.0, at, pixel, inked, c.rgb, 1.0 - c.a, normalize(ahead + (at.x * 2.0 - 1.0) * across + (at.y * 2.0 - 1.0) * upward), ahead, across, upward, gem, dim, way, solid, seconds, people[0], people[1], people[2], people[3], people[4], people[5], eye), 1.0); }` });
    this.quad = new THREE.Mesh(new THREE.PlaneGeometry(2, 2), this.ink); this.quad.frustumCulled = false;
    this.flat = new THREE.Scene(); this.flat.add(this.quad); this.eye = new THREE.Camera();
  }

  // Lit by the scene for shadows, then toned by SnowValue. The fine one bends to the track, and the
  // broad one leaves a hole for it.
  snowMaterial(fine) {
    const m = new THREE.MeshLambertMaterial({ side: THREE.DoubleSide });
    m.onBeforeCompile = s => {
      Object.assign(s.uniforms, this.shared);
      s.vertexShader = `attribute float ice, worn, firm, grey; attribute vec4 bed; varying vec4 vBed; varying float vIce, vWorn, vFirm, vGrey; varying vec2 vXY; varying vec3 vUp, vEye; uniform sampler2D track; uniform vec2 middle;\n` + s.vertexShader.replace('#include <begin_vertex>', `#include <begin_vertex>
        vXY = vec2(-position.z, position.x); vIce = ice; vGrey = grey; vWorn = worn; vFirm = firm; vBed = bed; vUp = vec3(-normal.z, normal.x, normal.y); vEye = cameraPosition - (modelMatrix * vec4(position, 1.0)).xyz; vEye = vec3(-vEye.z, vEye.x, vEye.y);
        ${fine ? `vec2 out_ = abs(vXY - middle); transformed.y += textureLod(track, vXY / ${REACH.toFixed(2)}, 0.0).r * smoothstep(3.4, 2.4, max(out_.x, out_.y));` : ''}`);
      s.fragmentShader = `varying float vIce, vWorn, vFirm, vGrey; varying vec4 vBed; varying vec2 vXY; varying vec3 vUp, vEye; uniform sampler2D track, noise, shade, bristles; uniform vec2 centre, hole, board; uniform vec3 toSun; uniform vec4 shadeFrame; uniform float seconds, oldTracks, high, steps; uniform vec2 evening; uniform vec4 lamps[3]; ${HLSL}
        #define SHADE(u) texture2D(shade, u).rg
        #define WASH(u) texture2D(noise, u)
        #define WASHED(u, x, y) textureGrad(noise, u, x, y)
        #define GRIT(u, l) textureLod(noise, u, l).b
        #define BARE(u) textureLod(noise, u, 0.0)
        #define TRACK(u) textureLod(track, u, 0.0).rg
        #define BRISTLES(u, x, y) textureGrad(bristles, u, x, y).r
        #define BRANCH
        ${snowSource}
        // Snow packed by other riders: greyer, streaked along the hill. Jumps and boxes give no worn, which reads as 0.
        ${wornSource}
        ${groomSource}\n` + s.fragmentShader
        .replace('void main() {', `void main() { ${fine ? '' : IN_HOLE}`)
        .replace('#include <opaque_fragment>', `vec2 standing = StandingLight(0.0, vXY, shadeFrame); float open = standing.x, low = LowSun(0.0, vXY, normalize(vUp), centre, toSun, steps), lit;
          { // live shadows reach 34 m, so further out they thin away and none springs up whole as the rider comes near
            float full = max(0.0, dot(geometryNormal, directionalLights[0].direction)) * directionalLights[0].color.r * RECIPROCAL_PI * diffuseColor.r;
            float direct = mix(reflectedLight.directDiffuse.r, full, smoothstep(22.0, 33.0, distance(vXY, centre)));
            lit = (direct * open * low + reflectedLight.indirectDiffuse.r) / 0.98;
          }
          Eye = vEye;
          float value = SnowValue(0.0, vXY, normalize(vUp), centre, max(0.0, vIce), vGrey, vFirm, toSun, seconds, oldTracks, high, board);
          if (oldTracks < 0.5) value = Corduroy(0.0, value, vXY, vBed, evening, distance(vXY, centre));
          /* waves */
          value = Footed(value, standing);
          float tone = InShade(value, open, high) * min(1.0, lit), lamp = max(Lamplight(vXY, lamps[0]), max(Lamplight(vXY, lamps[1]), Lamplight(vXY, lamps[2])));
          tone *= 1.0 - WornInk(0.0, vWorn, vXY, tone);
          outgoingLight = (tone + max(0.0, value * 1.18 - tone) * lamp) * LampTint(lamp);
          #include <opaque_fragment>`);
    };
    m.customProgramCacheKey = () => 'snow' + fine;
    return m;
  }

  // Land that folds: everything drawn is bent by Look/fold.hlsl as the last thing its shader does, so shadows, tracks and
  // the rest are worked out on the hill at rest. Call it once a picture with what is on show.
  fold(scene) {
    const { sim } = this, at = sim.foldRows(); this.folds.value = at ? 1 : 0; this.foldHalf.value = sim.foldHalf(); this.sea.value.set(sim.seaFrom(), sim.seaTo(), sim.seaWash()); this.lies = at ? new Float64Array(sim.memory.buffer, sim.foldLies(), 4).slice() : null;
    if (at) { this.foldTable.image.data.set(new Float32Array(sim.memory.buffer, at, this.foldTable.image.data.length)); this.foldTable.needsUpdate = true; }
    if (!at && !this.bends) return;
    this.bends = true; scene.traverse(o => { if (o.material && !o.material.userData.bends) this.bend(o.material); });
  }
  bend(m) {
    const before = m.onBeforeCompile, key = m.customProgramCacheKey(); m.userData.bends = true;
    m.onBeforeCompile = (s, r) => {
      before.call(m, s, r); s.uniforms.foldTable = { value: this.foldTable }; s.uniforms.folds = this.folds; s.uniforms.foldHalf = this.foldHalf; s.uniforms.sea = this.sea;
      s.vertexShader = s.vertexShader.replace('#include <project_vertex>', THREE.ShaderChunk.project_vertex).replace('#include <defaultnormal_vertex>', THREE.ShaderChunk.defaultnormal_vertex)
        .replace('mvPosition = modelViewMatrix * mvPosition;', 'mvPosition = viewMatrix * bent(modelMatrix * mvPosition);')
        .replace('transformedNormal = normalMatrix * transformedNormal;', 'transformedNormal = mat3(viewMatrix) * bentWay((modelMatrix * vec4(position, 1.0)).xyz, mat3(modelMatrix) * transformedNormal);')
        .replace('vec4 p = modelViewMatrix * vec4(position, 1.0);', 'vec4 p = viewMatrix * bent(modelMatrix * vec4(position, 1.0));').replace('vec4 p = viewMatrix * at;', 'vec4 p = viewMatrix * bent(at);')
        .replace('#include <worldpos_vertex>', 'faces = bentWay((modelMatrix * vec4(position, 1.0)).xyz, vec3(0.0, 1.0, 0.0)).y;\n waved = sea.y > 0.0 ? FoldSea(-(modelMatrix * vec4(position, 1.0)).z, -bentWay((modelMatrix * vec4(position, 1.0)).xyz, normalize(mat3(modelMatrix) * objectNormal)).zxy * vec3(1.0, -1.0, -1.0), sea.x, sea.y) * sea.z : 0.0;\n#include <worldpos_vertex>')
        .replace('void main() {', `uniform highp sampler2D foldTable; uniform float folds, foldHalf; uniform vec3 sea; varying float faces, waved;
          #undef saturate
          ${HLSL}
          #define FOLD(row, k) texelFetch(foldTable, ivec2(k, row), 0)
          ${foldSource}
          vec3 folded(vec3 p, vec3 n, float way) { vec3 q = Folded(vec3(-p.z, p.x, p.y), vec3(-n.z, n.x, n.y), way, foldHalf); return vec3(q.y, q.z, -q.x); }
          vec4 bent(vec4 p) { return folds > 0.5 ? vec4(folded(p.xyz, vec3(0.0), 0.0), 1.0) : p; }
          vec3 bentWay(vec3 p, vec3 n) {
            #ifdef USE_INSTANCING
              p = (modelMatrix * instanceMatrix[3]).xyz;
            #endif
            return folds > 0.5 ? folded(p, n, 1.0) : n;
          }
          void main() {`);
      if (s.vertexShader.includes('faces =')) s.fragmentShader = 'varying float faces, waved;\n' + s.fragmentShader.replace('/* waves */', 'value = Swell(0.0, value, vXY, waved);').replace('#include <opaque_fragment>', 'outgoingLight *= mix(0.62, 1.0, smoothstep(-0.5, 0.8, faces)); // FoldShade in Look/fold.hlsl\n#include <opaque_fragment>');
    };
    m.customProgramCacheKey = () => key + ' bent'; m.needsUpdate = true;
  }

  // day: { toSun, painted: [x, y, z] on the simulation's axes, mist, wash, snowfall, night }, as in core/Daylight.h.
  setLight(day) {
    this.shared.toSun.value.set(...day.toSun);
    this.ink.uniforms.mist.value = day.mist; this.ink.uniforms.wash.value = day.wash; this.ink.uniforms.night.value = day.night; this.ink.uniforms.turned.value = day.turned; this.ink.uniforms.fall.value = day.fall; this.ink.uniforms.toSun.value.set(...day.painted);
    this.flakes.material.uniforms.snowfall.value = day.snowfall; this.flakes.visible = day.snowfall > 0;
  }

  // The standing shadows: two bytes a cell, for the sun and for the sky, and columns, rows, corner x and y, and cell size.
  setShade(cells, [columns, rows, x, y, cell]) {
    const t = new THREE.DataTexture(cells, columns, rows, THREE.RGFormat, THREE.UnsignedByteType);
    t.minFilter = THREE.LinearMipmapLinearFilter; t.magFilter = THREE.LinearFilter; t.generateMipmaps = true; t.anisotropy = 8; t.unpackAlignment = 1; t.needsUpdate = true;
    this.shared.shade.value?.dispose(); this.shared.shade.value = t;
    this.shared.shadeFrame.value.set(x, y, 1 / (columns * cell), 1 / (rows * cell));
  }

  resize() {
    const s = this.renderer.getDrawingBufferSize(new THREE.Vector2());
    this.target.setSize(s.x, s.y); this.ink.uniforms.pixel.value.set(1 / s.x, 1 / s.y); this.spray.material.uniforms.tall.value = this.flakes.material.uniforms.tall.value = s.y;
  }

  // Copies the rows of snow that changed, and keeps the fine patch under the rider.
  update(s) {
    const { sim } = this, x = -s.pos.z, y = s.pos.x;
    this.shared.centre.value.set(x, y);
    const clear = Math.max(0, s.pos.y - sim.height(x, y));
    const level = Math.min(1, Math.max(0, (s.up.y - 0.6) / 0.2)); // it is placed as seen from above, so on steep snow it would stretch into a bar
    this.shared.board.value.set(-s.heading.z, s.heading.x).normalize().multiplyScalar(s.fall ? 0 : Math.max(0, 1 - clear / 0.25) * level);
    const from = sim.snowDirtyFrom(), to = sim.snowDirtyTo();
    if (to >= from) {
      this.cells.set(new Float32Array(sim.memory.buffer, sim.snowCells() + from * SIZE * 8, (to - from + 1) * SIZE * 2), from * SIZE * 2);
      this.from = Math.min(this.from, from); this.to = Math.max(this.to, to); sim.snowClean();
    }
    // Its middle lies ahead of the rider, where the camera looks.
    const hx = -s.heading.z, hy = s.heading.x, slip = s.slip || 0, run = s.travel * Math.sqrt(Math.max(0, s.speed * s.speed - slip * slip)), ahead = 1.4 / Math.max(3, s.speed);
    const middle = this.shared.middle.value.set(x + (hx * run - hy * slip) * ahead, y + (hy * run + hx * slip) * ahead);
    const mx = Math.round(middle.x), my = Math.round(middle.y), hole = this.shared.hole.value;
    this.patch.visible = this.patched !== false;
    if (!this.patch.visible) hole.set(1e9, 1e9); else if (hole.x !== mx || hole.y !== my || this.course !== 'laid') this.lay(mx, my); else if (this.heaving || this.heaved) this.lift(mx, my);
    this.heaved = this.heaving;
    if (this.patch.visible) { hole.set(mx, my); this.course = 'laid'; }

    this.spray.material.uniforms.rider.value.copy(s.pos).addScaledVector(s.up, 0.8);
    const n = sim.grainCount(), g = new Float32Array(sim.memory.buffer, sim.grains(), n * 9), geo = this.spray.geometry, p = geo.attributes.position, k = geo.attributes.kind, v = geo.attributes.going;
    for (let i = 0; i < n; i++) { const a = i * 9; p.setXYZ(i, g[a + 1], g[a + 2], -g[a]); k.setXYZ(i, g[a + 3], g[a + 4], g[a + 5]); v.setXYZ(i, g[a + 7], g[a + 8], -g[a + 6]); }
    p.needsUpdate = k.needsUpdate = v.needsUpdate = true; geo.setDrawRange(0, n);
  }

  // Only the snow that heaves has moved, so that alone is asked for again.
  lift(mx, my) {
    const { sim, side } = this, p = this.patch.geometry.attributes.position;
    for (let i = 0; i < side; i++) for (let j = 0; j < side; j++) { const k = i * side + j; p.setY(k, this.flat[k] + sim.swellAt(mx - PATCH / 2 + i * FINE, my - PATCH / 2 + j * FINE)); }
    this.lean();
  }
  lay(mx, my) {
    const { sim, side } = this, geo = this.patch.geometry, p = geo.attributes.position, ice = geo.attributes.ice, worn = geo.attributes.worn, grey = geo.attributes.grey, firm = geo.attributes.firm;
    const iced = this.onMountain && sim.groundIce(mx - PATCH / 2, my - PATCH / 2, FINE, side, side), icy = iced ? new Float32Array(sim.memory.buffer, iced, side * side).slice() : null;
    const at = this.onMountain ? sim.ground(mx - PATCH / 2, my - PATCH / 2, FINE, side, side) : 0; // one call is much quicker than one a spot
    const all = at ? new Float32Array(sim.memory.buffer, at, side * side * 2) : null;
    for (let i = 0; i < side; i++) for (let j = 0; j < side; j++) {
      const x = mx - PATCH / 2 + i * FINE, y = my - PATCH / 2 + j * FINE, k = i * side + j;
      p.setXYZ(k, y, all ? all[k * 2] : sim.snowTop(x, y), -x); ice.setX(k, all ? icy ? icy[k] : 0 : sim.ice(x, y)); grey.setX(k, all ? 0 : sim.grey(x, y)); worn.setX(k, all ? all[k * 2 + 1] : sim.wornAt(x, y));
    }
    firm.array.set(new Float32Array(sim.memory.buffer, sim.firmness(mx - PATCH / 2, my - PATCH / 2, FINE, side, side), side * side)); firm.needsUpdate = true;
    const bed = this.onMountain ? sim.beds(mx - PATCH / 2, my - PATCH / 2, FINE, side, side) : 0, beds = geo.attributes.bed;
    if (bed) beds.array.set(new Float32Array(sim.memory.buffer, bed, side * side * 4)); else beds.array.fill(0);
    beds.needsUpdate = true;
    this.flat ??= new Float32Array(side * side);
    for (let i = 0; i < side; i++) for (let j = 0; j < side; j++) this.flat[i * side + j] = p.getY(i * side + j) - (this.heaving ? sim.swellAt(mx - PATCH / 2 + i * FINE, my - PATCH / 2 + j * FINE) : 0);
    ice.needsUpdate = grey.needsUpdate = worn.needsUpdate = true;
    this.lean();
  }
  lean() {
    const { side } = this, { position: p, normal: n } = this.patch.geometry.attributes, v = new THREE.Vector3();
    const slope = (a, b, steps) => (p.getY(b) - p.getY(a)) / (steps * FINE), last = side - 1;
    for (let i = 0; i < side; i++) for (let j = 0; j < side; j++) {
      const i0 = Math.max(0, i - 1), i1 = Math.min(last, i + 1), j0 = Math.max(0, j - 1), j1 = Math.min(last, j + 1);
      v.set(-slope(i * side + j0, i * side + j1, j1 - j0), 1, slope(i0 * side + j, i1 * side + j, i1 - i0)).normalize();
      n.setXYZ(i * side + j, v.x, v.y, v.z);
    }
    p.needsUpdate = n.needsUpdate = true;
  }

  // How far the snowcats have got, how fresh the snow is ahead of them, then three lamps.
  setEvening(v) { this.shared.evening.value.set(v[0], v[1]); this.shared.lamps.value.forEach((l, i) => l.fromArray(v, 2 + i * 4)); }

  // A place worth finding: its middle on the simulation's axes, its size, and how strongly it calls.
  beckon([x, y, z, size, strength]) { this.calling = [x, y, z]; this.ink.uniforms.place.value.w = size; this.ink.uniforms.beckon.value = strength; }

  // Falling snow has a clock of its own, which runs slower or backwards where time does: see core/Stillness.h.
  passSnow(sim, camera, dt) { const c = camera.position; this.pace = sim.pace_(-c.z, c.x, c.y); this.fallen = (this.fallen ?? 0) + dt * this.pace; }

  render(scene, camera) {
    if (this.to >= this.from) {
      for (let row = this.from; row <= this.to; row++) this.track.addUpdateRange(row * SIZE * 4, SIZE * 4); // three.js counts four numbers a texel here, whatever the format
      this.track.needsUpdate = true; this.from = SIZE; this.to = -1;
    }
    const u = this.ink.uniforms; u.seconds.value = this.shared.seconds.value = performance.now() / 1000; u.ends.value.set(camera.near, camera.far);
    const e = camera.matrixWorld.elements, h = Math.tan(camera.fov * Math.PI / 360), way = (v, i, k) => v.set(-e[i + 2], e[i], e[i + 1]).multiplyScalar(k); // onto the simulation's axes
    camera.updateMatrixWorld(); way(u.ahead.value, 8, -1); way(u.across.value, 0, h * camera.aspect); way(u.upward.value, 4, h);
    if (this.lies) { const [x, y, z, w] = this.lies, q = new THREE.Quaternion(x, y, z, w); for (const v of [u.ahead, u.across, u.upward]) v.value.applyQuaternion(q); } // the sky stays where it is
    if (this.gem) {
      u.eye.value.set(-camera.position.z, camera.position.x, camera.position.y);
      const [x, y, z] = this.gem.at, e = camera.position, rel = (v, x, y, z, w) => v.set(x + e.z, y - e.x, z - e.y, w);
      rel(u.gem.value, x, y, z, this.gem.glow); u.dim.value = this.gem.dim; u.solid.value = this.gem.solid; u.way.value.set(Math.cos(this.gem.yaw), Math.sin(this.gem.yaw)).multiplyScalar(this.gem.walled ? 1 : 0); u.people.value.forEach((v, i) => rel(v, ...this.gem.people.slice(i * 4, i * 4 + 4)));
    } else u.gem.value.w = u.dim.value = u.solid.value = 0;
    if (u.beckon.value > 0) { const [x, y, z] = this.calling, p = u.place.value, eye = camera.position; p.set(x + eye.z, y - eye.x, z - eye.y, p.w); }
    this.flakes.visible = !this.indoors && this.flakes.material.uniforms.snowfall.value > 0;
    const f = this.flakes.material.uniforms, c = camera.position, dt = u.seconds.value - this.eyeTime; f.seconds.value = this.fallen ?? 0; f.pace.value = this.pace ?? 1; f.eye.value.set(-c.z, c.x, c.y);
    if (dt > 0) { const past = f.eye.value.clone().sub(this.eyeWas).divideScalar(dt); if (past.length() < 60) f.eyeSpeed.value.lerp(past, 1 - Math.exp(-dt / 0.1)); this.eyeWas.copy(f.eye.value); this.eyeTime = u.seconds.value; }
    this.renderer.setRenderTarget(this.target); this.renderer.render(scene, camera);
    this.renderer.setRenderTarget(null); this.renderer.render(this.flat, this.eye);
  }
}
