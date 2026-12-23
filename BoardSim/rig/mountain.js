// Draws the open mountain around the rider: ground in squares that get finer close by, forest in
// three rings, a map, and the trails found so far. The mountain itself is core/Mountain.h.
import * as THREE from 'three';

// What the simulation left at an address. Its memory can be replaced while it works, so the address
// is worked out before the memory is looked up.
const floats = (sim, at, count) => new Float32Array(sim.memory.buffer, at, count);
const doubles = (sim, at, count) => new Float64Array(sim.memory.buffer, at, count);
const letters = (sim, at, count) => new TextDecoder().decode(new Uint8Array(sim.memory.buffer, at, count));

const CELLS = 32, LEAF = 16, ROOT = 512, SPLIT = 1.5; // a square splits when the rider is nearer than this many of its sides
const EDGE = 160, LENGTH = 3000, HALF = 1000;
const NEAR = 45, MIDDLE = 220, FAR = 850; // m; the ink fades everything out by 900
const PER_FRAME = 3; // squares built a frame
const KEPT = 260;
const STORE = 'snowboard-trails-found';

// The player's marks in the snow and best rides, kept in this browser. They can outgrow localStorage.
export function vault(mode, use) {
  return new Promise((done, fail) => {
    const open = indexedDB.open('snowboard', 1);
    open.onupgradeneeded = () => open.result.createObjectStore('kept');
    open.onerror = () => fail(open.error);
    open.onsuccess = () => { const ask = use(open.result.transaction('kept', mode).objectStore('kept')); ask.onsuccess = () => { done(ask.result); open.result.close(); }; ask.onerror = () => fail(ask.error); };
  });
}

export class MountainView {
  // conv turns simulation axes into three.js ones. trees: the five tree shapes.
  constructor(sim, bin, scene, snow, trees, ink, farInk, conv) {
    Object.assign(this, { sim, scene, snow, shapes: trees, ink, farInk, conv, on: false, frame: 0, built: 0 });
    const data = Uint8Array.from(atob(bin), c => c.charCodeAt(0)), at = sim.room(data.length);
    new Uint8Array(sim.memory.buffer).set(data, at);
    this.ready = !!sim.mountainLoad(at, data.length);
    this.id = sim.mountainId();
    this.trails = Array.from({ length: this.ready ? sim.trailCount() : 0 }, (_, i) => {
      const [groomed, riders, points, count] = doubles(sim, sim.trail(i), 4);
      return { groomed: !!groomed, riders, name: letters(sim, sim.trailName(i), count),
        points: doubles(sim, sim.trailPoints(i), points * 2).slice() };
    });
    const text = at => { const b = new Uint8Array(sim.memory.buffer); return letters(sim, at, b.indexOf(0, at) - at); };
    this.told = i => text(sim.placeTold(i));
    this.sights = Array.from({ length: this.ready ? sim.placeCount() : 0 }, (_, i) => { const [x, y] = doubles(sim, sim.place(i), 2); return { x, y, name: text(sim.placeName(i)), line: sim.placeTrail(i) >= 0 }; });
    this.places = this.sights.filter(p => !p.line);
    this.found = new Set();
    try { for (const n of JSON.parse(localStorage.getItem(STORE) ?? '[]')) { const i = this.sights.findIndex(p => p.name === n); if (i >= 0) { this.found.add(n); sim.rememberPlace(i); } } } catch { /* storage may be off */ }

    // One set of corners for every square, with a rim that hangs down to hide the seams.
    const side = CELLS + 3, index = [];
    for (let i = 0; i < side - 1; i++) for (let j = 0; j < side - 1; j++) { const a = i * side + j; index.push(a, a + 1, a + side, a + 1, a + side + 1, a + side); }
    this.index = new THREE.BufferAttribute(new Uint16Array(index), 1);

    // Cheap trees: a stack of cones, and one.
    const cones = (list, sides, tone) => {
      const pos = [], idx = [];
      for (const [r, y, h] of list) {
        const o = pos.length / 3; pos.push(0, y + h, 0);
        for (let k = 0; k < sides; k++) pos.push(Math.cos(k / sides * 6.2832) * r, y, Math.sin(k / sides * 6.2832) * r);
        for (let k = 0; k < sides; k++) idx.push(o, o + 1 + (k + 1) % sides, o + 1 + k);
      }
      const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setIndex(idx); g.computeVertexNormals();
      g.setAttribute('color', new THREE.Float32BufferAttribute(new Float32Array(pos.length).fill(tone), 3));
      return g;
    };
    // As tall and wide as the real shapes, on average.
    trees[0].computeBoundingBox(); const b = trees[0].boundingBox, tall = b.max.y, wide = (b.max.x - b.min.x) / 2;
    this.sizes = trees.map(t => { t.computeBoundingBox(); return t.boundingBox.max.y / tall; });
    this.middleShape = cones([0, 1, 2, 3, 4, 5].map(i => [wide * (1 - i * 0.15), tall * (0.1 + i * 0.14), tall * 0.2]), 6, 0.1);
    this.farShape = cones([[wide * 0.85, tall * 0.08, tall * 0.92]], 4, 0.2);
    this.map = null;
    if (this.ready) this.restored = this.restore().catch(() => {}); // storage may be off
  }

  // ---------- the player's own marks ----------
  async restore() {
    const [kept, lines] = await Promise.all(['tracks', 'lines'].map(k => vault('readonly', s => s.get(k))));
    const give = bytes => { const at = this.sim.room(bytes.length); new Uint8Array(this.sim.memory.buffer).set(bytes, at); return at; };
    if (lines) this.sim.linesLoad(give(lines), lines.length);
    if (!kept) return;
    const at = give(kept);
    if (this.sim.tracksLoad(at, kept.length) && this.on) this.show(true);
  }
  // The ride is over: press it into the snow, draw that again and keep it. Says whether any snow changed.
  press() { if (!this.ready) return false; this.keepLines(); return this.redraw(this.sim.tracksPress()); }
  forget() { const count = this.sim.tracksClear(); this.keepLines(); return this.redraw(count); }
  // The lines of the last few rides, which are drawn but never felt.
  keepLines() {
    const size = this.sim.linesSave(); if (!size) return;
    const bytes = new Uint8Array(this.sim.memory.buffer, this.sim.tracksSaved(), size).slice();
    vault('readwrite', s => s.put(bytes, 'lines')).catch(() => {});
  }
  redraw(count) {
    if (!count) return false;
    const spots = doubles(this.sim, this.sim.tracksTouched(), count * 2);
    if (this.on) for (const [k, t] of this.tiles) {
      const { x, y, size } = t.userData;
      for (let i = 0; i < count; i++) if (spots[i * 2] < x + size + 1 && spots[i * 2] + 8 > x - 1 && spots[i * 2 + 1] < y + size + 1 && spots[i * 2 + 1] + 8 > y - 1) {
        t.geometry.dispose(); this.group.remove(t); this.tiles.delete(k); break;
      }
    }
    this.last = null; // builds what is missing at once
    const size = this.sim.tracksSave(), bytes = new Uint8Array(this.sim.memory.buffer, this.sim.tracksSaved(), size).slice();
    vault('readwrite', s => s.put(bytes, 'tracks')).catch(() => {});
    return true;
  }

  // Called when a course has been chosen.
  show(on) {
    if (this.on) this.clear();
    this.on = on && this.ready;
    if (!this.on) { this.togglePanel(false); return; }
    this.group = new THREE.Group(); this.scene.add(this.group);
    this.tiles = new Map(); this.rings = []; this.last = null;
  }
  clear() {
    for (const t of this.tiles.values()) t.geometry.dispose();
    for (const r of this.rings) for (const m of r.meshes) m.dispose();
    this.scene.remove(this.group); this.tiles = null; this.rings = [];
  }

  update(x, y) {
    if (!this.on) return;
    this.frame++;
    // Squares: everything at once after a jump to a new place, a few a frame while riding.
    const jumped = !this.last || Math.hypot(x - this.last.x, y - this.last.y) > 60;
    this.last = { x, y };
    this.built = 0; this.limit = jumped ? 1e9 : PER_FRAME; this.queue = [];
    for (const t of this.tiles.values()) t.visible = false;
    for (let i = -EDGE; i < LENGTH + EDGE; i += ROOT) for (let j = -HALF - EDGE; j < HALF + EDGE; j += ROOT) this.cover(i, j, ROOT, x, y);
    this.queue.sort((a, b) => a.away - b.away);
    for (const q of this.queue.slice(0, PER_FRAME)) this.build(q.x, q.y, q.size);
    if (this.tiles.size > KEPT) for (const [key, t] of this.tiles) if (t.userData.size < ROOT && this.frame - t.userData.used > 240) { t.geometry.dispose(); this.group.remove(t); this.tiles.delete(key); }
    this.plant(x, y, jumped);
  }

  away(tx, ty, size, x, y) { return Math.hypot(Math.max(tx - x, 0, x - tx - size), Math.max(ty - y, 0, y - ty - size)); }

  // Shows a square as itself, or as its four quarters once all of those can be shown.
  cover(tx, ty, size, x, y) {
    const away = this.away(tx, ty, size, x, y);
    if (size > LEAF && away < size * SPLIT) {
      const h = size / 2, parts = [[tx, ty], [tx + h, ty], [tx, ty + h], [tx + h, ty + h]];
      let all = true;
      for (const [a, b] of parts) if (!this.have(a, b, h, x, y)) all = false;
      if (all) { for (const [a, b] of parts) this.cover(a, b, h, x, y); return; }
    }
    const tile = this.tiles.get(key(tx, ty, size)) ?? this.build(tx, ty, size);
    tile.visible = true; tile.userData.used = this.frame;
  }
  have(tx, ty, size, x, y) {
    const t = this.tiles.get(key(tx, ty, size));
    if (t) { t.userData.used = this.frame; return true; }
    if (this.limit > PER_FRAME) { this.build(tx, ty, size); return true; }
    this.queue.push({ x: tx, y: ty, size, away: this.away(tx, ty, size, x, y) });
    return false;
  }

  build(tx, ty, size) {
    const known = this.tiles.get(key(tx, ty, size)); if (known) return known;
    this.built++;
    const step = size / CELLS, side = CELLS + 3; // one spot more all round, for slopes and the rim
    const iced = this.sim.groundIce(tx - step, ty - step, step, side, side), ice = iced ? floats(this.sim, iced, side * side).slice() : new Float32Array(side * side);
    const g = floats(this.sim, this.sim.ground(tx - step, ty - step, step, side, side), side * side * 2);
    const pos = new Float32Array(side * side * 3), nor = new Float32Array(side * side * 3), worn = new Float32Array(side * side), last = side - 1;
    for (let i = 0; i < side; i++) for (let j = 0; j < side; j++) {
      const ci = Math.min(last - 1, Math.max(1, i)), cj = Math.min(last - 1, Math.max(1, j)), rim = ci !== i || cj !== j, k = i * side + j, c = (ci * side + cj) * 2;
      const dx = (g[c + side * 2] - g[c - side * 2]) / (2 * step), dy = (g[c + 2] - g[c - 2]) / (2 * step), l = 1 / Math.hypot(dx, dy, 1);
      pos[k * 3] = ty + (cj - 1) * step; pos[k * 3 + 1] = g[c] - (rim ? 0.15 + step * 0.35 : 0); pos[k * 3 + 2] = -(tx + (ci - 1) * step);
      nor[k * 3] = -dy * l; nor[k * 3 + 1] = l; nor[k * 3 + 2] = dx * l;
      worn[k] = g[c + 1];
    }
    const geo = new THREE.BufferGeometry();
    geo.setAttribute('position', new THREE.BufferAttribute(pos, 3)); geo.setAttribute('normal', new THREE.BufferAttribute(nor, 3));
    geo.setAttribute('worn', new THREE.BufferAttribute(worn, 1)); geo.setAttribute('ice', new THREE.BufferAttribute(ice, 1));
    geo.setIndex(this.index);
    const mesh = new THREE.Mesh(geo, this.snow); mesh.receiveShadow = true; mesh.userData = { x: tx, y: ty, size, used: this.frame };
    this.group.add(mesh); this.tiles.set(key(tx, ty, size), mesh);
    return mesh;
  }

  // Each ring of trees is redone when the rider has moved a fair part of its width.
  plant(x, y, jumped) {
    if (!this.rings.length) this.rings = [
      { from: 0, to: NEAR, every: 6, shapes: this.shapes, shadow: true }, { from: NEAR, to: MIDDLE, every: 6, shapes: [this.middleShape] }, { from: MIDDLE, to: FAR, every: 40, shapes: [this.farShape] },
    ].map(r => ({ ...r, meshes: [], at: null }));
    // The first two share an edge, so they move together.
    let done = false;
    for (const r of this.rings) {
      if (r.at && Math.hypot(x - r.at.x, y - r.at.y) < r.every) continue;
      if (done && !jumped && r.every > 6) continue; // not all in one frame
      done = true;
      r.at = { x, y };
      // The far ring starts from where the middle one will be at its nearest, so no gap opens.
      const n = this.sim.trees(x, y, r.from === MIDDLE ? MIDDLE - 40 : r.from, r.to), list = floats(this.sim, this.sim.treeList(), n * 6);
      const counts = r.shapes.map(() => 0), kindOf = i => r.shapes.length > 1 ? list[i * 6 + 5] : 0;
      for (let i = 0; i < n; i++) counts[kindOf(i)]++;
      r.shapes.forEach((shape, k) => {
        if (!r.meshes[k] || r.meshes[k].instanceMatrix.count < counts[k]) {
          if (r.meshes[k]) { this.group.remove(r.meshes[k]); r.meshes[k].dispose(); }
          const m = r.meshes[k] = new THREE.InstancedMesh(shape, r.shadow ? this.ink : this.farInk, Math.ceil(counts[k] * 1.3) + 16);
          m.frustumCulled = false; m.castShadow = !!r.shadow; this.group.add(m);
        }
        r.meshes[k].count = 0;
      });
      for (let i = 0; i < n; i++) {
        const o = i * 6, m = r.meshes[kindOf(i)], a = m.instanceMatrix.array, at = m.count++ * 16, turn = list[o + 4] * 6.2832;
        const s = list[o + 3] * (r.shapes.length > 1 ? 1 : this.sizes[list[o + 5]]), c = Math.cos(turn) * s, w = Math.sin(turn) * s;
        a[at] = c; a[at + 1] = 0; a[at + 2] = -w; a[at + 3] = 0; a[at + 4] = 0; a[at + 5] = s; a[at + 6] = 0; a[at + 7] = 0;
        a[at + 8] = w; a[at + 9] = 0; a[at + 10] = c; a[at + 11] = 0; a[at + 12] = list[o + 1]; a[at + 13] = list[o + 2]; a[at + 14] = -list[o]; a[at + 15] = 1;
      }
      for (const m of r.meshes) m.instanceMatrix.needsUpdate = true;
    }
  }

  // ---------- trails and the map ----------
  // The name of a trail the first time the rider comes upon it, else null.
  discover(x, y) {
    if (!this.on) return null;
    const i = this.sim.visit(x, y); if (i < 0) return null;
    this.found.add(this.sights[i].name);
    try { localStorage.setItem(STORE, JSON.stringify([...this.found])); } catch { /* found again next time */ }
    if (this.map) this.paint();
    return this.told(i);
  }
  togglePanel(open = !this.map) {
    if (!open || !this.on) { this.map?.remove(); this.map = null; return; }
    this.map = document.createElement('canvas'); this.map.className = 'p'; this.map.id = 'map'; this.map.width = 400; this.map.height = 600;
    this.map.style.cssText = 'right:16px;bottom:16px;width:min(260px,30vw);padding:6px;z-index:2';
    this.map.style.cursor = 'pointer'; this.map.title = 'Click a run or a line you have found to start there. Click anywhere else for the top.';
    this.map.onclick = e => {
      const box = this.map.getBoundingClientRect(), pad = 6, a = (e.clientX - box.left - pad) / (box.width - 2 * pad) * 400, b = (e.clientY - box.top - pad) / (box.height - 2 * pad) * 600;
      let best = null, away = 22;
      this.trails.forEach((t, i) => {
        if (!t.groomed && !this.found.has(t.name)) return;
        for (let k = 0; k < t.points.length; k += 2) { const [u, v] = this.spot(t.points[k], t.points[k + 1]), d = Math.hypot(u - a, v - b) + (t.groomed ? 4 : 0); if (d < away) { away = d; best = [i, k / 2]; } }
      });
      this.onPick?.(best);
    };
    document.body.append(this.map); this.paint();
  }
  spot(x, y) { return [(y + HALF) / 5, x / 5]; } // downhill is down the page
  paint() {
    const c = document.createElement('canvas'), W = c.width = 400, H = c.height = 600, p = c.getContext('2d'), g = floats(this.sim, this.sim.ground(-5, -HALF - 5, 5, H + 2, W + 2), (H + 2) * (W + 2) * 2);
    const image = p.createImageData(W, H), row = (W + 2) * 2;
    for (let i = 0; i < H; i++) for (let j = 0; j < W; j++) {
      const k = (i + 1) * row + (j + 1) * 2, dx = (g[k + row] - g[k - row]) / 10 + 0.18, dy = (g[k + 2] - g[k - 2]) / 10, v = Math.max(0.45, Math.min(1, 0.9 + 0.7 * dx + 0.9 * dy)), o = (i * W + j) * 4;
      image.data[o] = 236 * v; image.data[o + 1] = 226 * v; image.data[o + 2] = 206 * v; image.data[o + 3] = 255;
    }
    p.putImageData(image, 0, 0);
    p.lineJoin = 'round'; p.font = '600 17px system-ui';
    for (const t of this.trails) {
      if (!t.groomed && !this.found.has(t.name)) continue;
      p.beginPath(); for (let i = 0; i < t.points.length; i += 8) p.lineTo(...this.spot(t.points[i], t.points[i + 1]));
      p.strokeStyle = t.groomed ? '#fffaf0' : '#b8452a'; p.lineWidth = t.groomed ? 7 : 2.5; p.stroke();
    }
    // Names go where there is room, the lines' own last. One without room keeps only its dot.
    p.lineWidth = 4; p.strokeStyle = '#efe5d2'; p.fillStyle = '#1b1918';
    const taken = [], write = (name, x, y, font) => {
      p.font = font; const w = p.measureText(name).width;
      for (const [dx, dy] of [[9, 5], [-9 - w, 5], [9, 19], [-9 - w, 19], [9, -9], [-9 - w, -9], [-w / 2, 22], [-w / 2, -12]]) {
        const a = [x + dx, y + dy - 13, x + dx + w, y + dy + 4];
        if (a[0] < 3 || a[2] > c.width - 3 || taken.some(b => a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3])) continue;
        taken.push(a); p.strokeText(name, x + dx, y + dy); p.fillText(name, x + dx, y + dy); return;
      }
    };
    const seen = this.places.filter(t => this.found.has(t.name)).map(t => [t.name, ...this.spot(t.x, t.y)]);
    for (const [, x, y] of seen) { taken.push([x - 6, y - 6, x + 6, y + 6]); p.beginPath(); p.arc(x, y, 5, 0, 7); p.fill(); }
    for (const [name, x, y] of seen) write(name, x, y, 'italic 600 14px system-ui');
    for (const [, x, y] of seen) taken.push([x - 14, y - 9, x + 14, y + 9]); // so that a line's name is not taken for a place's
    for (const t of this.trails) if (!t.groomed && this.found.has(t.name)) {
      const m = (t.points.length >> 2) * 2; write(t.name, ...this.spot(t.points[m], t.points[m + 1]), '600 15px system-ui');
    }
    this.picture = c;
  }
  mark(x, y) {
    if (!this.map) return;
    const p = this.map.getContext('2d'), [a, b] = this.spot(x, y);
    p.drawImage(this.picture, 0, 0); p.beginPath(); p.arc(a, b, 7, 0, 7); p.fillStyle = '#1b1918'; p.fill(); p.lineWidth = 3; p.strokeStyle = '#fff'; p.stroke();
  }
}
const key = (x, y, size) => `${size},${x},${y}`;
