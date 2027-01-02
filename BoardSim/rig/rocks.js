// Three other looks for the rock of a tall cliff (Ledge::crag), to choose from: #rock=1 slabs, 2 layers, 3 brush. Only for this page, and only to look at:
// without it the rock is what core/Scenery.h makes. Lengths in metres, x down the run, y to the right, z up.
import * as THREE from 'three';

const fract = v => v - Math.floor(v), luck = (a, b) => fract(Math.sin(a * 127.1 + b * 311.7 + 17.3) * 43758.5453);
const ease = t => { t = Math.max(0, Math.min(1, t)); return t * t * (3 - 2 * t); }, mix = (a, b, t) => a + (b - a) * t;
function noise(x, y) {
  const i = Math.floor(x), j = Math.floor(y), u = ease(x - i), v = ease(y - j);
  return mix(mix(luck(i, j), luck(i + 1, j), u), mix(luck(i, j + 1), luck(i + 1, j + 1), u), v);
}
const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]], along = (a, b, t) => [mix(a[0], b[0], t), mix(a[1], b[1], t), mix(a[2], b[2], t)];

class Pile {
  pos = []; nor = []; tone = []; edge = []; spot = [];
  // A flat piece whose corners go round. `tone` is how pale it is, 0.9 and more is snow. `lines`: whether its rim is drawn.
  poly(p, out, tone, lines = 1, id = 0) {
    let n = [0, 0, 0];
    for (let i = 0; i < p.length; i++) { const a = p[i], b = p[(i + 1) % p.length]; n[0] += (a[1] - b[1]) * (a[2] + b[2]); n[1] += (a[2] - b[2]) * (a[0] + b[0]); n[2] += (a[0] - b[0]) * (a[1] + b[1]); }
    const size = Math.hypot(...n); if (size < 1e-5) return;
    n = n.map(v => v / size); if (n[0] * out[0] + n[1] * out[1] + n[2] * out[2] < 0) { p = [...p].reverse(); n = n.map(v => -v); }
    const mid = p.reduce((s, q) => [s[0] + q[0] / p.length, s[1] + q[1] / p.length, s[2] + q[2] / p.length], [0, 0, 0]);
    for (let i = 0; i < p.length; i++) { // a fan from the middle, so that every point knows how far the rim is
      const a = p[i], b = p[(i + 1) % p.length], ab = sub(b, a), am = sub(mid, a), long = Math.hypot(...ab) || 1, t = (ab[0] * am[0] + ab[1] * am[1] + ab[2] * am[2]) / long;
      const far = Math.sqrt(Math.max(0, am[0] ** 2 + am[1] ** 2 + am[2] ** 2 - t * t));
      for (const [q, e] of [[a, 0], [b, 0], [mid, far]]) { this.pos.push(q[1], q[2], -q[0]); this.nor.push(n[1], n[2], -n[0]); this.tone.push(tone); this.edge.push(lines ? e : 9); this.spot.push(id); }
    }
  }
  // A triangle whose corners say themselves how far they are from the nearest ridge.
  tri(p, rims, tone, id) {
    let [a, b, c] = p, [d, e, f] = rims; const u = sub(b, a), v = sub(c, a); let n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]; const size = Math.hypot(...n); if (size < 1e-5) return;
    n = n.map(w => w / size); if (n[0] < 0) { [b, c, e, f] = [c, b, f, e]; n = n.map(w => -w); }
    for (const [q, r] of [[a, d], [b, e], [c, f]]) { this.pos.push(q[1], q[2], -q[0]); this.nor.push(n[1], n[2], -n[0]); this.tone.push(tone); this.edge.push(r); this.spot.push(id); }
  }
  mesh(material) {
    const g = new THREE.BufferGeometry();
    for (const [name, v, n] of [['position', this.pos, 3], ['normal', this.nor, 3], ['tone', this.tone, 1], ['rim', this.edge, 1], ['piece', this.spot, 1]]) g.setAttribute(name, new THREE.Float32BufferAttribute(v, n));
    const m = new THREE.Mesh(g, material); m.castShadow = true; m.receiveShadow = true; return m;
  }
}

function cliff(sim, i, box) {
  const [y0, y1, height, face] = box, hill = (x, y) => sim.hill(x, y), keep = y => Math.max(y0 + 0.05, Math.min(y1 - 0.05, y));
  const lip = y => sim.cragLip(i, keep(y)), tall = y => sim.cragTall(i, keep(y));
  const foot = y => hill(lip(y) + face + 0.7, y) - 0.5, top = y => Math.max(hill(lip(y) - 0.3, y) - 0.15, foot(y) + 0.1);
  // How far out the rock stands at a height, before it is broken up: buttresses with gullies between them.
  const wall = (y, z) => {
    const f = foot(y), t = Math.max(0, Math.min(1, (z - f) / Math.max(0.5, top(y) - f)));
    return lip(y) + 0.1 + 0.4 * face * (1 - t) + Math.min(1, tall(y) / 3) * (1 - t) * (0.3 + 0.38 * height * (0.3 + noise(y / 4.3, 207 + 11 * i)));
  };
  return { i, y0, y1, height, face, lip, tall, foot, top, wall };
}

// Snow lying on a shelf: from its front edge (a to b) back into the rock, higher the further in.
function snowOn(pile, a, b, deep, seed) {
  const n = Math.max(1, Math.round(Math.hypot(a[1] - b[1], a[2] - b[2]) / 0.45)), at = k => {
    const p = along(a, b, k / n), end = Math.min(k, n - k) / n, d = deep * (0.35 + 0.9 * luck(seed, k)) * (0.35 + 0.65 * ease(3 * end)), thick = 0.05 + 0.2 * d;
    return [[p[0] - 0.02 - 0.12 * luck(k, seed + 3), p[1], p[2] - 0.03], [p[0] - 0.06, p[1], p[2] + thick], [p[0] - 0.5 * d, p[1], p[2] + thick + 0.24 * d], [p[0] - 1.5 * d - 0.3, p[1], p[2] + thick + 0.85 * d]];
  };
  for (let k = 0; k < n; k++) { const p = at(k), q = at(k + 1); for (let j = 0; j < 3; j++) pile.poly([p[j], q[j], q[j + 1], p[j + 1]], [0.3, 0, 1], j ? 0.97 : 0.9, 0); }
}

// Blocks between parallel beds that dip to one side by `dip` (rad).
function beds(pile, c, o) {
  const cos = Math.cos(o.dip), sin = Math.sin(o.dip), ym = (c.y0 + c.y1) / 2, zm = c.foot(ym), long = (c.y1 - c.y0) / 2 + 6;
  const back = (s, b) => [ym + s * cos - b * sin, zm + s * sin + b * cos];
  let row = 0;
  for (let b = -long * Math.abs(sin) - 9; b < long * Math.abs(sin) + 24; row++) {
    const r = luck(row, 900 + c.i), thick = mix(o.thick[0], o.thick[1], r * r), soft = o.soft && row % 2 ? 1 : 0, b1 = b + thick * (soft ? 0.6 : 1);
    const ledge = o.ledge * (luck(row, 910 + c.i) - 0.5) - (soft ? o.soft : 0);
    for (let s = -long * 1.3 - 3 * luck(row, 920), at = 0; s < long * 1.3; at++) {
      const id = 1000 * row + at + 77 * c.i, L = k => luck(id, k), wide = mix(o.wide[0], o.wide[1], L(1) ** 1.5), s1 = s + wide;
      const [my, mz] = back(s + wide / 2, (b + b1) / 2);
      if (my > c.y0 && my < c.y1 && c.tall(my) > 0.35 && mz > c.foot(my) - 1.6 && mz < c.top(my) - 0.2) {
        const step = ledge + o.step * (L(2) - 0.35) * Math.min(1, c.tall(my) / 4), yaw = o.turn * (L(3) - 0.5), lean = o.lean * (L(4) - 0.35);
        const gap = o.gap, skew = o.skew * (L(5) - 0.5);
        const point = (u, v, deep = 0) => {
          const [y, z0] = back(s + gap + (wide - 2 * gap) * u + skew * (v - 0.5), b + gap / 2 + (b1 - b - gap) * v), z = Math.min(z0, c.top(y));
          return [c.wall(my, mz) * 0.55 + c.wall(y, z) * 0.45 + step + yaw * (u - 0.5) * wide - lean * (v - 0.5) * thick - deep, y, z];
        };
        // The front: a flat break with one or two corners knocked off, and now and then split across.
        const ring = [];
        for (const [u, v, k] of [[0, 0, 11], [1, 0, 12], [1, 1, 13], [0, 1, 14]]) {
          const cut = L(k) < o.chip ? 0.12 + 0.3 * L(k + 10) : 0;
          if (!cut) ring.push([u, v, 0]);
          else { const a = [u, v + (v ? -1 : 1) * Math.min(0.6, cut * 1.3), 0], d = [u + (u ? -1 : 1) * cut, v, 0]; ring.push(...(u === v ? [a, d] : [d, a])); pile.poly([point(...a), point(...d), point(u, v, 0.25 + 0.5 * cut)], [1, 0, v ? 0.5 : -0.5], o.tone(L(6), soft) * 0.9, 0, id); }
        }
        const tone = o.tone(L(6), soft), front = ring.map(q => point(...q));
        if (L(7) < o.split && ring.length > 3) { // two planes that meet in an edge
          const m = 1 + Math.floor(L(8) * (ring.length - 3)), bent = q => { const p = point(...q); return p; }, peak = along(point(...ring[0]), point(...ring[m + 1]), 0.5); peak[0] += 0.14 * wide * (L(9) - 0.3);
          for (let k = 0; k < ring.length; k++) pile.poly([bent(ring[k]), bent(ring[(k + 1) % ring.length]), peak], [1, 0, 0], tone * (0.9 + 0.2 * luck(id, 30 + k)), 0, id);
        } else pile.poly(front, [1, 0, 0], tone, 1, id);
        const mid = point(0.5, 0.5);
        ring.forEach((q, k) => { const w = ring[(k + 1) % ring.length], a = point(...q), d = point(...w); pile.poly([a, d, point(w[0], w[1], o.deep), point(q[0], q[1], o.deep)], [0, (a[1] + d[1]) / 2 - mid[1], (a[2] + d[2]) / 2 - mid[2]], tone * 0.85, 0, id); });
        const white = L(15) + o.drift * (noise(my / 3.1, mz / 2.2 + 40) - 0.5) + 0.25 * ease((my - c.y1 + 9) / 9);
        if (white > 1 - o.snow && !soft && mz + thick / 2 < c.top(my) - 0.3) snowOn(pile, point(0.02, 1), point(0.98, 1), o.shelf * (0.5 + L(16)), id);
      }
      s = s1;
    }
    b = b1;
  }
}

// Tall buttresses whose big planes meet in sharp ridges and deep clefts that run down the whole wall, in three tiers, for paint to go on.
function ribs(pile, c) {
  const edges = []; for (let y = c.y0, k = 0; y < c.y1 + 2.5; k++) { edges.push(y); y += k % 2 ? 0.5 + 1.3 * luck(k, 500 + c.i) : 0.9 + 2.3 * luck(k, 501 + c.i); } // a plane in the light is wide, one in the shade narrow
  const tiers = 3, rows = [];
  for (let t = 0; t < tiers; t++) for (const high of [0, 1]) rows.push(edges.map((e, k) => {
    const y = Math.max(c.y0, Math.min(c.y1, e + 0.55 * (luck(k, 510 + t) - 0.5) + 0.35 * (t + high))), f = c.foot(y) - 0.6, g = c.top(y), level = t + high;
    const share = level === 0 ? 0 : level === tiers ? 1 : level / tiers + 0.38 * (luck(Math.floor((k + 1) / 2), 530 + level) - 0.5), z = mix(f, g, share);
    const small = Math.min(1, c.tall(y) / 4), ridge = k % 2 ? 0.7 + 1.5 * luck(k, 520 + t) : -0.5 * luck(k, 521 + t);
    return [c.wall(y, z) + small * (ridge * (level === tiers ? 0.3 : high ? 0.8 : 1) + (tiers - 1 - t) * 0.35 - (high ? 0.3 : 0)), y, z];
  }));
  for (let t = 0; t < tiers; t++) {
    const low = rows[2 * t], high = rows[2 * t + 1];
    for (let k = 0; k + 1 < edges.length; k++) {
      if (c.tall((low[k][1] + low[k + 1][1]) / 2) < 0.35) continue;
      const id = 100 * c.i + 10 * k + t, a = low[k], b = low[k + 1], d = high[k + 1], e = high[k], far = Math.hypot(b[0] - a[0], b[1] - a[1]), ra = k % 2 ? 0 : far, rb = far - ra;
      if (k % 2) { pile.tri([a, b, d], [ra, rb, rb], 0.5, id); pile.tri([a, d, e], [ra, rb, ra], 0.5, id); } else { pile.tri([a, b, e], [ra, rb, ra], 0.5, id); pile.tri([b, d, e], [rb, rb, ra], 0.5, id); }
      pile.poly([e, d, [d[0] - 2.4, d[1], d[2] + 0.3], [e[0] - 2.4, e[1], e[2] + 0.3]], [0, 0, 1], 0.4, 0, id);
      if (t < tiers - 1 && luck(id, 5) < 0.75) snowOn(pile, e, d, 0.6 + 0.6 * luck(id, 6), id);
    }
  }
}

// What the rock's surface does between its edges. `at` is the place on it, in metres: across and up.
const surface = `
  float Luck(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
  float Soft(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f); return mix(mix(Luck(i), Luck(i + vec2(1, 0)), f.x), mix(Luck(i + vec2(0, 1)), Luck(i + vec2(1, 1)), f.x), f.y); }
  float Rough(vec2 p) { return 0.5 * Soft(p) + 0.3 * Soft(p * 2.3 + 7.0) + 0.2 * Soft(p * 5.1 + 3.0); }
  vec2 Turn(vec2 p, float a) { return vec2(p.x * cos(a) + p.y * sin(a), p.y * cos(a) - p.x * sin(a)); }
  // Cracks that run one way, as rock breaks: nearly straight, now and then jumping sideways, and each one ends.
  float Crack(vec2 p, float apart, float wide, float seed) {
    float most = 0.0, jump = 0.22 * apart * (Luck(vec2(floor(p.x / (apart * 1.1)), seed)) - 0.5);
    float y = (p.y + jump + 0.07 * (Rough(p * 2.5) - 0.5)) / apart, row = floor(y);
    float from = abs(fract(y) - 0.25 - 0.5 * Luck(vec2(row, seed + 2.0))) * apart, lasts = smoothstep(0.45, 0.66, Soft(vec2(p.x / (apart * 1.6) + 9.0 * row, seed)));
    return smoothstep(wide * lasts, wide * lasts * 0.35, from) * step(0.01, lasts);
  }
  // One layer of axe cuts, made with the side of a brush: a hard straight start, one straight side, and it drags down until the bristles run dry.
  float Cuts(vec2 p, vec2 size, float much, float seed) {
    float most = 0.0; vec2 q = p / size; float col = floor(q.x);
    for (int k = -1; k <= 1; k++) {
      float c = col + float(k), y = q.y + 7.0 * Luck(vec2(c, seed)), row = floor(y), down = 1.0 - fract(y);
      vec2 l = vec2(Luck(vec2(c * 1.7 + seed, row)), Luck(vec2(c, row * 2.3 + seed + 9.0)));
      if (l.x > much) continue;
      float long_ = 0.55 + 0.45 * l.y, d = (down - 0.04 - 0.10 * (q.x - c)) / long_, side = q.x - c - 0.15 + 0.5 * (l.y - 0.5), broad = (0.75 + 0.5 * l.y) * (1.0 - 0.55 * d);
      float in_ = smoothstep(0.0, 0.05, side) * smoothstep(broad, broad - 0.22 - 0.3 * d, side) * smoothstep(0.0, 0.03, d) * smoothstep(1.0, 0.85, d);
      float bristle = 0.75 * Soft(vec2(side * 22.0 + l.x * 40.0, d * 2.2 + row * 5.0)) + 0.25 * Soft(p * 24.0);
      most = max(most, in_ * smoothstep(d * 1.0 - 0.30, d * 1.0 - 0.02, bristle));
    }
    return most;
  }`;
const paints = { // `tone` comes in as the piece's own, 0 to 1; lit: how much sun and sky it gets; gives what the ink pass reads
  1: `float grain = Rough(at * 5.0 + vPiece), broad = Soft(at * 0.9 + vPiece * 3.0); vec2 bed = Turn(at, dip);
      tone *= 0.80 + 0.45 * (broad - 0.5) + 0.55 * (grain - 0.5);
      tone *= 1.0 - 0.9 * max(Crack(bed + vPiece, 0.75, 0.030, 3.0), max(Crack(Turn(at, dip + 1.25) + vPiece, 1.1, 0.034, 8.0), 0.6 * Crack(Turn(at, dip - 1.0) + vPiece, 0.8, 0.018, 5.0)));
      tone *= 1.0 - 0.8 * smoothstep(0.05, 0.015, vRim + 0.03 * (grain - 0.5));`,
  2: `vec2 bed = Turn(at, dip); bed.y += 0.05 * Soft(bed * vec2(1.3, 0.2));
      float fine = Soft(vec2(bed.x * 0.5, bed.y * 10.0)), finer = Soft(vec2(bed.x * 1.4 + 9.0, bed.y * 27.0));
      tone *= 0.72 + 0.75 * (fine - 0.35) + 0.30 * (finer - 0.5);
      tone *= 1.0 - 0.8 * smoothstep(0.26, 0.16, fine) * smoothstep(0.35, 0.6, Soft(bed * vec2(0.8, 3.0)));
      tone *= 1.0 - 0.85 * Crack(Turn(at, dip + 1.5) + vPiece, 1.3, 0.030, 4.0);`,
};
export function rockMaterial(kind, dip) {
  const m = new THREE.MeshLambertMaterial({ side: THREE.DoubleSide });
  m.onBeforeCompile = s => {
    s.vertexShader = 'attribute float tone, rim, piece; varying float vTone, vRim, vPiece; varying vec3 vAt, vFace;\n' + s.vertexShader.replace('#include <begin_vertex>', '#include <begin_vertex>\n vTone = tone; vRim = rim; vPiece = fract(piece * 0.137) * 50.0; vAt = position; vFace = normal;');
    s.fragmentShader = 'varying float vTone, vRim, vPiece; varying vec3 vAt, vFace;\n' + surface + '\n' + s.fragmentShader.replace('#include <color_fragment>', `
      vec3 f_ = abs(vFace); vec2 at = f_.y > 0.8 ? vAt.xz : f_.z > f_.x ? vAt.xy : vec2(vAt.z + 20.0, vAt.y);
      float tone = vTone; const float dip = ${dip.toFixed(3)};
      if (tone < 0.85) { ${paints[kind] ?? ''} }
      diffuseColor.rgb = vec3(tone);`)
      .replace('#include <opaque_fragment>', kind === 3 ? `
      if (vTone < 0.85) { // the sheet is left bare where the sun falls, and takes more and broader cuts the darker the plane is
        float lit = clamp(dot(outgoingLight, vec3(0.333)) / 0.5, 0.0, 1.0), shade = max(smoothstep(0.10, 0.34, vFace.x), 1.0 - smoothstep(0.20, 0.5, lit)); // one side of every ridge is the dark one
        vec2 drag = Turn(at, 0.10 + 0.10 * sin(vPiece * 9.0));
        float cleft = smoothstep(0.5, 2.6, vRim + 1.1 * (Rough(at * 1.1) - 0.5)); // ink gathers away from the ridge
        float ink = max(max(Cuts(drag, vec2(0.46, 3.4), 0.04 + 0.5 * cleft + 0.75 * shade, 3.0), Cuts(drag + 7.3, vec2(0.27, 2.7), 0.35 * cleft + 0.7 * shade, 23.0)), 0.9 * Cuts(drag + 5.0, vec2(0.20, 1.1), 0.03 + 0.12 * cleft + 0.25 * shade, 11.0));
        shade = max(shade, 0.55 * cleft * smoothstep(0.35, 0.6, Rough(at * 0.8 + 3.0)));
        ink = max(ink, smoothstep(0.085, 0.03, vRim + 0.10 * (Rough(at * 2.0) - 0.5)) * smoothstep(0.25, 0.42, Soft(at * 0.8 + 4.0)));
        outgoingLight = vec3(mix(mix(0.78, 0.27 + 0.16 * Rough(at * vec2(1.6, 0.5) + 2.0), shade), 0.02, ink));
      }
      #include <opaque_fragment>` : '#include <opaque_fragment>');
  };
  m.customProgramCacheKey = () => 'rock' + kind + dip;
  return m;
}

export function rocks(sim, kind, doubles) {
  const pile = new Pile(), dip = kind === 1 ? -0.55 : kind === 2 ? -0.16 : 0;
  for (let i = 0; i < sim.cragCount(); i++) {
    const box = doubles(sim.crag(i), 5).slice(); if (!box[4]) continue;
    const c = cliff(sim, i, box);
    if (kind === 1) beds(pile, c, { dip, thick: [0.5, 2.1], wide: [0.8, 4.2], ledge: 1.1, step: 1.7, turn: 0.55, lean: 0.5, gap: 0.015, skew: 0.9, chip: 0.45, split: 0.35, deep: 3, snow: 0.52, drift: 0.9, shelf: 1.0, tone: l => 0.26 + 0.34 * l });
    if (kind === 2) beds(pile, c, { dip, thick: [0.16, 0.75], wide: [1.2, 5.5], ledge: 1.3, step: 0.9, turn: 0.15, lean: 0.12, gap: 0.008, skew: 0.25, chip: 0.3, split: 0, deep: 3, soft: 0.5, snow: 0.72, drift: 0.8, shelf: 0.7, tone: (l, soft) => soft ? 0.16 : 0.40 + 0.28 * l });
    if (kind === 3) ribs(pile, c);
  }
  return pile.mesh(rockMaterial(kind, dip));
}
