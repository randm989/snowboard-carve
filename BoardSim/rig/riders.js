// Draws core/Riders.h: the other people, made afresh each frame with plain unseen bodies that cast
// their shadows, and everybody's tracks beyond the fine snow, which change only now and then.
import * as THREE from 'three';
import { LifeView } from './life.js';

const way = new THREE.Vector3();

export class RidersView extends LifeView {
  constructor(sim, scene, ink) {
    super(sim, scene, ink); this.version = -1;
    this.tracks = new LifeView(sim, scene, ink);
    this.cast = new LifeView(sim, scene, new THREE.MeshBasicMaterial({ colorWrite: false, depthWrite: false, side: THREE.DoubleSide })); this.cast.mesh.castShadow = true;
  }
  // Once the camera is in its place.
  update(dt, camera) {
    const { sim } = this, c = camera.position; camera.getWorldDirection(way);
    sim.ridersDraw(-c.z, c.x, c.y, -way.z, way.x, way.y, dt);
    this.show(sim.ridersVertexCount(), sim.ridersVertices());
    this.cast.show(sim.ridersCastCount(), sim.ridersCast());
    if (this.version === sim.tracksVersion()) return;
    this.version = sim.tracksVersion(); const from = sim.tracksList(); this.tracks.show(sim.tracksCount(), from);
  }
}
