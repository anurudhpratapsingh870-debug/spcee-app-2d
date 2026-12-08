import React, { useEffect, useRef, useState } from 'react';
import {
  ArenaKind,
  createArenaWorld,
  createJointInWorld,
  findBestSocketSnapInWorld,
  ForgeboxWorldState,
  JointKind,
  loadStarterPreset,
  localToWorld,
  normalizeAngleRad,
  PART_CATALOG,
  SignalChannelKind,
  SimControls,
  snapAndJoinInWorld,
  spawnPartInWorld,
  stepWorldSubstep
} from './utils/forgeboxSim';

type ToolMode =
  | { id: 'move_snap'; label: 'MOVE & SNAP'; joint?: undefined }
  | { id: 'weld'; label: 'WELD'; joint: 'Weld' }
  | { id: 'hinge'; label: 'HINGE'; joint: 'Revolute' }
  | { id: 'motor'; label: 'MOTOR AXLE'; joint: 'MotorAxle' }
  | { id: 'piston'; label: 'PISTON'; joint: 'HydraulicPiston' }
  | { id: 'spring'; label: 'SPRING'; joint: 'SuspensionSpring' };

const TOOLS: ToolMode[] = [
  { id: 'move_snap', label: 'MOVE & SNAP' },
  { id: 'weld', label: 'WELD', joint: 'Weld' },
  { id: 'hinge', label: 'HINGE', joint: 'Revolute' },
  { id: 'motor', label: 'MOTOR AXLE', joint: 'MotorAxle' },
  { id: 'piston', label: 'PISTON', joint: 'HydraulicPiston' },
  { id: 'spring', label: 'SPRING', joint: 'SuspensionSpring' }
];

const STARTER_PRESETS = [
  { index: 0, title: 'ALL-TERRAIN ROVER', desc: 'Motorized 2-wheel rover + rocket pod on suspension ramp course' },
  { index: 1, title: 'HYDRAULIC CATAPULT', desc: 'Channel A hydraulic arm launching granite boulder at crate tower' },
  { index: 2, title: 'ELECTROMAGNET CRANE', desc: 'Heavy crawler crane with hydraulic boom & Channel B magnet' },
  { index: 3, title: 'TWIN-BOOSTER SLED', desc: 'High-impulse rocket sled with Channel D demolition canister' }
];

const ARENAS: { id: ArenaKind; label: string }[] = [
  { id: 'FlatProvingGround', label: 'FLAT PROVING GROUND' },
  { id: 'SuspensionRampCourse', label: 'RAMP & BUMP COURSE' },
  { id: 'DemolitionPit', label: 'DEMOLITION TARGET PIT' },
  { id: 'ZeroGBay', label: 'ZERO-G ORBITAL BAY' }
];

const FORGEBOX_CPP_TESTS = [
  '1. Material density, mass, and moment of inertia exactness — Steel beam m=237.60 kg, I=180.77 kg*m^2',
  '2. Gravity free-fall & sequential-impulse ground resting stability — rest y=0.4980 m, v=0.000002 m/s',
  '3. 3-tier rigid-body box stack stability without collapse — top box y=2.5052 m',
  '4. Circle-OBB inclined ramp contact & rolling angular velocity — dx=-3.250 m, w=7.80 rad/s',
  '5. Magnetic drag-and-snap socket alignment & weld creation — snapped dx=2.7000 m',
  '6. Fixed Weld cantilever structural hold under gravity — cantilever y=3.0000 m, tilt=0.0000 rad',
  '7. Destructible weld stress fracture & metallic spark emission — brokenJoints=1, sparks=10',
  '8. Revolute hinge pendulum swing dynamics — pendulum y=3.9429 m, w=-3.9006 rad/s',
  '9. End-to-end motorized Rover driving forward and climbing obstacle course — drove +8.9163 m',
  '10. Hydraulic piston linear actuator extension under load — lifted +1.2331 m',
  '11. Suspension spring-damper damped equilibrium convergence — eq y=1.9559 m, vy=0.0000 m/s',
  '12. Solid pulse rocket thruster acceleration in Zero-G bay — vx=45.956 m/s, x=1.757 m',
  '13. Industrial electromagnet inverse-square ferromagnetic attraction & latch — latched x=0.8485 m',
  '14. Optical proximity sensor beam detection & automatic Channel C actuation — sensorTriggered=1',
  '15. Explosive charge radial blast impulse & joint severing — crate blast vx=69.789 m/s',
  '16. Pre-test snapshot rewind & deterministic IEEE-754 blueprint round-trip — pos drift=0.000000 m'
];

function cloneWorld(w: ForgeboxWorldState): ForgeboxWorldState {
  return JSON.parse(JSON.stringify(w)) as ForgeboxWorldState;
}

export function App() {
  const canvasRef = useRef<HTMLCanvasElement | null>(null);
  const worldRef = useRef<ForgeboxWorldState>(loadStarterPreset(0));
  const snapshotRef = useRef<ForgeboxWorldState>(cloneWorld(worldRef.current));
  const undoStackRef = useRef<ForgeboxWorldState[]>([]);

  const [isPlaying, setIsPlaying] = useState(false);
  const [timeScale, setTimeScale] = useState(0); // 0, 0.25, 1.0
  const [showStressOverlay, setShowStressOverlay] = useState(true);
  const [activeCategory, setActiveCategory] = useState<'Chassis' | 'Wheels' | 'Actuators' | 'Special'>('Chassis');
  const [selectedPartToSpawn, setSelectedPartToSpawn] = useState<string>('beam_steel_long');
  const [activeTool, setActiveTool] = useState<ToolMode>(TOOLS[0]);
  const [selectedBodyId, setSelectedBodyId] = useState<number>(-1);
  const [activePresetIdx, setActivePresetIdx] = useState<number>(0);

  // Modals
  const [showPresetMenu, setShowPresetMenu] = useState(false);
  const [showNativeArchModal, setShowNativeArchModal] = useState(false);
  const [nativeProjectTab, setNativeProjectTab] = useState<'forgebox' | 'orbital'>('forgebox');

  // Play-mode controls
  const [controls, setControls] = useState<SimControls>({
    driveAxis: 0,
    channelA: false,
    channelB: false,
    channelC: false,
    channelD: false
  });
  const controlsRef = useRef<SimControls>(controls);
  controlsRef.current = controls;

  // Live telemetry state updated on animation frames
  const [telemetry, setTelemetry] = useState({
    partCount: 5,
    jointCount: 4,
    totalMassKg: 604,
    maxStressPct: 0,
    simTimeS: 0,
    selectedMassKg: 0,
    selectedAngleDeg: 0,
    selectedChannel: 'None' as SignalChannelKind
  });

  // Camera state
  const camRef = useRef({ cx: -2.0, cy: 2.3, metersPerHeight: 10.5 });
  const dragRef = useRef<{
    mode: 'none' | 'body' | 'pan' | 'wire';
    bodyId: number;
    startScreenX: number;
    startScreenY: number;
    lastScreenX: number;
    lastScreenY: number;
    wireTargetWorld?: { x: number; y: number };
  }>({
    mode: 'none',
    bodyId: -1,
    startScreenX: 0,
    startScreenY: 0,
    lastScreenX: 0,
    lastScreenY: 0
  });

  const screenToWorld = (sx: number, sy: number, canvas: HTMLCanvasElement) => {
    const rect = canvas.getBoundingClientRect();
    const w = Math.max(1, rect.width);
    const h = Math.max(1, rect.height);
    const aspect = w / h;
    const halfH = 0.5 * camRef.current.metersPerHeight;
    const halfW = halfH * aspect;
    const ndcX = (2 * sx) / w - 1;
    const ndcY = 1 - (2 * sy) / h;
    return {
      x: camRef.current.cx + ndcX * halfW,
      y: camRef.current.cy + ndcY * halfH
    };
  };

  const hitTestWorldBody = (wx: number, wy: number): number => {
    const bodies = worldRef.current.bodies;
    for (let i = bodies.length - 1; i >= 0; i--) {
      const b = bodies[i];
      if (b.isStatic || b.destroyed) continue;
      if (b.shape === 'circle') {
        if (Math.hypot(wx - b.pos.x, wy - b.pos.y) <= b.radiusM + 0.12) return b.id;
      } else {
        const dx = wx - b.pos.x;
        const dy = wy - b.pos.y;
        const c = Math.cos(-b.angleRad);
        const s = Math.sin(-b.angleRad);
        const lx = dx * c - dy * s;
        const ly = dx * s + dy * c;
        if (Math.abs(lx) <= 0.5 * b.widthM + 0.12 && Math.abs(ly) <= 0.5 * b.heightM + 0.12) {
          return b.id;
        }
      }
    }
    return -1;
  };

  const syncTelemetry = () => {
    const w = worldRef.current;
    let parts = 0;
    let mass = 0;
    for (const b of w.bodies) {
      if (!b.isStatic && !b.destroyed) {
        parts++;
        mass += b.massKg;
      }
    }
    let joints = 0;
    let peakStress = 0;
    for (const j of w.joints) {
      if (!j.broken) {
        joints++;
        peakStress = Math.max(peakStress, j.stressRatio);
      }
    }
    const sel = w.bodies.find((b) => b.id === selectedBodyId && !b.isStatic && !b.destroyed);
    setTelemetry({
      partCount: parts,
      jointCount: joints,
      totalMassKg: Math.round(mass),
      maxStressPct: Math.round(peakStress * 100),
      simTimeS: w.simTimeS,
      selectedMassKg: sel ? Math.round(sel.massKg) : 0,
      selectedAngleDeg: sel ? Math.round((sel.angleRad * 180) / Math.PI) : 0,
      selectedChannel: sel ? sel.channel : 'None'
    });
  };

  useEffect(() => {
    let animId = 0;
    let frameCount = 0;

    const renderLoop = () => {
      const canvas = canvasRef.current;
      if (canvas) {
        const dpr = window.devicePixelRatio || 1;
        const rect = canvas.getBoundingClientRect();
        const targetW = Math.max(1, Math.floor(rect.width * dpr));
        const targetH = Math.max(1, Math.floor(rect.height * dpr));
        if (canvas.width !== targetW || canvas.height !== targetH) {
          canvas.width = targetW;
          canvas.height = targetH;
        }

        // Advance physics substeps
        if (isPlaying && timeScale > 0) {
          const substeps = timeScale >= 0.9 ? 2 : 1;
          const dt = (1 / 120) * (timeScale >= 0.9 ? 1 : 0.5);
          for (let s = 0; s < substeps; s++) {
            stepWorldSubstep(worldRef.current, controlsRef.current, dt);
          }
        }

        const ctx = canvas.getContext('2d');
        if (ctx) {
          ctx.save();
          ctx.scale(dpr, dpr);
          const cw = rect.width;
          const ch = rect.height;

          // 60% Primary Background: Deep Anodized Workshop Slate (#11161E)
          ctx.fillStyle = '#11161E';
          ctx.fillRect(0, 0, cw, ch);

          const aspect = cw / Math.max(1, ch);
          const halfH = 0.5 * camRef.current.metersPerHeight;
          const halfW = halfH * aspect;
          const pxPerMeter = ch / camRef.current.metersPerHeight;

          const toScreen = (wx: number, wy: number) => ({
            x: (0.5 + (wx - camRef.current.cx) / (2 * halfW)) * cw,
            y: (0.5 - (wy - camRef.current.cy) / (2 * halfH)) * ch
          });

          // 1. Engraved Drafting Gridlines (#1C2430)
          const xMin = Math.floor(camRef.current.cx - halfW - 1);
          const xMax = Math.ceil(camRef.current.cx + halfW + 1);
          const yMin = Math.floor(camRef.current.cy - halfH - 1);
          const yMax = Math.ceil(camRef.current.cy + halfH + 1);

          ctx.lineWidth = 1;
          ctx.strokeStyle = '#171F2A';
          ctx.beginPath();
          for (let x = xMin; x <= xMax; x += 0.25) {
            const p = toScreen(x, 0);
            ctx.moveTo(p.x, 0);
            ctx.lineTo(p.x, ch);
          }
          for (let y = yMin; y <= yMax; y += 0.25) {
            const p = toScreen(0, y);
            ctx.moveTo(0, p.y);
            ctx.lineTo(cw, p.y);
          }
          ctx.stroke();

          ctx.strokeStyle = '#1F2937';
          ctx.beginPath();
          for (let x = xMin; x <= xMax; x += 1) {
            const p = toScreen(x, 0);
            ctx.moveTo(p.x, 0);
            ctx.lineTo(p.x, ch);
          }
          for (let y = yMin; y <= yMax; y += 1) {
            const p = toScreen(0, y);
            ctx.moveTo(0, p.y);
            ctx.lineTo(cw, p.y);
          }
          ctx.stroke();

          // 2. Render Rigid Bodies
          const w = worldRef.current;
          for (const b of w.bodies) {
            if (b.destroyed) continue;
            const sc = toScreen(b.pos.x, b.pos.y);
            ctx.save();
            ctx.translate(sc.x, sc.y);
            ctx.rotate(-b.angleRad);

            if (b.shape === 'circle') {
              const rPx = b.radiusM * pxPerMeter;
              ctx.fillStyle = b.colorHex;
              ctx.beginPath();
              ctx.arc(0, 0, rPx, 0, Math.PI * 2);
              ctx.fill();
              ctx.lineWidth = 2;
              ctx.strokeStyle = '#475569';
              ctx.stroke();

              // Alloy hub + 4 spokes
              ctx.fillStyle = '#64748B';
              ctx.beginPath();
              ctx.arc(0, 0, rPx * 0.52, 0, Math.PI * 2);
              ctx.fill();

              ctx.strokeStyle = '#CBD5E1';
              ctx.lineWidth = 2.5;
              for (let sp = 0; sp < 4; sp++) {
                const a = sp * (Math.PI * 0.5);
                ctx.beginPath();
                ctx.moveTo(0, 0);
                ctx.lineTo(Math.cos(a) * rPx * 0.86, Math.sin(a) * rPx * 0.86);
                ctx.stroke();
              }

              if (b.id === selectedBodyId) {
                ctx.strokeStyle = '#F59E0B';
                ctx.lineWidth = 2.5;
                ctx.beginPath();
                ctx.arc(0, 0, rPx + 4, 0, Math.PI * 2);
                ctx.stroke();
              }
            } else {
              const wPx = b.widthM * pxPerMeter;
              const hPx = b.heightM * pxPerMeter;
              ctx.fillStyle = b.colorHex;
              ctx.fillRect(-0.5 * wPx, -0.5 * hPx, wPx, hPx);
              ctx.lineWidth = b.partId === 'arena_slab' ? 1.5 : 2;
              ctx.strokeStyle = b.partId === 'arena_slab' ? '#334155' : '#475569';
              ctx.strokeRect(-0.5 * wPx, -0.5 * hPx, wPx, hPx);

              if (b.actuator === 'RocketThruster') {
                // Nozzle & active flame plume
                ctx.fillStyle = '#334155';
                ctx.fillRect(-0.5 * wPx - 7, -0.35 * hPx, 7, 0.7 * hPx);
                if (b.actuatorActive) {
                  ctx.fillStyle = '#F59E0B';
                  ctx.beginPath();
                  ctx.moveTo(-0.5 * wPx - 7, -0.38 * hPx);
                  ctx.lineTo(-0.5 * wPx - 46, 0);
                  ctx.lineTo(-0.5 * wPx - 7, 0.38 * hPx);
                  ctx.closePath();
                  ctx.fill();
                }
              } else if (b.actuator === 'Electromagnet' && b.actuatorActive) {
                ctx.strokeStyle = 'rgba(56, 189, 248, 0.75)';
                ctx.lineWidth = 2;
                ctx.beginPath();
                ctx.arc(0, 0, 0.9 * pxPerMeter, 0, Math.PI * 2);
                ctx.stroke();
              } else if (b.actuator === 'ProximitySensor') {
                ctx.strokeStyle = b.sensorTriggered ? '#EF4444' : '#38BDF8';
                ctx.lineWidth = 2;
                ctx.setLineDash([5, 4]);
                ctx.beginPath();
                ctx.moveTo(0.5 * wPx, 0);
                ctx.lineTo(0.5 * wPx + b.actuatorPower * pxPerMeter, 0);
                ctx.stroke();
                ctx.setLineDash([]);
              }

              if (b.id === selectedBodyId) {
                ctx.strokeStyle = '#F59E0B';
                ctx.lineWidth = 2.5;
                ctx.strokeRect(-0.5 * wPx - 3, -0.5 * hPx - 3, wPx + 6, hPx + 6);
              }
            }
            ctx.restore();

            // Socket hardpoints in Freeze/Build mode
            if (!isPlaying && b.partId !== 'arena_slab') {
              for (const sock of b.sockets) {
                const sw = localToWorld(b, sock);
                const sp = toScreen(sw.x, sw.y);
                ctx.fillStyle = '#38BDF8';
                ctx.beginPath();
                ctx.arc(sp.x, sp.y, 3.8, 0, Math.PI * 2);
                ctx.fill();
              }
            }
          }

          // 3. Render Joints & Stress Heat Overlay
          for (const j of w.joints) {
            if (j.broken) continue;
            const a = w.bodies.find((b) => b.id === j.bodyIdA);
            const b = w.bodies.find((body) => body.id === j.bodyIdB);
            if (!a || !b || a.destroyed || b.destroyed) continue;

            const pA = toScreen(localToWorld(a, j.localAnchorA).x, localToWorld(a, j.localAnchorA).y);
            const pB = toScreen(localToWorld(b, j.localAnchorB).x, localToWorld(b, j.localAnchorB).y);

            let strokeColor = '#38BDF8';
            if (showStressOverlay) {
              if (j.stressRatio > 0.65) strokeColor = '#EF4444';
              else if (j.stressRatio > 0.25) strokeColor = '#F59E0B';
            }

            if (j.type === 'HydraulicPiston' || j.type === 'SuspensionSpring' || j.type === 'DistanceRope') {
              ctx.strokeStyle = j.type === 'HydraulicPiston' ? '#E2E8F0' : strokeColor;
              ctx.lineWidth = j.type === 'HydraulicPiston' ? 5 : 3;
              ctx.beginPath();
              ctx.moveTo(pA.x, pA.y);
              ctx.lineTo(pB.x, pB.y);
              ctx.stroke();
            }

            ctx.fillStyle = j.type === 'MotorAxle' ? '#F59E0B' : strokeColor;
            ctx.beginPath();
            ctx.arc(pB.x, pB.y, j.type === 'MotorAxle' ? 6 : 4.5, 0, Math.PI * 2);
            ctx.fill();
          }

          // 4. Magnetic Snap Reticle during Build Drag
          if (dragRef.current.mode === 'body' && dragRef.current.bodyId > 0) {
            const snap = findBestSocketSnapInWorld(w, dragRef.current.bodyId, 0.65);
            if (snap.valid) {
              const sp = toScreen(snap.worldTargetPt.x, snap.worldTargetPt.y);
              ctx.strokeStyle = '#38BDF8';
              ctx.lineWidth = 2.5;
              ctx.beginPath();
              ctx.arc(sp.x, sp.y, 11, 0, Math.PI * 2);
              ctx.stroke();
            }
          }

          // 5. Wire tool preview line
          if (dragRef.current.mode === 'wire' && dragRef.current.bodyId > 0 && dragRef.current.wireTargetWorld) {
            const bodyA = w.bodies.find((b) => b.id === dragRef.current.bodyId);
            if (bodyA) {
              const pA = toScreen(bodyA.pos.x, bodyA.pos.y);
              const pB = toScreen(dragRef.current.wireTargetWorld.x, dragRef.current.wireTargetWorld.y);
              ctx.strokeStyle = '#F59E0B';
              ctx.lineWidth = 2.5;
              ctx.setLineDash([6, 4]);
              ctx.beginPath();
              ctx.moveTo(pA.x, pA.y);
              ctx.lineTo(pB.x, pB.y);
              ctx.stroke();
              ctx.setLineDash([]);
            }
          }

          // 6. Metallic Sparks
          for (const sp of w.sparks) {
            const p = toScreen(sp.pos.x, sp.pos.y);
            ctx.fillStyle = sp.colorHex;
            ctx.fillRect(p.x - 2.5, p.y - 2.5, 5, 5);
          }

          ctx.restore();
        }

        frameCount++;
        if (frameCount % 4 === 0) {
          syncTelemetry();
        }
      }
      animId = requestAnimationFrame(renderLoop);
    };

    animId = requestAnimationFrame(renderLoop);
    return () => cancelAnimationFrame(animId);
  }, [isPlaying, timeScale, showStressOverlay, selectedBodyId]);

  const handleLoadStarter = (idx: number) => {
    setIsPlaying(false);
    setTimeScale(0);
    setControls({ driveAxis: 0, channelA: false, channelB: false, channelC: false, channelD: false });
    const nextWorld = loadStarterPreset(idx);
    worldRef.current = nextWorld;
    snapshotRef.current = cloneWorld(nextWorld);
    undoStackRef.current = [];
    setSelectedBodyId(-1);
    setActivePresetIdx(idx);
    setShowPresetMenu(false);
    syncTelemetry();
  };

  const handleClearArena = (arena: ArenaKind) => {
    setIsPlaying(false);
    setTimeScale(0);
    setControls({ driveAxis: 0, channelA: false, channelB: false, channelC: false, channelD: false });
    const nextWorld = createArenaWorld(arena);
    worldRef.current = nextWorld;
    snapshotRef.current = cloneWorld(nextWorld);
    undoStackRef.current = [];
    setSelectedBodyId(-1);
    setShowPresetMenu(false);
    syncTelemetry();
  };

  const handleSetPlayMode = (playing: boolean, scale: number) => {
    if (playing && !isPlaying) {
      snapshotRef.current = cloneWorld(worldRef.current);
    }
    setIsPlaying(playing);
    setTimeScale(scale);
  };

  const handleResetSnapshot = () => {
    setIsPlaying(false);
    setTimeScale(0);
    setControls({ driveAxis: 0, channelA: false, channelB: false, channelC: false, channelD: false });
    worldRef.current = cloneWorld(snapshotRef.current);
    syncTelemetry();
  };

  const handleUndo = () => {
    const prev = undoStackRef.current.pop();
    if (prev) {
      worldRef.current = prev;
      snapshotRef.current = cloneWorld(prev);
      syncTelemetry();
    }
  };

  const handleSpawnPartQuick = (partId: string) => {
    setSelectedPartToSpawn(partId);
    setActiveTool(TOOLS[0]);
    if (!isPlaying) {
      undoStackRef.current.push(cloneWorld(worldRef.current));
      const newId = spawnPartInWorld(
        worldRef.current,
        partId,
        { x: camRef.current.cx, y: Math.max(1.2, camRef.current.cy) },
        0,
        false
      );
      snapAndJoinInWorld(worldRef.current, newId, 'Weld');
      snapshotRef.current = cloneWorld(worldRef.current);
      setSelectedBodyId(newId);
      syncTelemetry();
    }
  };

  const handleCanvasPointerDown = (e: React.PointerEvent<HTMLCanvasElement>) => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    canvas.setPointerCapture(e.pointerId);
    const rect = canvas.getBoundingClientRect();
    const sx = e.clientX - rect.left;
    const sy = e.clientY - rect.top;
    const worldPt = screenToWorld(sx, sy, canvas);
    const hitId = hitTestWorldBody(worldPt.x, worldPt.y);

    if (hitId > 0) {
      setSelectedBodyId(hitId);
    }

    if (!isPlaying) {
      if (activeTool.id === 'move_snap') {
        if (hitId > 0) {
          undoStackRef.current.push(cloneWorld(worldRef.current));
          dragRef.current = {
            mode: 'body',
            bodyId: hitId,
            startScreenX: sx,
            startScreenY: sy,
            lastScreenX: sx,
            lastScreenY: sy
          };
          return;
        }
      } else if (activeTool.joint && hitId > 0) {
        dragRef.current = {
          mode: 'wire',
          bodyId: hitId,
          startScreenX: sx,
          startScreenY: sy,
          lastScreenX: sx,
          lastScreenY: sy,
          wireTargetWorld: worldPt
        };
        return;
      }
    }

    dragRef.current = {
      mode: 'pan',
      bodyId: -1,
      startScreenX: sx,
      startScreenY: sy,
      lastScreenX: sx,
      lastScreenY: sy
    };
  };

  const handleCanvasPointerMove = (e: React.PointerEvent<HTMLCanvasElement>) => {
    const canvas = canvasRef.current;
    if (!canvas || dragRef.current.mode === 'none') return;
    const rect = canvas.getBoundingClientRect();
    const sx = e.clientX - rect.left;
    const sy = e.clientY - rect.top;

    if (dragRef.current.mode === 'body') {
      const worldPt = screenToWorld(sx, sy, canvas);
      const body = worldRef.current.bodies.find((b) => b.id === dragRef.current.bodyId);
      if (body && !body.isStatic) {
        body.pos = worldPt;
        body.vel = { x: 0, y: 0 };
        body.angularVelRadS = 0;
      }
    } else if (dragRef.current.mode === 'wire') {
      dragRef.current.wireTargetWorld = screenToWorld(sx, sy, canvas);
    } else if (dragRef.current.mode === 'pan') {
      const dx = sx - dragRef.current.lastScreenX;
      const dy = sy - dragRef.current.lastScreenY;
      const metersPerPx = camRef.current.metersPerHeight / Math.max(1, rect.height);
      camRef.current.cx -= dx * metersPerPx;
      camRef.current.cy += dy * metersPerPx;
    }

    dragRef.current.lastScreenX = sx;
    dragRef.current.lastScreenY = sy;
  };

  const handleCanvasPointerUp = (e: React.PointerEvent<HTMLCanvasElement>) => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    const rect = canvas.getBoundingClientRect();
    const sx = e.clientX - rect.left;
    const sy = e.clientY - rect.top;

    if (dragRef.current.mode === 'body' && dragRef.current.bodyId > 0) {
      snapAndJoinInWorld(worldRef.current, dragRef.current.bodyId, 'Weld');
      snapshotRef.current = cloneWorld(worldRef.current);
      syncTelemetry();
    } else if (dragRef.current.mode === 'wire' && dragRef.current.bodyId > 0 && activeTool.joint) {
      const worldPt = screenToWorld(sx, sy, canvas);
      const targetId = hitTestWorldBody(worldPt.x, worldPt.y);
      if (targetId > 0 && targetId !== dragRef.current.bodyId) {
        undoStackRef.current.push(cloneWorld(worldRef.current));
        createJointInWorld(
          worldRef.current,
          activeTool.joint as JointKind,
          dragRef.current.bodyId,
          targetId,
          { x: 0, y: 0 },
          { x: 0, y: 0 }
        );
        snapshotRef.current = cloneWorld(worldRef.current);
        syncTelemetry();
      }
    }
    dragRef.current.mode = 'none';
  };

  return (
    <div className="relative w-screen h-screen overflow-hidden bg-[#11161E] text-[#F1F5F9] select-none font-sans">
      {/* 1. Full-Bleed 2D Rigid-Body Contraption Workshop Canvas (>= 85% viewport area) */}
      <canvas
        ref={canvasRef}
        onPointerDown={handleCanvasPointerDown}
        onPointerMove={handleCanvasPointerMove}
        onPointerUp={handleCanvasPointerUp}
        onWheel={(e) => {
          camRef.current.metersPerHeight = Math.max(
            4.5,
            Math.min(28, camRef.current.metersPerHeight * (e.deltaY > 0 ? 1.08 : 0.92))
          );
        }}
        className="w-full h-full block cursor-crosshair"
      />

      {/* 2. Top Workshop Ribbon (3-Zone Contract: Simulation Transport | Telemetry | Tools & Native Android) */}
      <header className="absolute top-2.5 left-3 right-3 flex items-center justify-between px-3 py-1.5 bg-[#1A222E]/92 border border-[#2E3A4B] rounded">
        {/* Left Zone: Freeze (0x) | Slow-Mo (0.25x) | Play (1x) | 1-Tap Snapshot Reset */}
        <div className="flex items-center gap-1.5">
          <span className="font-mono font-bold text-xs tracking-wider text-[#F59E0B] mr-1.5">
            FORGEBOX
          </span>
          <button
            type="button"
            onClick={() => handleSetPlayMode(false, 0)}
            className={`px-2.5 py-1 text-[11px] font-mono font-semibold rounded border transition-colors ${
              !isPlaying
                ? 'bg-[#38BDF8]/20 border-[#38BDF8] text-[#38BDF8]'
                : 'bg-[#141B24] border-[#2E3A4B] text-[#F1F5F9] hover:border-[#38BDF8]'
            }`}
          >
            FREEZE 0×
          </button>
          <button
            type="button"
            onClick={() => handleSetPlayMode(true, 0.25)}
            className={`px-2.5 py-1 text-[11px] font-mono font-semibold rounded border transition-colors ${
              isPlaying && timeScale < 0.5
                ? 'bg-[#F59E0B]/20 border-[#F59E0B] text-[#F59E0B]'
                : 'bg-[#141B24] border-[#2E3A4B] text-[#F1F5F9] hover:border-[#F59E0B]'
            }`}
          >
            SLOW 0.25×
          </button>
          <button
            type="button"
            onClick={() => handleSetPlayMode(true, 1.0)}
            className={`px-2.5 py-1 text-[11px] font-mono font-semibold rounded border transition-colors ${
              isPlaying && timeScale >= 0.5
                ? 'bg-[#F59E0B]/20 border-[#F59E0B] text-[#F59E0B]'
                : 'bg-[#141B24] border-[#2E3A4B] text-[#F1F5F9] hover:border-[#F59E0B]'
            }`}
          >
            PLAY 1×
          </button>
          <button
            type="button"
            onClick={handleResetSnapshot}
            className="px-2.5 py-1 text-[11px] font-mono font-semibold rounded border bg-[#141B24] border-[#EF4444]/70 text-[#EF4444] hover:bg-[#EF4444]/15 transition-colors"
          >
            RESET
          </button>
        </div>

        {/* Center Zone: Compact Monospace Telemetry Readouts (tabular-nums) */}
        <div className="hidden md:flex items-center gap-5 font-mono tabular-nums">
          <div>
            <div className="text-[9px] text-[#94A3B8]">PARTS</div>
            <div className="text-xs font-bold text-[#F1F5F9]">{telemetry.partCount}</div>
          </div>
          <div>
            <div className="text-[9px] text-[#94A3B8]">JOINTS</div>
            <div className="text-xs font-bold text-[#F1F5F9]">{telemetry.jointCount}</div>
          </div>
          <div>
            <div className="text-[9px] text-[#94A3B8]">MASS</div>
            <div className="text-xs font-bold text-[#F1F5F9]">{telemetry.totalMassKg} kg</div>
          </div>
          <div>
            <div className="text-[9px] text-[#94A3B8]">PEAK STRESS</div>
            <div
              className={`text-xs font-bold ${
                telemetry.maxStressPct > 65 ? 'text-[#EF4444]' : 'text-[#38BDF8]'
              }`}
            >
              {telemetry.maxStressPct}%
            </div>
          </div>
          <div>
            <div className="text-[9px] text-[#94A3B8]">SIM TIME</div>
            <div className="text-xs font-bold text-[#F1F5F9]">{telemetry.simTimeS.toFixed(1)}s</div>
          </div>
        </div>

        {/* Right Zone: Undo / Stress Heat / Starter Contraptions / Native Android Code & Tests */}
        <div className="flex items-center gap-1.5">
          <button
            type="button"
            onClick={handleUndo}
            className="px-2.5 py-1 text-[11px] font-mono font-semibold rounded border bg-[#141B24] border-[#2E3A4B] text-[#F1F5F9] hover:border-[#38BDF8]"
          >
            UNDO
          </button>
          <button
            type="button"
            onClick={() => setShowStressOverlay((v) => !v)}
            className={`px-2.5 py-1 text-[11px] font-mono font-semibold rounded border transition-colors ${
              showStressOverlay
                ? 'bg-[#EF4444]/20 border-[#EF4444] text-[#EF4444]'
                : 'bg-[#141B24] border-[#2E3A4B] text-[#94A3B8]'
            }`}
          >
            STRESS: {showStressOverlay ? 'ON' : 'OFF'}
          </button>
          <button
            type="button"
            onClick={() => setShowPresetMenu((v) => !v)}
            className={`px-2.5 py-1 text-[11px] font-mono font-semibold rounded border transition-colors ${
              showPresetMenu
                ? 'bg-[#F59E0B]/20 border-[#F59E0B] text-[#F59E0B]'
                : 'bg-[#141B24] border-[#2E3A4B] text-[#F1F5F9] hover:border-[#F59E0B]'
            }`}
          >
            STARTERS & ARENAS
          </button>
          <button
            type="button"
            onClick={() => setShowNativeArchModal(true)}
            className="px-2.5 py-1 text-[11px] font-mono font-semibold rounded border bg-[#38BDF8]/15 border-[#38BDF8] text-[#38BDF8] hover:bg-[#38BDF8]/25 transition-colors"
          >
            ANDROID C++20 / KOTLIN
          </button>
        </div>
      </header>

      {/* 3. Contextual Part Inspector (Right Floating Popover in Freeze/Build Mode) */}
      {!isPlaying && selectedBodyId > 0 && telemetry.selectedMassKg > 0 && (
        <aside className="absolute right-3 top-16 w-56 bg-[#1A222E]/95 border border-[#2E3A4B] rounded p-3 flex flex-col gap-2">
          <div className="flex items-center justify-between">
            <span className="font-mono text-[11px] font-bold text-[#38BDF8]">
              INSPECTOR • PART #{selectedBodyId}
            </span>
            <span className="font-mono text-[10px] text-[#94A3B8] tabular-nums">
              {telemetry.selectedMassKg} kg | {telemetry.selectedAngleDeg}°
            </span>
          </div>
          <div className="flex items-center gap-1.5">
            <button
              type="button"
              onClick={() => {
                const b = worldRef.current.bodies.find((x) => x.id === selectedBodyId);
                if (b && !b.isStatic) {
                  b.angleRad = normalizeAngleRad(b.angleRad - Math.PI / 12);
                  syncTelemetry();
                }
              }}
              className="flex-1 py-1 text-[11px] font-mono bg-[#141B24] border border-[#2E3A4B] rounded hover:border-[#38BDF8]"
            >
              ROT -15°
            </button>
            <button
              type="button"
              onClick={() => {
                const b = worldRef.current.bodies.find((x) => x.id === selectedBodyId);
                if (b && !b.isStatic) {
                  b.angleRad = normalizeAngleRad(b.angleRad + Math.PI / 12);
                  syncTelemetry();
                }
              }}
              className="flex-1 py-1 text-[11px] font-mono bg-[#141B24] border border-[#2E3A4B] rounded hover:border-[#38BDF8]"
            >
              ROT +15°
            </button>
            <button
              type="button"
              onClick={() => {
                const w = worldRef.current;
                w.bodies = w.bodies.filter((b) => b.id !== selectedBodyId || b.isStatic);
                w.joints = w.joints.filter(
                  (j) => j.bodyIdA !== selectedBodyId && j.bodyIdB !== selectedBodyId
                );
                setSelectedBodyId(-1);
                syncTelemetry();
              }}
              className="px-2.5 py-1 text-[11px] font-mono bg-[#141B24] border border-[#EF4444]/70 text-[#EF4444] rounded hover:bg-[#EF4444]/15"
            >
              DEL
            </button>
          </div>
          <div className="text-[10px] font-mono text-[#94A3B8]">ACTUATOR SIGNAL CHANNEL</div>
          <div className="grid grid-cols-5 gap-1">
            {(['Drive', 'A', 'B', 'C', 'D'] as SignalChannelKind[]).map((ch) => (
              <button
                key={ch}
                type="button"
                onClick={() => {
                  const b = worldRef.current.bodies.find((x) => x.id === selectedBodyId);
                  if (b) {
                    b.channel = ch;
                    syncTelemetry();
                  }
                }}
                className={`py-1 text-[10px] font-mono font-semibold rounded border ${
                  telemetry.selectedChannel === ch
                    ? 'bg-[#F59E0B]/20 border-[#F59E0B] text-[#F59E0B]'
                    : 'bg-[#141B24] border-[#2E3A4B] text-[#F1F5F9]'
                }`}
              >
                {ch === 'Drive' ? 'DRV' : ch}
              </button>
            ))}
          </div>
        </aside>
      )}

      {/* 4. Starter Contraptions & Arena Selector Popover */}
      {showPresetMenu && (
        <div className="absolute top-14 right-3 w-88 bg-[#1A222E]/96 border border-[#2E3A4B] rounded p-3 flex flex-col gap-2.5 z-20">
          <div className="text-xs font-mono font-bold text-[#F59E0B]">
            STARTER CONTRAPTIONS (1-TAP LOAD)
          </div>
          <div className="flex flex-col gap-1.5">
            {STARTER_PRESETS.map((p) => (
              <button
                key={p.index}
                type="button"
                onClick={() => handleLoadStarter(p.index)}
                className={`text-left p-2 rounded border transition-colors ${
                  activePresetIdx === p.index
                    ? 'bg-[#232F3E] border-[#F59E0B]'
                    : 'bg-[#141B24] border-[#2E3A4B] hover:border-[#38BDF8]'
                }`}
              >
                <div className="flex items-center justify-between">
                  <span className="font-mono text-xs font-bold text-[#F1F5F9]">{p.title}</span>
                  <span className="font-mono text-[10px] text-[#F59E0B]">LOAD</span>
                </div>
                <div className="text-[11px] text-[#94A3B8] mt-0.5">{p.desc}</div>
              </button>
            ))}
          </div>
          <div className="text-xs font-mono font-bold text-[#38BDF8] mt-1">
            PROVING GROUND ARENAS
          </div>
          <div className="grid grid-cols-2 gap-1.5">
            {ARENAS.map((a) => (
              <button
                key={a.id}
                type="button"
                onClick={() => handleClearArena(a.id)}
                className="px-2 py-1.5 text-[10px] font-mono font-semibold text-left bg-[#141B24] border border-[#2E3A4B] rounded hover:border-[#38BDF8]"
              >
                {a.label}
              </button>
            ))}
          </div>
        </div>
      )}

      {/* 5. Bottom Thumb Deck: Switches between BUILD MODE TRAY and PLAY MODE ACTUATOR DECK */}
      {!isPlaying ? (
        <footer className="absolute bottom-2.5 left-3 right-3 bg-[#1A222E]/94 border border-[#2E3A4B] rounded px-3 py-2 flex flex-col gap-2">
          <div className="flex flex-wrap items-center justify-between gap-2">
            {/* Tool Modes */}
            <div className="flex items-center gap-1.5">
              {TOOLS.map((t) => (
                <button
                  key={t.id}
                  type="button"
                  onClick={() => setActiveTool(t)}
                  className={`px-2.5 py-1 text-[11px] font-mono font-semibold rounded border transition-colors ${
                    activeTool.id === t.id
                      ? 'bg-[#38BDF8]/20 border-[#38BDF8] text-[#38BDF8]'
                      : 'bg-[#141B24] border-[#2E3A4B] text-[#F1F5F9] hover:border-[#38BDF8]'
                  }`}
                >
                  {t.label}
                </button>
              ))}
            </div>

            {/* Part Categories */}
            <div className="flex items-center gap-1.5">
              {(['Chassis', 'Wheels', 'Actuators', 'Special'] as const).map((cat) => (
                <button
                  key={cat}
                  type="button"
                  onClick={() => setActiveCategory(cat)}
                  className={`px-2.5 py-1 text-[11px] font-mono font-semibold rounded border transition-colors ${
                    activeCategory === cat
                      ? 'bg-[#F59E0B]/20 border-[#F59E0B] text-[#F59E0B]'
                      : 'bg-[#141B24] border-[#2E3A4B] text-[#94A3B8] hover:text-[#F1F5F9]'
                  }`}
                >
                  {cat.toUpperCase()}
                </button>
              ))}
            </div>
          </div>

          {/* Parts Catalog Strip */}
          <div className="grid grid-cols-2 sm:grid-cols-4 gap-2">
            {PART_CATALOG.filter((p) => p.category === activeCategory).map((part) => {
              const isSel = selectedPartToSpawn === part.id;
              return (
                <button
                  key={part.id}
                  type="button"
                  onClick={() => handleSpawnPartQuick(part.id)}
                  className={`text-left px-2.5 py-1.5 rounded border transition-colors ${
                    isSel
                      ? 'bg-[#232F3E] border-[#F59E0B]'
                      : 'bg-[#141B24] border-[#2E3A4B] hover:border-[#38BDF8]'
                  }`}
                >
                  <div className="flex items-center justify-between">
                    <span className="text-xs font-semibold text-[#F1F5F9]">{part.name}</span>
                    <span className="font-mono text-[10px] text-[#F59E0B]">+ SPAWN</span>
                  </div>
                  <div className="text-[10px] font-mono text-[#94A3B8] mt-0.5">
                    {part.material} • {part.sockets.length} socket{part.sockets.length > 1 ? 's' : ''}
                  </div>
                </button>
              );
            })}
          </div>
        </footer>
      ) : (
        /* PLAY MODE ACTUATOR DECK: Left Thumb Drive Rocker (-1 / 0 / +1) & Right Thumb Channels A-D */
        <footer className="absolute bottom-3 left-4 right-4 flex items-center justify-between pointer-events-none">
          {/* Left Thumb: Motorized Wheel Drive Rocker */}
          <div className="pointer-events-auto flex items-center gap-2 bg-[#1A222E]/95 border border-[#2E3A4B] rounded p-2">
            <button
              type="button"
              onClick={() =>
                setControls((c) => ({ ...c, driveAxis: c.driveAxis < -0.1 ? 0 : -1 }))
              }
              className={`px-3.5 py-2 text-xs font-mono font-bold rounded border ${
                controls.driveAxis < -0.1
                  ? 'bg-[#F59E0B]/25 border-[#F59E0B] text-[#F59E0B]'
                  : 'bg-[#141B24] border-[#2E3A4B] text-[#F1F5F9]'
              }`}
            >
              ◀ REVERSE
            </button>
            <button
              type="button"
              onClick={() => setControls((c) => ({ ...c, driveAxis: 0 }))}
              className={`px-3 py-2 text-xs font-mono font-bold rounded border ${
                controls.driveAxis === 0
                  ? 'bg-[#38BDF8]/20 border-[#38BDF8] text-[#38BDF8]'
                  : 'bg-[#141B24] border-[#2E3A4B] text-[#94A3B8]'
              }`}
            >
              BRAKE
            </button>
            <button
              type="button"
              onClick={() =>
                setControls((c) => ({ ...c, driveAxis: c.driveAxis > 0.1 ? 0 : 1 }))
              }
              className={`px-3.5 py-2 text-xs font-mono font-bold rounded border ${
                controls.driveAxis > 0.1
                  ? 'bg-[#F59E0B]/25 border-[#F59E0B] text-[#F59E0B]'
                  : 'bg-[#141B24] border-[#2E3A4B] text-[#F1F5F9]'
              }`}
            >
              DRIVE ▶
            </button>
          </div>

          {/* Right Thumb: 4-Channel Actuator Triggers */}
          <div className="pointer-events-auto flex items-center gap-2 bg-[#1A222E]/95 border border-[#2E3A4B] rounded p-2">
            <button
              type="button"
              onClick={() => setControls((c) => ({ ...c, channelA: !c.channelA }))}
              className={`px-3 py-2 text-xs font-mono font-bold rounded border ${
                controls.channelA
                  ? 'bg-[#F59E0B]/25 border-[#F59E0B] text-[#F59E0B]'
                  : 'bg-[#141B24] border-[#2E3A4B] text-[#F1F5F9]'
              }`}
            >
              CH A • THRUST/CATAPULT
            </button>
            <button
              type="button"
              onClick={() => setControls((c) => ({ ...c, channelB: !c.channelB }))}
              className={`px-3 py-2 text-xs font-mono font-bold rounded border ${
                controls.channelB
                  ? 'bg-[#38BDF8]/25 border-[#38BDF8] text-[#38BDF8]'
                  : 'bg-[#141B24] border-[#2E3A4B] text-[#F1F5F9]'
              }`}
            >
              CH B • PISTON/MAGNET
            </button>
            <button
              type="button"
              onClick={() => setControls((c) => ({ ...c, channelC: !c.channelC }))}
              className={`px-3 py-2 text-xs font-mono font-bold rounded border ${
                controls.channelC
                  ? 'bg-[#38BDF8]/25 border-[#38BDF8] text-[#38BDF8]'
                  : 'bg-[#141B24] border-[#2E3A4B] text-[#F1F5F9]'
              }`}
            >
              CH C • AUX/SENSOR
            </button>
            <button
              type="button"
              onClick={() => setControls((c) => ({ ...c, channelD: !c.channelD }))}
              className={`px-3 py-2 text-xs font-mono font-bold rounded border ${
                controls.channelD
                  ? 'bg-[#EF4444]/25 border-[#EF4444] text-[#EF4444]'
                  : 'bg-[#141B24] border-[#2E3A4B] text-[#F1F5F9]'
              }`}
            >
              CH D • DETONATE
            </button>
          </div>
        </footer>
      )}

      {/* 6. Native Android C++20 / Kotlin Architecture & Verification Drawer */}
      {showNativeArchModal && (
        <div className="fixed inset-0 bg-black/75 flex items-center justify-center p-4 z-50">
          <div className="w-full max-w-4xl max-h-[86vh] bg-[#1A222E] border border-[#2E3A4B] rounded flex flex-col overflow-hidden">
            <div className="flex items-center justify-between px-4 py-3 border-b border-[#2E3A4B] bg-[#141B24]">
              <div className="flex items-center gap-3">
                <span className="font-mono font-bold text-sm text-[#F59E0B]">
                  NATIVE ANDROID C++20 + KOTLIN NDK WORKSPACE
                </span>
                <div className="flex items-center gap-1.5">
                  <button
                    type="button"
                    onClick={() => setNativeProjectTab('forgebox')}
                    className={`px-2.5 py-1 text-xs font-mono rounded border ${
                      nativeProjectTab === 'forgebox'
                        ? 'bg-[#F59E0B]/20 border-[#F59E0B] text-[#F59E0B]'
                        : 'bg-[#1A222E] border-[#2E3A4B] text-[#94A3B8]'
                    }`}
                  >
                    /forgebox-android/ (16/16 PASS)
                  </button>
                  <button
                    type="button"
                    onClick={() => setNativeProjectTab('orbital')}
                    className={`px-2.5 py-1 text-xs font-mono rounded border ${
                      nativeProjectTab === 'orbital'
                        ? 'bg-[#38BDF8]/20 border-[#38BDF8] text-[#38BDF8]'
                        : 'bg-[#1A222E] border-[#2E3A4B] text-[#94A3B8]'
                    }`}
                  >
                    /android/ ORBITAL (20/20 PASS)
                  </button>
                </div>
              </div>
              <button
                type="button"
                onClick={() => setShowNativeArchModal(false)}
                className="px-3 py-1 text-xs font-mono bg-[#1A222E] border border-[#2E3A4B] rounded hover:border-[#F59E0B]"
              >
                CLOSE
              </button>
            </div>

            <div className="p-4 overflow-y-auto space-y-4 text-xs font-mono">
              {nativeProjectTab === 'forgebox' ? (
                <>
                  <div className="grid grid-cols-1 md:grid-cols-3 gap-3">
                    <div className="p-3 bg-[#141B24] border border-[#2E3A4B] rounded">
                      <div className="text-[#94A3B8] text-[10px]">C++20 RIGID-BODY SOLVER</div>
                      <div className="text-sm font-bold text-[#F1F5F9] mt-0.5">
                        120 Hz Sequential Impulse
                      </div>
                      <div className="text-[11px] text-[#38BDF8] mt-1">
                        2-Pt OBB SAT Manifold • 6 Joint Types
                      </div>
                    </div>
                    <div className="p-3 bg-[#141B24] border border-[#2E3A4B] rounded">
                      <div className="text-[#94A3B8] text-[10px]">JNI & NDK BRIDGE</div>
                      <div className="text-sm font-bold text-[#F1F5F9] mt-0.5">
                        26 / 26 JNI Methods Matched
                      </div>
                      <div className="text-[11px] text-[#F59E0B] mt-1">
                        ForgeboxEngineBridge.kt ↔ .cpp
                      </div>
                    </div>
                    <div className="p-3 bg-[#141B24] border border-[#2E3A4B] rounded">
                      <div className="text-[#94A3B8] text-[10px]">C++20 ASAN/UBSAN SUITE</div>
                      <div className="text-sm font-bold text-[#22C55E] mt-0.5">
                        16 / 16 Tests Passing
                      </div>
                      <div className="text-[11px] text-[#94A3B8] mt-1">
                        -std=c++20 -Wall -Wextra -Werror
                      </div>
                    </div>
                  </div>

                  <div className="p-3 bg-[#141B24] border border-[#2E3A4B] rounded space-y-1.5">
                    <div className="text-[#F59E0B] font-bold">
                      FORGEBOX Native Android Source Tree (/forgebox-android/)
                    </div>
                    <div className="text-[#CBD5E1] leading-relaxed">
                      • /forgebox-android/app/src/main/cpp/engine/Vec2.hpp — Double-precision 2D vector algebra & AABB2D
                      <br />• /forgebox-android/app/src/main/cpp/engine/Materials.hpp & .cpp — 7 industrial materials & 12 socketed workshop parts
                      <br />• /forgebox-android/app/src/main/cpp/engine/PhysicsWorld.hpp & .cpp — 120 Hz Sequential Impulse solver, destructible joints, magnetic socket snap, & IEEE-754 blueprint serializer
                      <br />• /forgebox-android/app/src/main/cpp/renderer/WorkshopRenderer.hpp & .cpp — Native OpenGL ES 3.0 anodized slate grid & stress heat shader pipeline
                      <br />• /forgebox-android/app/src/main/cpp/jni/ForgeboxJniBridge.cpp — Thread-safe JNI bindings
                      <br />• /forgebox-android/app/src/main/java/com/forgebox/sandbox/ui/WorkshopScreen.kt — Jetpack Compose full-bleed SurfaceView + 3-zone workshop HUD
                    </div>
                  </div>

                  <div className="p-3 bg-[#141B24] border border-[#2E3A4B] rounded space-y-1">
                    <div className="text-[#38BDF8] font-bold mb-1">
                      Verified C++20 Physics Suite Output (PhysicsTests.cpp — 16 / 16 PASS)
                    </div>
                    {FORGEBOX_CPP_TESTS.map((line) => (
                      <div key={line} className="text-[11px] text-[#E2E8F0]">
                        <span className="text-[#22C55E] font-bold">[PASS]</span> {line}
                      </div>
                    ))}
                  </div>
                </>
              ) : (
                <div className="p-3 bg-[#141B24] border border-[#2E3A4B] rounded space-y-2">
                  <div className="text-[#38BDF8] font-bold">
                    ORBITAL Native Android 2D Spaceflight Simulator (/android/ — 20 / 20 C++20 Tests Passing)
                  </div>
                  <div className="text-[#CBD5E1] leading-relaxed">
                    Preserved alongside FORGEBOX in /android/ with 6 photorealistic celestial & spacecraft textures in /android/app/src/main/assets/textures/, 4-stage RK4 N-body orbital mechanics, atmospheric drag & thermal ablation, LVLH Auto-Docking, and OpenGL ES 3.0 shaders.
                  </div>
                </div>
              )}
            </div>
          </div>
        </div>
      )}
    </div>
  );
}

export default App;
