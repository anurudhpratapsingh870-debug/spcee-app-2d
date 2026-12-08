export type ShapeKind = 'box' | 'circle';
export type MaterialKind = 'Steel' | 'Aluminum' | 'Oak' | 'Rubber' | 'CastIron' | 'Explosive' | 'Concrete';
export type JointKind = 'Weld' | 'Revolute' | 'MotorAxle' | 'HydraulicPiston' | 'SuspensionSpring' | 'DistanceRope';
export type ActuatorKind = 'None' | 'WheelMotor' | 'RocketThruster' | 'Electromagnet' | 'ExplosiveCharge' | 'ProximitySensor';
export type SignalChannelKind = 'None' | 'Drive' | 'A' | 'B' | 'C' | 'D';
export type ArenaKind = 'FlatProvingGround' | 'SuspensionRampCourse' | 'DemolitionPit' | 'ZeroGBay';

export interface Vec2D {
  x: number;
  y: number;
}

export interface PartCatalogItem {
  id: string;
  name: string;
  category: 'Chassis' | 'Wheels' | 'Actuators' | 'Special';
  shape: ShapeKind;
  material: MaterialKind;
  widthM: number;
  heightM: number;
  radiusM: number;
  densityKgM2: number;
  friction: number;
  restitution: number;
  colorHex: string;
  actuator: ActuatorKind;
  defaultChannel: SignalChannelKind;
  defaultPower: number;
  sockets: Vec2D[];
}

export interface SimBody {
  id: number;
  partId: string;
  shape: ShapeKind;
  material: MaterialKind;
  colorHex: string;
  isStatic: boolean;
  destroyed: boolean;
  pos: Vec2D;
  vel: Vec2D;
  angleRad: number;
  angularVelRadS: number;
  widthM: number;
  heightM: number;
  radiusM: number;
  massKg: number;
  invMass: number;
  inertia: number;
  invInertia: number;
  friction: number;
  restitution: number;
  actuator: ActuatorKind;
  channel: SignalChannelKind;
  actuatorPower: number;
  actuatorActive: boolean;
  sensorTriggered: boolean;
  sockets: Vec2D[];
}

export interface SimJoint {
  id: number;
  type: JointKind;
  bodyIdA: number;
  bodyIdB: number;
  localAnchorA: Vec2D;
  localAnchorB: Vec2D;
  refAngleRad: number;
  restLengthM: number;
  channel: SignalChannelKind;
  motorSpeedRadS: number;
  maxMotorTorqueNm: number;
  pistonStrokeM: number;
  pistonForceN: number;
  springK: number;
  springDamp: number;
  breakThresholdNs: number;
  stressRatio: number;
  broken: boolean;
}

export interface SimSpark {
  pos: Vec2D;
  vel: Vec2D;
  colorHex: string;
  ttlS: number;
}

export interface SimControls {
  driveAxis: number; // -1..+1
  channelA: boolean;
  channelB: boolean;
  channelC: boolean;
  channelD: boolean;
}

export interface SnapMatch {
  valid: boolean;
  targetBodyId: number;
  targetSocket: Vec2D;
  draggedSocket: Vec2D;
  worldTargetPt: Vec2D;
  worldDelta: Vec2D;
}

export interface ForgeboxWorldState {
  arena: ArenaKind;
  gravity: Vec2D;
  simTimeS: number;
  bodies: SimBody[];
  joints: SimJoint[];
  sparks: SimSpark[];
  brokenJointsCount: number;
  nextBodyId: number;
  nextJointId: number;
}

export const PART_CATALOG: PartCatalogItem[] = [
  {
    id: 'beam_steel_long',
    name: '3.0m Steel I-Beam',
    category: 'Chassis',
    shape: 'box',
    material: 'Steel',
    widthM: 3.0,
    heightM: 0.36,
    radiusM: 0,
    densityKgM2: 220,
    friction: 0.52,
    restitution: 0.15,
    colorHex: '#94A3B8',
    actuator: 'None',
    defaultChannel: 'None',
    defaultPower: 0,
    sockets: [
      { x: -1.35, y: 0 },
      { x: -0.68, y: 0 },
      { x: 0, y: 0 },
      { x: 0.68, y: 0 },
      { x: 1.35, y: 0 }
    ]
  },
  {
    id: 'beam_steel_short',
    name: '1.6m Steel Strut',
    category: 'Chassis',
    shape: 'box',
    material: 'Steel',
    widthM: 1.6,
    heightM: 0.32,
    radiusM: 0,
    densityKgM2: 220,
    friction: 0.52,
    restitution: 0.15,
    colorHex: '#94A3B8',
    actuator: 'None',
    defaultChannel: 'None',
    defaultPower: 0,
    sockets: [
      { x: -0.68, y: 0 },
      { x: 0, y: 0 },
      { x: 0.68, y: 0 }
    ]
  },
  {
    id: 'frame_alu',
    name: '1.0m Aluminum Box',
    category: 'Chassis',
    shape: 'box',
    material: 'Aluminum',
    widthM: 1.0,
    heightM: 1.0,
    radiusM: 0,
    densityKgM2: 95,
    friction: 0.45,
    restitution: 0.2,
    colorHex: '#CBD5E1',
    actuator: 'None',
    defaultChannel: 'None',
    defaultPower: 0,
    sockets: [
      { x: 0, y: 0 },
      { x: -0.4, y: 0 },
      { x: 0.4, y: 0 },
      { x: 0, y: -0.4 },
      { x: 0, y: 0.4 }
    ]
  },
  {
    id: 'plank_oak',
    name: '2.2m Oak Plank',
    category: 'Chassis',
    shape: 'box',
    material: 'Oak',
    widthM: 2.2,
    heightM: 0.28,
    radiusM: 0,
    densityKgM2: 68,
    friction: 0.6,
    restitution: 0.22,
    colorHex: '#A16207',
    actuator: 'None',
    defaultChannel: 'None',
    defaultPower: 0,
    sockets: [
      { x: -0.95, y: 0 },
      { x: 0, y: 0 },
      { x: 0.95, y: 0 }
    ]
  },
  {
    id: 'wheel_drive',
    name: 'Drive Tire 0.50m',
    category: 'Wheels',
    shape: 'circle',
    material: 'Rubber',
    widthM: 1.0,
    heightM: 1.0,
    radiusM: 0.5,
    densityKgM2: 130,
    friction: 1.35,
    restitution: 0.45,
    colorHex: '#334155',
    actuator: 'WheelMotor',
    defaultChannel: 'Drive',
    defaultPower: 3200,
    sockets: [{ x: 0, y: 0 }]
  },
  {
    id: 'wheel_heavy',
    name: 'Crawler Tire 0.68m',
    category: 'Wheels',
    shape: 'circle',
    material: 'Rubber',
    widthM: 1.36,
    heightM: 1.36,
    radiusM: 0.68,
    densityKgM2: 130,
    friction: 1.4,
    restitution: 0.4,
    colorHex: '#1E293B',
    actuator: 'WheelMotor',
    defaultChannel: 'Drive',
    defaultPower: 4800,
    sockets: [{ x: 0, y: 0 }]
  },
  {
    id: 'thruster_rocket',
    name: 'Solid Rocket Pod',
    category: 'Actuators',
    shape: 'box',
    material: 'Steel',
    widthM: 0.72,
    heightM: 0.36,
    radiusM: 0,
    densityKgM2: 120,
    friction: 0.5,
    restitution: 0.15,
    colorHex: '#F59E0B',
    actuator: 'RocketThruster',
    defaultChannel: 'A',
    defaultPower: 4500,
    sockets: [
      { x: 0, y: 0 },
      { x: 0, y: -0.15 },
      { x: 0, y: 0.15 }
    ]
  },
  {
    id: 'magnet_lifter',
    name: 'Electromagnet Head',
    category: 'Actuators',
    shape: 'box',
    material: 'CastIron',
    widthM: 0.8,
    heightM: 0.42,
    radiusM: 0,
    densityKgM2: 270,
    friction: 0.58,
    restitution: 0.1,
    colorHex: '#38BDF8',
    actuator: 'Electromagnet',
    defaultChannel: 'B',
    defaultPower: 5200,
    sockets: [
      { x: 0, y: 0 },
      { x: 0, y: 0.18 }
    ]
  },
  {
    id: 'sensor_proximity',
    name: 'Optical Laser Sensor',
    category: 'Special',
    shape: 'box',
    material: 'Aluminum',
    widthM: 0.45,
    heightM: 0.26,
    radiusM: 0,
    densityKgM2: 95,
    friction: 0.45,
    restitution: 0.2,
    colorHex: '#06B6D4',
    actuator: 'ProximitySensor',
    defaultChannel: 'C',
    defaultPower: 4.5,
    sockets: [{ x: 0, y: 0 }]
  },
  {
    id: 'explosive_canister',
    name: 'Demolition Charge',
    category: 'Special',
    shape: 'box',
    material: 'Explosive',
    widthM: 0.6,
    heightM: 0.6,
    radiusM: 0,
    densityKgM2: 140,
    friction: 0.5,
    restitution: 0.12,
    colorHex: '#EF4444',
    actuator: 'ExplosiveCharge',
    defaultChannel: 'D',
    defaultPower: 8500,
    sockets: [
      { x: 0, y: 0 },
      { x: 0, y: -0.25 }
    ]
  },
  {
    id: 'ballast_iron',
    name: 'Cast-Iron Counterweight',
    category: 'Special',
    shape: 'box',
    material: 'CastIron',
    widthM: 0.9,
    heightM: 0.64,
    radiusM: 0,
    densityKgM2: 420,
    friction: 0.58,
    restitution: 0.08,
    colorHex: '#475569',
    actuator: 'None',
    defaultChannel: 'None',
    defaultPower: 0,
    sockets: [
      { x: 0, y: 0 },
      { x: 0, y: 0.25 }
    ]
  },
  {
    id: 'boulder_payload',
    name: 'Granite Test Boulder',
    category: 'Special',
    shape: 'circle',
    material: 'CastIron',
    widthM: 0.88,
    heightM: 0.88,
    radiusM: 0.44,
    densityKgM2: 300,
    friction: 0.6,
    restitution: 0.15,
    colorHex: '#64748B',
    actuator: 'None',
    defaultChannel: 'None',
    defaultPower: 0,
    sockets: [{ x: 0, y: 0 }]
  }
];

export function rotateVec(v: Vec2D, angleRad: number): Vec2D {
  const c = Math.cos(angleRad);
  const s = Math.sin(angleRad);
  return { x: v.x * c - v.y * s, y: v.x * s + v.y * c };
}

export function localToWorld(b: SimBody, local: Vec2D): Vec2D {
  const r = rotateVec(local, b.angleRad);
  return { x: b.pos.x + r.x, y: b.pos.y + r.y };
}

export function worldToLocal(b: SimBody, world: Vec2D): Vec2D {
  return rotateVec({ x: world.x - b.pos.x, y: world.y - b.pos.y }, -b.angleRad);
}

export function normalizeAngleRad(a: number): number {
  let res = (a + Math.PI) % (2 * Math.PI);
  if (res < 0) res += 2 * Math.PI;
  return res - Math.PI;
}

export function createArenaWorld(arena: ArenaKind): ForgeboxWorldState {
  const world: ForgeboxWorldState = {
    arena,
    gravity: arena === 'ZeroGBay' ? { x: 0, y: 0 } : { x: 0, y: -9.81 },
    simTimeS: 0,
    bodies: [],
    joints: [],
    sparks: [],
    brokenJointsCount: 0,
    nextBodyId: 1,
    nextJointId: 1
  };

  const addSlab = (pos: Vec2D, widthM: number, heightM: number, angleRad = 0) => {
    world.bodies.push({
      id: world.nextBodyId++,
      partId: 'arena_slab',
      shape: 'box',
      material: 'Concrete',
      colorHex: '#1E293B',
      isStatic: true,
      destroyed: false,
      pos,
      vel: { x: 0, y: 0 },
      angleRad,
      angularVelRadS: 0,
      widthM,
      heightM,
      radiusM: 0,
      massKg: 0,
      invMass: 0,
      inertia: 0,
      invInertia: 0,
      friction: 0.85,
      restitution: 0.1,
      actuator: 'None',
      channel: 'None',
      actuatorPower: 0,
      actuatorActive: false,
      sensorTriggered: false,
      sockets: [
        { x: 0, y: heightM * 0.5 },
        { x: -widthM * 0.35, y: heightM * 0.5 },
        { x: widthM * 0.35, y: heightM * 0.5 }
      ]
    });
  };

  addSlab({ x: 0, y: -0.5 }, 70, 1.0, 0);
  addSlab({ x: -32, y: 8 }, 1.2, 18, 0);
  addSlab({ x: 32, y: 8 }, 1.2, 18, 0);

  if (arena === 'SuspensionRampCourse') {
    addSlab({ x: 5.2, y: 0.75 }, 5.6, 0.45, 0.26);
    addSlab({ x: 10.4, y: 1.42 }, 5.8, 0.55, 0);
    addSlab({ x: -3.5, y: 0.08 }, 0.65, 0.2, 0);
    addSlab({ x: -1.4, y: 0.08 }, 0.65, 0.2, 0);
  } else if (arena === 'DemolitionPit') {
    for (let row = 0; row < 3; row++) {
      spawnPartInWorld(world, 'frame_alu', { x: 6.5, y: 0.52 + row * 1.02 }, 0, false);
      spawnPartInWorld(world, 'frame_alu', { x: 7.8, y: 0.52 + row * 1.02 }, 0, false);
    }
    spawnPartInWorld(world, 'plank_oak', { x: 7.15, y: 3.75 }, 0, false);
  }

  return world;
}

export function spawnPartInWorld(
  world: ForgeboxWorldState,
  partId: string,
  pos: Vec2D,
  angleRad = 0,
  isStatic = false
): number {
  const def = PART_CATALOG.find((p) => p.id === partId) ?? PART_CATALOG[0];
  const area = def.shape === 'circle' ? Math.PI * def.radiusM * def.radiusM : def.widthM * def.heightM;
  const massKg = Math.max(5, area * def.densityKgM2);
  const inertia =
    def.shape === 'circle'
      ? 0.5 * massKg * def.radiusM * def.radiusM
      : (massKg * (def.widthM * def.widthM + def.heightM * def.heightM)) / 12;

  const id = world.nextBodyId++;
  world.bodies.push({
    id,
    partId: def.id,
    shape: def.shape,
    material: def.material,
    colorHex: def.colorHex,
    isStatic,
    destroyed: false,
    pos: { ...pos },
    vel: { x: 0, y: 0 },
    angleRad: normalizeAngleRad(angleRad),
    angularVelRadS: 0,
    widthM: def.widthM,
    heightM: def.heightM,
    radiusM: def.radiusM,
    massKg,
    invMass: isStatic ? 0 : 1 / massKg,
    inertia,
    invInertia: isStatic ? 0 : 1 / Math.max(0.5, inertia),
    friction: def.friction,
    restitution: def.restitution,
    actuator: def.actuator,
    channel: def.defaultChannel,
    actuatorPower: def.defaultPower,
    actuatorActive: false,
    sensorTriggered: false,
    sockets: def.sockets.map((s) => ({ ...s }))
  });
  return id;
}

export function createJointInWorld(
  world: ForgeboxWorldState,
  type: JointKind,
  bodyIdA: number,
  bodyIdB: number,
  localAnchorA: Vec2D,
  localAnchorB: Vec2D,
  channel: SignalChannelKind = 'None',
  breakThresholdNs = 16000
): number {
  const a = world.bodies.find((b) => b.id === bodyIdA);
  const b = world.bodies.find((body) => body.id === bodyIdB);
  if (!a || !b || a.id === b.id) return -1;

  const pA = localToWorld(a, localAnchorA);
  const pB = localToWorld(b, localAnchorB);
  const restLengthM = Math.max(0.15, Math.hypot(pB.x - pA.x, pB.y - pA.y));

  const id = world.nextJointId++;
  world.joints.push({
    id,
    type,
    bodyIdA,
    bodyIdB,
    localAnchorA: { ...localAnchorA },
    localAnchorB: { ...localAnchorB },
    refAngleRad: normalizeAngleRad(b.angleRad - a.angleRad),
    restLengthM,
    channel:
      channel !== 'None'
        ? channel
        : type === 'MotorAxle'
          ? 'Drive'
          : type === 'HydraulicPiston'
            ? 'B'
            : 'None',
    motorSpeedRadS: 14.0,
    maxMotorTorqueNm: b.actuator === 'WheelMotor' ? b.actuatorPower : 3200,
    pistonStrokeM: 1.25,
    pistonForceN: 16000,
    springK: 22000,
    springDamp: 1400,
    breakThresholdNs,
    stressRatio: 0,
    broken: false
  });
  return id;
}

export function findBestSocketSnapInWorld(
  world: ForgeboxWorldState,
  draggedBodyId: number,
  snapRadiusM = 0.65
): SnapMatch {
  const empty: SnapMatch = {
    valid: false,
    targetBodyId: -1,
    targetSocket: { x: 0, y: 0 },
    draggedSocket: { x: 0, y: 0 },
    worldTargetPt: { x: 0, y: 0 },
    worldDelta: { x: 0, y: 0 }
  };
  const dragged = world.bodies.find((b) => b.id === draggedBodyId);
  if (!dragged || dragged.sockets.length === 0) return empty;

  let bestDist = snapRadiusM;
  let best = empty;

  for (const dSock of dragged.sockets) {
    const dWorld = localToWorld(dragged, dSock);
    for (const other of world.bodies) {
      if (other.id === draggedBodyId || other.destroyed) continue;
      for (const oSock of other.sockets) {
        const oWorld = localToWorld(other, oSock);
        const dist = Math.hypot(oWorld.x - dWorld.x, oWorld.y - dWorld.y);
        if (dist < bestDist) {
          bestDist = dist;
          best = {
            valid: true,
            targetBodyId: other.id,
            targetSocket: oSock,
            draggedSocket: dSock,
            worldTargetPt: oWorld,
            worldDelta: { x: oWorld.x - dWorld.x, y: oWorld.y - dWorld.y }
          };
        }
      }
    }
  }
  return best;
}

export function snapAndJoinInWorld(
  world: ForgeboxWorldState,
  draggedBodyId: number,
  preferredJoint: JointKind = 'Weld'
): boolean {
  const snap = findBestSocketSnapInWorld(world, draggedBodyId, 0.65);
  if (!snap.valid) return false;
  const dragged = world.bodies.find((b) => b.id === draggedBodyId);
  if (!dragged) return false;

  dragged.pos.x += snap.worldDelta.x;
  dragged.pos.y += snap.worldDelta.y;

  const actualType: JointKind =
    dragged.actuator === 'WheelMotor' && preferredJoint === 'Weld' ? 'MotorAxle' : preferredJoint;
  createJointInWorld(
    world,
    actualType,
    snap.targetBodyId,
    draggedBodyId,
    snap.targetSocket,
    snap.draggedSocket,
    dragged.channel,
    14000
  );
  return true;
}

export function loadStarterPreset(presetIndex: number): ForgeboxWorldState {
  if (presetIndex === 0) {
    const w = createArenaWorld('SuspensionRampCourse');
    const chassis = spawnPartInWorld(w, 'beam_steel_long', { x: -6.5, y: 1.15 }, 0);
    const cab = spawnPartInWorld(w, 'frame_alu', { x: -6.8, y: 1.8 }, 0);
    const booster = spawnPartInWorld(w, 'thruster_rocket', { x: -7.95, y: 1.5 }, 0);
    const wRear = spawnPartInWorld(w, 'wheel_drive', { x: -7.75, y: 0.65 }, 0);
    const wFront = spawnPartInWorld(w, 'wheel_drive', { x: -5.25, y: 0.65 }, 0);

    createJointInWorld(w, 'Weld', chassis, cab, { x: -0.3, y: 0.18 }, { x: 0, y: -0.45 });
    createJointInWorld(w, 'Weld', chassis, booster, { x: -1.35, y: 0.18 }, { x: 0, y: -0.15 });
    createJointInWorld(w, 'MotorAxle', chassis, wRear, { x: -1.25, y: -0.5 }, { x: 0, y: 0 }, 'Drive');
    createJointInWorld(w, 'MotorAxle', chassis, wFront, { x: 1.25, y: -0.5 }, { x: 0, y: 0 }, 'Drive');
    return w;
  }
  if (presetIndex === 1) {
    const w = createArenaWorld('DemolitionPit');
    const base = spawnPartInWorld(w, 'beam_steel_long', { x: -5.5, y: 0.35 }, 0);
    const mast = spawnPartInWorld(w, 'frame_alu', { x: -5.5, y: 1.15 }, 0);
    const arm = spawnPartInWorld(w, 'beam_steel_long', { x: -5.5, y: 1.95 }, -0.12);
    spawnPartInWorld(w, 'boulder_payload', { x: -6.7, y: 2.38 }, 0);

    createJointInWorld(w, 'Weld', base, mast, { x: 0, y: 0.18 }, { x: 0, y: -0.48 });
    createJointInWorld(w, 'Revolute', mast, arm, { x: 0, y: 0.45 }, { x: 0, y: 0 });
    createJointInWorld(w, 'HydraulicPiston', base, arm, { x: 1.25, y: 0.18 }, { x: 1.25, y: 0 }, 'A');
    return w;
  }
  if (presetIndex === 2) {
    const w = createArenaWorld('FlatProvingGround');
    const chassis = spawnPartInWorld(w, 'beam_steel_long', { x: -3.0, y: 1.15 }, 0);
    const wL = spawnPartInWorld(w, 'wheel_heavy', { x: -4.35, y: 0.78 }, 0);
    const wR = spawnPartInWorld(w, 'wheel_heavy', { x: -1.65, y: 0.78 }, 0);
    const boom = spawnPartInWorld(w, 'beam_steel_long', { x: -1.8, y: 2.35 }, 0.42);
    const mag = spawnPartInWorld(w, 'magnet_lifter', { x: -0.45, y: 2.05 }, 0);
    spawnPartInWorld(w, 'ballast_iron', { x: -0.2, y: 0.5 }, 0);

    createJointInWorld(w, 'MotorAxle', chassis, wL, { x: -1.35, y: -0.37 }, { x: 0, y: 0 }, 'Drive');
    createJointInWorld(w, 'MotorAxle', chassis, wR, { x: 1.35, y: -0.37 }, { x: 0, y: 0 }, 'Drive');
    createJointInWorld(w, 'Revolute', chassis, boom, { x: -0.8, y: 0.18 }, { x: -1.35, y: 0 });
    createJointInWorld(w, 'HydraulicPiston', chassis, boom, { x: 0.8, y: 0.18 }, { x: 0.2, y: 0 }, 'A');
    createJointInWorld(w, 'DistanceRope', boom, mag, { x: 1.35, y: 0 }, { x: 0, y: 0.18 }, 'None');
    return w;
  }
  const w = createArenaWorld('DemolitionPit');
  const sled = spawnPartInWorld(w, 'beam_steel_long', { x: -7.5, y: 0.95 }, 0);
  const wL = spawnPartInWorld(w, 'wheel_drive', { x: -8.75, y: 0.6 }, 0);
  const wR = spawnPartInWorld(w, 'wheel_drive', { x: -6.25, y: 0.6 }, 0);
  const thr1 = spawnPartInWorld(w, 'thruster_rocket', { x: -8.85, y: 1.35 }, 0);
  const thr2 = spawnPartInWorld(w, 'thruster_rocket', { x: -8.85, y: 1.8 }, 0);
  const bomb = spawnPartInWorld(w, 'explosive_canister', { x: -6.15, y: 1.4 }, 0);

  createJointInWorld(w, 'MotorAxle', sled, wL, { x: -1.25, y: -0.35 }, { x: 0, y: 0 }, 'Drive');
  createJointInWorld(w, 'MotorAxle', sled, wR, { x: 1.25, y: -0.35 }, { x: 0, y: 0 }, 'Drive');
  createJointInWorld(w, 'Weld', sled, thr1, { x: -1.35, y: 0.18 }, { x: 0, y: -0.18 });
  createJointInWorld(w, 'Weld', thr1, thr2, { x: 0, y: 0.18 }, { x: 0, y: -0.18 });
  createJointInWorld(w, 'Weld', sled, bomb, { x: 1.35, y: 0.18 }, { x: 0, y: -0.3 });
  return w;
}

function evalChannel(ch: SignalChannelKind, controls: SimControls, sensorHigh: boolean): number {
  switch (ch) {
    case 'Drive':
      return controls.driveAxis;
    case 'A':
      return controls.channelA ? 1 : 0;
    case 'B':
      return controls.channelB ? 1 : 0;
    case 'C':
      return controls.channelC || sensorHigh ? 1 : 0;
    case 'D':
      return controls.channelD ? 1 : 0;
    default:
      return 0;
  }
}

export function stepWorldSubstep(world: ForgeboxWorldState, controls: SimControls, dt = 1 / 120): void {
  if (dt <= 0) return;
  world.simTimeS += dt;

  // 1. Sparks
  world.sparks = world.sparks.filter((sp) => {
    sp.ttlS -= dt;
    sp.vel.y += world.gravity.y * 0.35 * dt;
    sp.pos.x += sp.vel.x * dt;
    sp.pos.y += sp.vel.y * dt;
    return sp.ttlS > 0;
  });

  // 2. Optical Proximity Sensors
  let anySensorHigh = false;
  for (const s of world.bodies) {
    s.sensorTriggered = false;
    if (s.destroyed || s.actuator !== 'ProximitySensor') continue;
    const dir = { x: Math.cos(s.angleRad), y: Math.sin(s.angleRad) };
    const maxR = Math.max(1, s.actuatorPower);
    for (const other of world.bodies) {
      if (other.id === s.id || other.destroyed || other.partId === 'arena_slab') continue;
      const rx = other.pos.x - s.pos.x;
      const ry = other.pos.y - s.pos.y;
      const along = rx * dir.x + ry * dir.y;
      const perp = Math.abs(rx * dir.y - ry * dir.x);
      if (along > 0.2 && along <= maxR && perp < 0.85) {
        s.sensorTriggered = true;
        anySensorHigh = true;
        break;
      }
    }
  }

  // 3. External Forces & Actuators
  const pendingBombs: number[] = [];
  for (const b of world.bodies) {
    if (b.destroyed) continue;
    const sig = evalChannel(b.channel, controls, anySensorHigh);
    b.actuatorActive = Math.abs(sig) > 0.05;

    let fx = b.isStatic ? 0 : world.gravity.x * b.massKg;
    let fy = b.isStatic ? 0 : world.gravity.y * b.massKg;

    if (b.actuator === 'RocketThruster' && b.actuatorActive && !b.isStatic) {
      fx += Math.cos(b.angleRad) * b.actuatorPower * Math.abs(sig);
      fy += Math.sin(b.angleRad) * b.actuatorPower * Math.abs(sig);
    } else if (b.actuator === 'Electromagnet' && b.actuatorActive) {
      for (const other of world.bodies) {
        if (other.id === b.id || other.isStatic || other.destroyed) continue;
        if (other.material !== 'Steel' && other.material !== 'CastIron') continue;
        const dx = b.pos.x - other.pos.x;
        const dy = b.pos.y - other.pos.y;
        const dSq = dx * dx + dy * dy;
        if (dSq > 0.04 && dSq < 16.0) {
          const dist = Math.sqrt(dSq);
          const pull = b.actuatorPower / Math.max(0.35, dSq);
          const px = (dx / dist) * pull;
          const py = (dy / dist) * pull;
          other.vel.x += px * other.invMass * dt;
          other.vel.y += py * other.invMass * dt;
          if (!b.isStatic) {
            fx -= px;
            fy -= py;
          }
        }
      }
    } else if (b.actuator === 'ExplosiveCharge' && b.actuatorActive) {
      pendingBombs.push(b.id);
    }

    if (!b.isStatic) {
      b.vel.x = (b.vel.x + fx * b.invMass * dt) * Math.max(0, 1 - 0.08 * dt);
      b.vel.y = (b.vel.y + fy * b.invMass * dt) * Math.max(0, 1 - 0.08 * dt);
      b.angularVelRadS *= Math.max(0, 1 - 0.14 * dt);
    }
  }

  for (const bombId of pendingBombs) {
    const bomb = world.bodies.find((b) => b.id === bombId);
    if (!bomb || bomb.destroyed) continue;
    bomb.destroyed = true;
    for (let i = 0; i < 20; i++) {
      const ang = (i / 20) * Math.PI * 2;
      const spd = 4.5 + (i % 3) * 2.2;
      world.sparks.push({
        pos: { ...bomb.pos },
        vel: { x: Math.cos(ang) * spd, y: Math.sin(ang) * spd },
        colorHex: '#F59E0B',
        ttlS: 0.6
      });
    }
    for (const other of world.bodies) {
      if (other.id === bombId || other.isStatic || other.destroyed) continue;
      const dx = other.pos.x - bomb.pos.x;
      const dy = other.pos.y - bomb.pos.y;
      const r = Math.hypot(dx, dy);
      if (r < 6.5) {
        const falloff = 1 - r / 6.5;
        const imp = bomb.actuatorPower * falloff * falloff;
        const ux = r > 1e-4 ? dx / r : 0;
        const uy = r > 1e-4 ? dy / r : 1;
        other.vel.x += ux * imp * other.invMass;
        other.vel.y += uy * imp * other.invMass;
      }
    }
    for (const j of world.joints) {
      if (!j.broken && (j.bodyIdA === bombId || j.bodyIdB === bombId)) {
        j.broken = true;
        world.brokenJointsCount++;
      }
    }
  }

  const applyImp = (a: SimBody, b: SimBody, rA: Vec2D, rB: Vec2D, ix: number, iy: number) => {
    if (!a.isStatic) {
      a.vel.x -= ix * a.invMass;
      a.vel.y -= iy * a.invMass;
      a.angularVelRadS -= (rA.x * iy - rA.y * ix) * a.invInertia;
    }
    if (!b.isStatic) {
      b.vel.x += ix * b.invMass;
      b.vel.y += iy * b.invMass;
      b.angularVelRadS += (rB.x * iy - rB.y * ix) * b.invInertia;
    }
  };

  const effMass = (a: SimBody, b: SimBody, rA: Vec2D, rB: Vec2D, dx: number, dy: number) => {
    const rnA = rA.x * dy - rA.y * dx;
    const rnB = rB.x * dy - rB.y * dx;
    const k = a.invMass + b.invMass + a.invInertia * rnA * rnA + b.invInertia * rnB * rnB;
    return k > 1e-10 ? 1 / k : 0;
  };

  // 4. Springs & Hydraulic Pistons
  for (const j of world.joints) {
    if (j.broken) continue;
    const a = world.bodies.find((b) => b.id === j.bodyIdA);
    const b = world.bodies.find((body) => body.id === j.bodyIdB);
    if (!a || !b || a.destroyed || b.destroyed) {
      j.broken = true;
      continue;
    }
    if (j.type === 'SuspensionSpring' || j.type === 'HydraulicPiston') {
      const rA = rotateVec(j.localAnchorA, a.angleRad);
      const rB = rotateVec(j.localAnchorB, b.angleRad);
      const dx = b.pos.x + rB.x - (a.pos.x + rA.x);
      const dy = b.pos.y + rB.y - (a.pos.y + rA.y);
      const len = Math.hypot(dx, dy);
      const ux = len > 1e-6 ? dx / len : 0;
      const uy = len > 1e-6 ? dy / len : 1;

      let targetLen = j.restLengthM;
      let kStiff = j.springK;
      let kDamp = j.springDamp;
      if (j.type === 'HydraulicPiston') {
        const sig = evalChannel(j.channel, controls, anySensorHigh);
        targetLen = j.restLengthM + Math.max(-1, Math.min(1, sig)) * j.pistonStrokeM;
        kStiff = 48000;
        kDamp = 3600;
      }

      const vAx = a.vel.x - a.angularVelRadS * rA.y;
      const vAy = a.vel.y + a.angularVelRadS * rA.x;
      const vBx = b.vel.x - b.angularVelRadS * rB.y;
      const vBy = b.vel.y + b.angularVelRadS * rB.x;
      const relVel = (vBx - vAx) * ux + (vBy - vAy) * uy;

      let fMag = -kStiff * (len - targetLen) - kDamp * relVel;
      if (j.type === 'HydraulicPiston') {
        fMag = Math.max(-j.pistonForceN, Math.min(j.pistonForceN, fMag));
      }
      applyImp(a, b, rA, rB, ux * fMag * dt, uy * fMag * dt);
      j.stressRatio = Math.min(1.5, Math.abs(fMag * dt) / j.breakThresholdNs);
    } else {
      j.stressRatio = 0;
    }
  }

  // 5. Contacts
  interface ContactItem {
    a: SimBody;
    b: SimBody;
    pt: Vec2D;
    nx: number;
    ny: number;
    bias: number;
    friction: number;
    jnAcc: number;
    jtAcc: number;
  }
  const contacts: ContactItem[] = [];

  for (let i = 0; i < world.bodies.length; i++) {
    const a = world.bodies[i];
    if (a.destroyed) continue;
    for (let k = i + 1; k < world.bodies.length; k++) {
      const b = world.bodies[k];
      if (b.destroyed || (a.isStatic && b.isStatic)) continue;
      const welded = world.joints.some(
        (j) =>
          !j.broken &&
          ((j.bodyIdA === a.id && j.bodyIdB === b.id) || (j.bodyIdA === b.id && j.bodyIdB === a.id)) &&
          (j.type === 'Weld' || j.type === 'Revolute' || j.type === 'MotorAxle')
      );
      if (welded) continue;

      const friction = Math.sqrt(a.friction * b.friction);

      const addBoxCircle = (box: SimBody, circle: SimBody, flip: boolean) => {
        const localC = rotateVec({ x: circle.pos.x - box.pos.x, y: circle.pos.y - box.pos.y }, -box.angleRad);
        const hx = 0.5 * box.widthM;
        const hy = 0.5 * box.heightM;
        const cx = Math.max(-hx, Math.min(hx, localC.x));
        const cy = Math.max(-hy, Math.min(hy, localC.y));
        const dx = localC.x - cx;
        const dy = localC.y - cy;
        const dSq = dx * dx + dy * dy;
        if (dSq >= circle.radiusM * circle.radiusM) return;
        const d = Math.sqrt(dSq);
        const lnx = d > 1e-8 ? dx / d : 0;
        const lny = d > 1e-8 ? dy / d : 1;
        const pen = circle.radiusM - d;
        const wn = rotateVec({ x: lnx, y: lny }, box.angleRad);
        const nx = flip ? -wn.x : wn.x;
        const ny = flip ? -wn.y : wn.y;
        const pt = { x: circle.pos.x - wn.x * circle.radiusM, y: circle.pos.y - wn.y * circle.radiusM };
        contacts.push({
          a,
          b,
          pt,
          nx,
          ny,
          bias: (0.2 / dt) * Math.max(0, pen - 0.002),
          friction,
          jnAcc: 0,
          jtAcc: 0
        });
      };

      if (a.shape === 'circle' && b.shape === 'circle') {
        const dx = b.pos.x - a.pos.x;
        const dy = b.pos.y - a.pos.y;
        const rSum = a.radiusM + b.radiusM;
        const dSq = dx * dx + dy * dy;
        if (dSq < rSum * rSum) {
          const d = Math.sqrt(dSq);
          const nx = d > 1e-8 ? dx / d : 0;
          const ny = d > 1e-8 ? dy / d : 1;
          const pen = rSum - d;
          contacts.push({
            a,
            b,
            pt: { x: a.pos.x + nx * a.radiusM, y: a.pos.y + ny * a.radiusM },
            nx,
            ny,
            bias: (0.2 / dt) * Math.max(0, pen - 0.002),
            friction,
            jnAcc: 0,
            jtAcc: 0
          });
        }
      } else if (a.shape === 'box' && b.shape === 'circle') {
        addBoxCircle(a, b, false);
      } else if (a.shape === 'circle' && b.shape === 'box') {
        addBoxCircle(b, a, true);
      } else {
        // 4-axis SAT box-box with 2-point face manifold
        const ax = { x: Math.cos(a.angleRad), y: Math.sin(a.angleRad) };
        const ay = { x: -ax.y, y: ax.x };
        const bx = { x: Math.cos(b.angleRad), y: Math.sin(b.angleRad) };
        const by = { x: -bx.y, y: bx.x };
        const ahx = 0.5 * a.widthM,
          ahy = 0.5 * a.heightM;
        const bhx = 0.5 * b.widthM,
          bhy = 0.5 * b.heightM;
        const d = { x: b.pos.x - a.pos.x, y: b.pos.y - a.pos.y };
        const axes = [ax, ay, bx, by];
        let minOverlap = 1e18;
        let bestAxis = { x: 0, y: 1 };
        let separated = false;
        for (const axis of axes) {
          const pA = ahx * Math.abs(axis.x * ax.x + axis.y * ax.y) + ahy * Math.abs(axis.x * ay.x + axis.y * ay.y);
          const pB = bhx * Math.abs(axis.x * bx.x + axis.y * bx.y) + bhy * Math.abs(axis.x * by.x + axis.y * by.y);
          const dist = Math.abs(d.x * axis.x + d.y * axis.y);
          const overlap = pA + pB - dist;
          if (overlap <= 0) {
            separated = true;
            break;
          }
          if (overlap < minOverlap) {
            minOverlap = overlap;
            const sign = d.x * axis.x + d.y * axis.y >= 0 ? 1 : -1;
            bestAxis = { x: axis.x * sign, y: axis.y * sign };
          }
        }
        if (!separated) {
          const bCorners = [
            { x: b.pos.x - bx.x * bhx - by.x * bhy, y: b.pos.y - bx.y * bhx - by.y * bhy },
            { x: b.pos.x + bx.x * bhx - by.x * bhy, y: b.pos.y + bx.y * bhx - by.y * bhy },
            { x: b.pos.x + bx.x * bhx + by.x * bhy, y: b.pos.y + bx.y * bhx + by.y * bhy },
            { x: b.pos.x - bx.x * bhx + by.x * bhy, y: b.pos.y - bx.y * bhx + by.y * bhy }
          ];
          const pts: Vec2D[] = [];
          for (const c of bCorners) {
            const loc = rotateVec({ x: c.x - a.pos.x, y: c.y - a.pos.y }, -a.angleRad);
            if (Math.abs(loc.x) <= ahx + 0.02 && Math.abs(loc.y) <= ahy + 0.02) {
              pts.push(c);
            }
          }
          if (pts.length === 0) pts.push(bCorners[0]);
          for (const pt of pts.slice(0, 2)) {
            contacts.push({
              a,
              b,
              pt,
              nx: bestAxis.x,
              ny: bestAxis.y,
              bias: (0.2 / dt) * Math.max(0, minOverlap - 0.002),
              friction,
              jnAcc: 0,
              jtAcc: 0
            });
          }
        }
      }
    }
  }

  // 6. Iterative Solver
  const iters = 8;
  for (let iter = 0; iter < iters; iter++) {
    for (const c of contacts) {
      const rA = { x: c.pt.x - c.a.pos.x, y: c.pt.y - c.a.pos.y };
      const rB = { x: c.pt.x - c.b.pos.x, y: c.pt.y - c.b.pos.y };
      const vRelX = c.b.vel.x - c.b.angularVelRadS * rB.y - (c.a.vel.x - c.a.angularVelRadS * rA.y);
      const vRelY = c.b.vel.y + c.b.angularVelRadS * rB.x - (c.a.vel.y + c.a.angularVelRadS * rA.x);
      const vn = vRelX * c.nx + vRelY * c.ny;
      const mN = effMass(c.a, c.b, rA, rB, c.nx, c.ny);
      let dJn = mN * (c.bias - vn);
      const newJn = Math.max(0, c.jnAcc + dJn);
      dJn = newJn - c.jnAcc;
      c.jnAcc = newJn;
      applyImp(c.a, c.b, rA, rB, c.nx * dJn, c.ny * dJn);

      const tx = -c.ny;
      const ty = c.nx;
      const vRelX2 = c.b.vel.x - c.b.angularVelRadS * rB.y - (c.a.vel.x - c.a.angularVelRadS * rA.y);
      const vRelY2 = c.b.vel.y + c.b.angularVelRadS * rB.x - (c.a.vel.y + c.a.angularVelRadS * rA.x);
      const vt = vRelX2 * tx + vRelY2 * ty;
      const mT = effMass(c.a, c.b, rA, rB, tx, ty);
      let dJt = -vt * mT;
      const maxJt = c.friction * c.jnAcc;
      const newJt = Math.max(-maxJt, Math.min(maxJt, c.jtAcc + dJt));
      dJt = newJt - c.jtAcc;
      c.jtAcc = newJt;
      applyImp(c.a, c.b, rA, rB, tx * dJt, ty * dJt);
    }

    for (const j of world.joints) {
      if (j.broken) continue;
      const a = world.bodies.find((b) => b.id === j.bodyIdA);
      const b = world.bodies.find((body) => body.id === j.bodyIdB);
      if (!a || !b) continue;

      const rA = rotateVec(j.localAnchorA, a.angleRad);
      const rB = rotateVec(j.localAnchorB, b.angleRad);
      const pAx = a.pos.x + rA.x;
      const pAy = a.pos.y + rA.y;
      const pBx = b.pos.x + rB.x;
      const pBy = b.pos.y + rB.y;

      if (j.type === 'DistanceRope') {
        const dx = pBx - pAx;
        const dy = pBy - pAy;
        const len = Math.hypot(dx, dy);
        if (len > j.restLengthM && len > 1e-6) {
          const ux = dx / len;
          const uy = dy / len;
          const vRelX = b.vel.x - b.angularVelRadS * rB.y - (a.vel.x - a.angularVelRadS * rA.y);
          const vRelY = b.vel.y + b.angularVelRadS * rB.x - (a.vel.y + a.angularVelRadS * rA.x);
          const bias = (0.28 / dt) * (len - j.restLengthM);
          const mDir = effMass(a, b, rA, rB, ux, uy);
          const imp = (-(vRelX * ux + vRelY * uy) - bias) * mDir;
          applyImp(a, b, rA, rB, ux * imp, uy * imp);
        }
        continue;
      }

      if (j.type === 'Weld' || j.type === 'Revolute' || j.type === 'MotorAxle') {
        const errX = pBx - pAx;
        const errY = pBy - pAy;
        const vRelX = b.vel.x - b.angularVelRadS * rB.y - (a.vel.x - a.angularVelRadS * rA.y);
        const mx = effMass(a, b, rA, rB, 1, 0);
        const ix = -(vRelX + (0.32 / dt) * errX) * mx;
        applyImp(a, b, rA, rB, ix, 0);

        const vRelY = b.vel.y + b.angularVelRadS * rB.x - (a.vel.y + a.angularVelRadS * rA.x);
        const my = effMass(a, b, rA, rB, 0, 1);
        const iy = -(vRelY + (0.32 / dt) * errY) * my;
        applyImp(a, b, rA, rB, 0, iy);

        j.stressRatio = Math.min(1.5, j.stressRatio + Math.hypot(ix, iy) / j.breakThresholdNs);

        const invRot = a.invInertia + b.invInertia;
        if (invRot > 1e-10) {
          if (j.type === 'Weld') {
            const angErr = normalizeAngleRad(b.angleRad - a.angleRad - j.refAngleRad);
            const wErr = b.angularVelRadS - a.angularVelRadS + (0.35 / dt) * angErr;
            const rotImp = -wErr / invRot;
            if (!a.isStatic) a.angularVelRadS -= rotImp * a.invInertia;
            if (!b.isStatic) b.angularVelRadS += rotImp * b.invInertia;
          } else if (j.type === 'MotorAxle') {
            const sig = evalChannel(j.channel, controls, anySensorHigh);
            if (Math.abs(sig) > 0.02) {
              const targetW = -sig * j.motorSpeedRadS;
              const wErr = b.angularVelRadS - a.angularVelRadS - targetW;
              const maxImp = (j.maxMotorTorqueNm * dt) / iters;
              const rotImp = Math.max(-maxImp, Math.min(maxImp, -wErr / invRot));
              if (!a.isStatic) a.angularVelRadS -= rotImp * a.invInertia;
              if (!b.isStatic) b.angularVelRadS += rotImp * b.invInertia;
            }
          }
        }
      }
    }
  }

  // 7. Integrate positions
  for (const b of world.bodies) {
    if (b.isStatic || b.destroyed) continue;
    b.pos.x += b.vel.x * dt;
    b.pos.y += b.vel.y * dt;
    b.angleRad = normalizeAngleRad(b.angleRad + b.angularVelRadS * dt);
  }
}
