import assert from 'node:assert/strict';
import test from 'node:test';
import {
  createArenaWorld,
  findBestSocketSnapInWorld,
  loadStarterPreset,
  snapAndJoinInWorld,
  spawnPartInWorld,
  stepWorldSubstep
} from './forgeboxSim.ts';

test('1. Ground free-fall and 2-point manifold resting stability', () => {
  const w = createArenaWorld('FlatProvingGround');
  const boxId = spawnPartInWorld(w, 'frame_alu', { x: 0, y: 2.0 }, 0, false);
  for (let i = 0; i < 360; i++) {
    stepWorldSubstep(w, { driveAxis: 0, channelA: false, channelB: false, channelC: false, channelD: false });
  }
  const box = w.bodies.find((b) => b.id === boxId)!;
  assert.ok(Math.abs(box.pos.y - 0.5) < 0.04, `Expected resting y ~ 0.50m, got ${box.pos.y}`);
  assert.ok(Math.hypot(box.vel.x, box.vel.y) < 0.05, 'Expected box to come to rest');
});

test('2. Magnetic drag-and-snap socket alignment and weld creation', () => {
  const w = createArenaWorld('FlatProvingGround');
  const idA = spawnPartInWorld(w, 'beam_steel_long', { x: 0, y: 2.0 }, 0, false);
  const idB = spawnPartInWorld(w, 'beam_steel_long', { x: 2.85, y: 2.1 }, 0, false);
  const match = findBestSocketSnapInWorld(w, idB, 0.65);
  assert.equal(match.valid, true);
  assert.equal(match.targetBodyId, idA);
  const snapped = snapAndJoinInWorld(w, idB, 'Weld');
  assert.equal(snapped, true);
  assert.equal(w.joints.length, 1);
  const bodyA = w.bodies.find((b) => b.id === idA)!;
  const bodyB = w.bodies.find((b) => b.id === idB)!;
  assert.ok(Math.abs(bodyB.pos.x - bodyA.pos.x - 2.7) < 1e-4);
});

test('3. Motorized Rover starter contraption drives forward under driveAxis = +1', () => {
  const w = loadStarterPreset(0);
  const chassis = w.bodies.find((b) => !b.isStatic && b.partId === 'beam_steel_long')!;
  const startX = chassis.pos.x;
  for (let i = 0; i < 240; i++) {
    stepWorldSubstep(w, { driveAxis: 1.0, channelA: false, channelB: false, channelC: false, channelD: false });
  }
  assert.ok(chassis.pos.x > startX + 1.5, `Expected rover to drive forward, delta=${chassis.pos.x - startX}`);
});

test('4. Explosive demolition charge triggers radial blast on Channel D', () => {
  const w = createArenaWorld('FlatProvingGround');
  const bombId = spawnPartInWorld(w, 'explosive_canister', { x: 0, y: 1.0 }, 0, false);
  const crateId = spawnPartInWorld(w, 'frame_alu', { x: 1.5, y: 1.0 }, 0, false);
  stepWorldSubstep(w, { driveAxis: 0, channelA: false, channelB: false, channelC: false, channelD: true });
  const bomb = w.bodies.find((b) => b.id === bombId)!;
  const crate = w.bodies.find((b) => b.id === crateId)!;
  assert.equal(bomb.destroyed, true);
  assert.ok(crate.vel.x > 5.0, `Expected radial blast impulse on crate, got vx=${crate.vel.x}`);
});
