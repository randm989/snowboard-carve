// Draws core/Riders.h: the other people with their shadows, made afresh each frame, and everybody's
// tracks beyond the fine snow, which change only now and then.
import * as THREE from 'three';
import { LifeView } from './life.js';

const way = new THREE.Vector3();

export class RidersView extends LifeView {
  constructor(sim, scene, ink) {
    super(sim, scene, ink); this.version = -1;
    this.tracks = new LifeView(sim, scene, ink);
  }
  // Once the camera is in its place.
  update(dt, camera) {
    const { sim } = this, c = camera.position; camera.getWorldDirection(way);
    sim.ridersDraw(-c.z, c.x, c.y, -way.z, way.x, way.y, dt);
    this.show(sim.ridersVertexCount(), sim.ridersVertices());
    if (this.version === sim.tracksVersion()) return;
    this.version = sim.tracksVersion(); const from = sim.tracksList(); this.tracks.show(sim.tracksCount(), from);
  }
}
