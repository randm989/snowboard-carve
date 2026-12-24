// Draws core/Life.h: birds, falling snow, a hare and people on the lift, as one list of triangles made
// afresh each frame.
import * as THREE from 'three';

let dyes; // the scarves of core/Scarves.h, three numbers each

export class LifeView {
  constructor(sim, scene, ink) {
    this.sim = sim; this.room = 0; dyes ??= new Float32Array(sim.memory.buffer, sim.scarves(), 24).slice();
    this.mesh = new THREE.Mesh(new THREE.BufferGeometry(), ink); this.mesh.frustumCulled = false; scene.add(this.mesh);
  }
  grow(count) {
    this.room = Math.ceil(count * 1.5); this.mesh.geometry.dispose();
    const g = this.mesh.geometry = new THREE.BufferGeometry();
    for (const name of ['position', 'normal', 'color']) g.setAttribute(name, new THREE.BufferAttribute(new Float32Array(this.room * 3), 3).setUsage(THREE.DynamicDrawUsage));
  }
  update(dt, liftSeconds) {
    this.sim.lifeUpdate(dt, liftSeconds); this.show(this.sim.lifeVertexCount(), this.sim.lifeVertices());
  }
  // n corners from the simulation, seven numbers each.
  show(n, from) {
    const { sim } = this; if (n > this.room) this.grow(n);
    const g = this.mesh.geometry; this.mesh.visible = n > 0; g.setDrawRange(0, n); if (!n) return;
    const v = new Float32Array(sim.memory.buffer, from, n * 7), parts = ['position', 'normal', 'color'].map(k => g.attributes[k]), [p, m, c] = parts.map(a => a.array);
    for (let i = 0, a = 0, b = 0; i < n; i++, a += 7, b += 3) {
      p[b] = v[a + 1]; p[b + 1] = v[a + 2]; p[b + 2] = -v[a]; m[b] = v[a + 4]; m[b + 1] = v[a + 5]; m[b + 2] = -v[a + 3]; 
      const tone = v[a + 6];
      if (tone === -1) { c[b] = 1; c[b + 1] = 0.93; c[b + 2] = 0.5; } // a lamp, as in core/Scarves.h
      else if (tone < 2) c[b] = c[b + 1] = c[b + 2] = tone;
      else { const which = Math.floor(tone / 2) - 1, light = tone - 2 * (which + 1); for (let k = 0; k < 3; k++) c[b + k] = dyes[which * 3 + k] * light; }
    }
    for (const a of parts) { a.clearUpdateRanges(); a.addUpdateRange(0, n * 3); a.needsUpdate = true; }
  }
}
