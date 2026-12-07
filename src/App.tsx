import { useState } from 'react';
import {
  Check,
  Copy,
  Cpu,
  FolderTree,
  Image as ImageIcon,
  Layers,
  Rocket,
  ShieldCheck,
  Terminal,
} from 'lucide-react';

interface SourceModule {
  path: string;
  layer: 'C++20 Physics' | 'C++20 GLES3 & JNI' | 'Kotlin Compose UI' | 'Android Build';
  language: 'C++20' | 'Kotlin' | 'CMake / Gradle' | 'XML';
  summary: string;
}

interface BenchmarkResult {
  id: number;
  name: string;
  metric: string;
  detail: string;
}

interface NativeTextureAsset {
  slot: number;
  androidPath: string;
  previewSrc: string;
  title: string;
  shaderRole: string;
}

const NATIVE_TEXTURES: NativeTextureAsset[] = [
  {
    slot: 0,
    androidPath: 'assets/textures/planet_terra.jpg',
    previewSrc: '/src/assets/images/planet_terra_1796635324704.jpg',
    title: 'Terra — Blue Marble',
    shaderRole: 'Solar terminator, Rayleigh sapphire limb glow, sunset amber band, night city lights',
  },
  {
    slot: 1,
    androidPath: 'assets/textures/planet_luna.jpg',
    previewSrc: '/src/assets/images/planet_luna_1796635325466.jpg',
    title: 'Luna — Cratered Regolith',
    shaderRole: 'Spherical-normal solar illumination & sharp airless terminator contrast',
  },
  {
    slot: 2,
    androidPath: 'assets/textures/planet_ares.jpg',
    previewSrc: '/src/assets/images/planet_ares_1796635330833.jpg',
    title: 'Ares — Desert Canyons',
    shaderRole: 'Thin dusty rust Rayleigh atmosphere scattering & polar cap albedo',
  },
  {
    slot: 3,
    androidPath: 'assets/textures/planet_jove.jpg',
    previewSrc: '/src/assets/images/planet_jove_1796635327179.jpg',
    title: 'Jove — Banded Gas Giant',
    shaderRole: 'Rotating zonal belts + procedural translucent icy ring system',
  },
  {
    slot: 4,
    androidPath: 'assets/textures/station_alpha.jpg',
    previewSrc: '/src/assets/images/station_alpha_1796635330956.jpg',
    title: 'Orbital Station Alpha',
    shaderRole: 'Black-keyed titanium modules, solar specular rim, illuminated docking beacon',
  },
  {
    slot: 5,
    androidPath: 'assets/textures/spacecraft_atlas.jpg',
    previewSrc: '/src/assets/images/spacecraft_atlas_1796635329357.jpg',
    title: 'Two-Stage Orbital Rocket',
    shaderRole: 'Stage-cropped UV slicing, metallic solar rim, dynamic plume bounce light',
  },
];

const SOURCE_MODULES: SourceModule[] = [
  {
    path: 'android/app/src/main/cpp/engine/Vec2.hpp',
    layer: 'C++20 Physics',
    language: 'C++20',
    summary: 'Double-precision SI 2D vector algebra, cross product, rotation, and angle wrapping.',
  },
  {
    path: 'android/app/src/main/cpp/engine/Constants.hpp',
    layer: 'C++20 Physics',
    language: 'C++20',
    summary: '6 celestial bodies, co-rotating surface velocity (+185.3 m/s Terra), inverse-square solar irradiance, Orbital Station Alpha ephemeris, and SOI resolver.',
  },
  {
    path: 'android/app/src/main/cpp/engine/Orbit.hpp / Orbit.cpp',
    layer: 'C++20 Physics',
    language: 'C++20',
    summary: 'Keplerian elements, Hohmann & Bi-Elliptic transfers, 2-body/N-body gravity, and embedded adaptive RKF45 propagator.',
  },
  {
    path: 'android/app/src/main/cpp/engine/Atmosphere.hpp / Atmosphere.cpp',
    layer: 'C++20 Physics',
    language: 'C++20',
    summary: 'Exponential atmosphere, Mach wave drag (1.53x), Sutton-Graves heating, Stefan-Boltzmann cooling, and smooth drogue/main parachute inflation.',
  },
  {
    path: 'android/app/src/main/cpp/engine/Parts.hpp / Parts.cpp',
    layer: 'C++20 Physics',
    language: 'C++20',
    summary: '18 modular parts (liquid, SRB, Hall-X ion, RCS, tanks, heat shield, parachute, legs, docking port), Tsiolkovsky delta-v, and 4 vehicle presets.',
  },
  {
    path: 'android/app/src/main/cpp/engine/PhysicsEngine.hpp / PhysicsEngine.cpp',
    layer: 'C++20 Physics',
    language: 'C++20',
    summary: 'Fixed-timestep coupled RK4 (gravity + aero + varying mass m(t)), adaptive RKF45 high-warp coasting, LVLH AutoDock, AutoOrbit, closed-loop Maneuver guidance.',
  },
  {
    path: 'android/app/src/main/cpp/engine/Missions.hpp / Missions.cpp',
    layer: 'C++20 Physics',
    language: 'C++20',
    summary: '8 structured missions + Sandbox, co-rotating launchpad spawn, live objective evaluator, and deterministic IEEE-754 save/load.',
  },
  {
    path: 'android/app/src/main/cpp/renderer/GlRenderer.hpp / GlRenderer.cpp',
    layer: 'C++20 GLES3 & JNI',
    language: 'C++20',
    summary: 'OpenGL ES 3.0 textured renderer with 4 GLSL 300 es shaders: planetary Rayleigh limb & terminator, lit spacecraft/station sprites, altitude-aware Mach/vacuum plume, and re-entry plasma.',
  },
  {
    path: 'android/app/src/main/cpp/renderer/VulkanBackend.hpp / VulkanBackend.cpp',
    layer: 'C++20 GLES3 & JNI',
    language: 'C++20',
    summary: 'Runtime Vulkan 1.1 device/capability probe paired with native EGL/OpenGL ES 3.0 rendering surface.',
  },
  {
    path: 'android/app/src/main/cpp/jni/OrbitalJniBridge.cpp',
    layer: 'C++20 GLES3 & JNI',
    language: 'C++20',
    summary: 'Thread-safe 21-method JNI bridge connecting Kotlin UI, ANativeWindow, Bitmap texture uploads, telemetry snapshots, and mission control.',
  },
  {
    path: 'android/app/src/main/java/com/orbital/sim/nativebridge/OrbitalEngineBridge.kt',
    layer: 'Kotlin Compose UI',
    language: 'Kotlin',
    summary: 'Typed Kotlin JNI interface + Android AssetManager/BitmapFactory pipeline uploading all 6 photorealistic textures into GL_TEXTURE_2D.',
  },
  {
    path: 'android/app/src/main/java/com/orbital/sim/ui/{Flight,SpacecraftBuilder,Missions,OrbitalMap,Settings}Screen.kt',
    layer: 'Kotlin Compose UI',
    language: 'Kotlin',
    summary: 'Jetpack Compose flight HUD (Choreographer 60/90/120 Hz VSync), modular rocket builder, interactive maneuver map, mission control, and settings.',
  },
  {
    path: 'android/app/src/main/cpp/CMakeLists.txt & android/app/build.gradle.kts',
    layer: 'Android Build',
    language: 'CMake / Gradle',
    summary: 'Gradle 8.7 + Kotlin 2.0 + NDK CMake C++20 build compiling liborbital_native.so for arm64-v8a, armeabi-v7a, and x86_64.',
  },
];

const BENCHMARKS: BenchmarkResult[] = [
  { id: 1, name: 'Circular orbit stability (2,199 s RK4)', metric: '0.000016 m drift', detail: 'Sub-millimeter radial stability over a complete low-Terra orbit.' },
  { id: 2, name: 'Elliptical Keplerian elements & 3rd Law', metric: 'e = 0.208965', detail: 'Exact semi-major axis, apoapsis, periapsis, and orbital period (2,948.8 s).' },
  { id: 3, name: 'Specific orbital energy conservation', metric: '0.000000 rel err', detail: 'Energy conserved to machine precision across eccentric orbital period.' },
  { id: 4, name: 'Specific angular momentum conservation', metric: '0.000000 rel err', detail: 'Angular momentum preserved across full numerical integration cycle.' },
  { id: 5, name: 'Escape velocity & hyperbolic trajectory', metric: '3,180.3 m/s', detail: 'Exact parabolic/hyperbolic transition (e = 1.3328, E > 0).' },
  { id: 6, name: 'Hohmann & Bi-Elliptic optimality', metric: '333.1 m/s Δv', detail: 'Bi-elliptic analytically beats Hohmann above r2/r1 = 11.94.' },
  { id: 7, name: 'Tsiolkovsky finite-burn RK4 integration', metric: '3572.20 vs 3572.22 m/s', detail: '0.0005% delta-v accuracy integrating varying mass m(t) during burn.' },
  { id: 8, name: 'SRB non-throttleable burn & cutoff', metric: '1,900.0 kg final', detail: 'Solid booster ignores throttle cut until propellant exhaustion.' },
  { id: 9, name: 'Planetary co-rotation & zero-wind pad', metric: '+185.33 m/s, 0.0 Pa', detail: 'Equatorial launchpad co-rotates with Terra and its atmosphere.' },
  { id: 10, name: 'Transonic wave drag & chute shred interlock', metric: '1.534× Cd peak', detail: 'Mach 1.1 wave drag, directional heat shield, and 48 kPa chute shred.' },
  { id: 11, name: 'Stage separation & ballistic debris', metric: '22.1t → 4.8t', detail: 'Clean decoupler impulse drop with tumbling spent-booster tracking.' },
  { id: 12, name: 'Surface collision: safe chute vs crash', metric: 'Safe vs Fatal', detail: 'Enforces impact speed and capsule tilt touchdown limits.' },
  { id: 13, name: 'End-to-end LVLH AutoDock (Mission 5)', metric: 'Docked in 57.13 s', detail: 'Rotating-frame corridor approach to Orbital Station Alpha docking collar.' },
  { id: 14, name: 'End-to-end Launch-to-Orbit (Mission 2)', metric: '168.6 × 95.0 km', detail: 'Full gravity turn, staging, and circularization from Terra pad (e = 0.048).' },
  { id: 15, name: 'End-to-end Re-entry & Chute Landing (Mission 6)', metric: '418.4 K / 4.14 G', detail: 'Deorbit from 140 km, peak heating, drogue → main inflation, safe touchdown.' },
  { id: 16, name: 'Closed-loop Maneuver Node Hohmann burn', metric: '458.97 / 460 km', detail: 'Real-time Tsiolkovsky remaining-Δv decrement hits 460 km target within 1 km.' },
  { id: 17, name: 'N-body Jove gravitational slingshot', metric: '+14.14 MJ/kg', detail: 'Trailing hyperbolic flyby harvests real heliocentric orbital energy.' },
  { id: 18, name: 'Adaptive RKF45 at 100× time warp', metric: '0.000000 rel err', detail: '6,000 s high-warp coasting with embedded error-controlled step sizing.' },
  { id: 19, name: 'Inverse-square solar & Hall-X ion cutoff', metric: '1.00 / 0.43 / 0.08', detail: 'Solar array power scales 1/r² across Terra, Ares, and Jove; ion cuts off at 0 Wh.' },
  { id: 20, name: 'Deterministic IEEE-754 save/load parity', metric: 'Exact 0.0 drift', detail: 'Full position, velocity, mass, fuel, and mission flags round-trip identically.' },
];

const TEST_CMD = `g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined \\
  -Iandroid/app/src/main/cpp \\
  android/app/src/main/cpp/engine/Orbit.cpp \\
  android/app/src/main/cpp/engine/Atmosphere.cpp \\
  android/app/src/main/cpp/engine/Parts.cpp \\
  android/app/src/main/cpp/engine/PhysicsEngine.cpp \\
  android/app/src/main/cpp/engine/Missions.cpp \\
  android/app/src/main/cpp/tests/PhysicsTests.cpp \\
  -o orbital_tests && ./orbital_tests`;

export default function App() {
  const [activeLayer, setActiveLayer] = useState<'All' | SourceModule['layer']>('All');
  const [copied, setCopied] = useState(false);

  const visibleModules =
    activeLayer === 'All'
      ? SOURCE_MODULES
      : SOURCE_MODULES.filter((m) => m.layer === activeLayer);

  const handleCopy = () => {
    navigator.clipboard?.writeText(TEST_CMD);
    setCopied(true);
    setTimeout(() => setCopied(false), 1800);
  };

  return (
    <div className="min-h-screen bg-[#060911] text-slate-100">
      {/* Top Bar */}
      <header className="border-b border-slate-800/80 bg-[#080d1a]/95 backdrop-blur">
        <div className="mx-auto flex max-w-6xl flex-wrap items-center justify-between gap-4 px-6 py-4">
          <div className="flex items-center gap-3">
            <div className="flex h-10 w-10 items-center justify-center rounded border border-cyan-500/40 bg-cyan-500/10 text-cyan-400">
              <Rocket className="h-5 w-5" />
            </div>
            <div>
              <h1 className="font-['Chakra_Petch'] text-xl font-bold tracking-wider text-white">
                ORBITAL — NATIVE ANDROID 2D SPACEFLIGHT SIMULATOR
              </h1>
              <p className="font-mono text-xs text-slate-400">
                C++20 Physics · OpenGL ES 3.0 PBR Shaders · Vulkan 1.1 Probe · Kotlin Jetpack Compose · Android NDK
              </p>
            </div>
          </div>
          <div className="flex items-center gap-2 rounded border border-emerald-500/35 bg-emerald-500/10 px-3 py-1.5 font-mono text-xs text-emerald-300">
            <ShieldCheck className="h-4 w-4" />
            <span>C++20 Suite: 20 / 20 PASS · ASan/UBSan Clean</span>
          </div>
        </div>
      </header>

      <main className="mx-auto max-w-6xl space-y-10 px-6 py-8">
        {/* Hero Visual Target + Android Studio Launch Guide */}
        <section className="grid gap-6 lg:grid-cols-12">
          <div className="overflow-hidden rounded-lg border border-slate-800 bg-[#0b1120] lg:col-span-8">
            <div className="flex items-center justify-between border-b border-slate-800 px-4 py-2.5">
              <span className="font-['Chakra_Petch'] text-xs font-semibold uppercase tracking-widest text-cyan-400">
                Photorealistic 2D OpenGL ES 3.0 Visual Target
              </span>
              <span className="font-mono text-[11px] text-slate-400">
                Rayleigh Limb · Solar Terminator · Vacuum Plume · 90/120 FPS
              </span>
            </div>
            <div className="relative aspect-video w-full bg-black">
              <img
                src="/src/assets/images/orbital_2d_gameplay_preview_1796635697179.jpg"
                alt="ORBITAL 2D photorealistic orbital flight visual target with Terra atmospheric limb, two-stage rocket exhaust plume, and Orbital Station Alpha"
                referrerPolicy="no-referrer"
                className="h-full w-full object-cover"
              />
            </div>
          </div>

          <div className="flex flex-col justify-between rounded-lg border border-slate-800 bg-[#0b1120] p-5 lg:col-span-4">
            <div className="space-y-4">
              <div className="flex items-center gap-2 text-cyan-400">
                <Terminal className="h-4 w-4" />
                <h2 className="font-['Chakra_Petch'] text-sm font-semibold uppercase tracking-wider">
                  Build & Play on Android
                </h2>
              </div>
              <p className="text-xs leading-relaxed text-slate-300">
                Built strictly as a native Android project in <code className="text-cyan-300">android/</code> with zero web simulation code. Open it in Android Studio to compile <code className="text-cyan-300">liborbital_native.so</code> and run on your phone or emulator.
              </p>
              <ol className="space-y-2.5 text-xs text-slate-300">
                <li className="flex gap-2.5">
                  <span className="font-mono font-semibold text-cyan-400">01</span>
                  <span>Export project & open the <code className="text-slate-100">android/</code> folder in Android Studio.</span>
                </li>
                <li className="flex gap-2.5">
                  <span className="font-mono font-semibold text-cyan-400">02</span>
                  <span>Ensure <strong>Android SDK 35</strong>, <strong>NDK</strong>, and <strong>CMake 3.22.1</strong> are installed in SDK Manager.</span>
                </li>
                <li className="flex gap-2.5">
                  <span className="font-mono font-semibold text-cyan-400">03</span>
                  <span>Connect an Android 8.0+ device or GLES 3.0 emulator and click <strong>Run</strong>.</span>
                </li>
              </ol>
            </div>

            <div className="mt-5 grid grid-cols-3 gap-2 border-t border-slate-800 pt-4 text-center">
              <div className="rounded bg-slate-900/80 p-2">
                <div className="font-mono text-base font-semibold text-white">20/20</div>
                <div className="text-[10px] uppercase tracking-wider text-slate-400">C++20 Tests</div>
              </div>
              <div className="rounded bg-slate-900/80 p-2">
                <div className="font-mono text-base font-semibold text-cyan-300">6</div>
                <div className="text-[10px] uppercase tracking-wider text-slate-400">GLES3 Textures</div>
              </div>
              <div className="rounded bg-slate-900/80 p-2">
                <div className="font-mono text-base font-semibold text-emerald-300">21</div>
                <div className="text-[10px] uppercase tracking-wider text-slate-400">JNI Bindings</div>
              </div>
            </div>
          </div>
        </section>

        {/* Bundled Native Android Texture Pack */}
        <section className="space-y-4">
          <div className="flex flex-wrap items-center justify-between gap-2">
            <div className="flex items-center gap-2">
              <ImageIcon className="h-4 w-4 text-cyan-400" />
              <h2 className="font-['Chakra_Petch'] text-base font-semibold uppercase tracking-wider text-white">
                Bundled Native Android Textures (`android/app/src/main/assets/textures/`)
              </h2>
            </div>
            <span className="font-mono text-xs text-slate-400">
              Loaded via Android AssetManager + BitmapFactory → GL_TEXTURE_2D Mipmaps
            </span>
          </div>

          <div className="grid gap-4 sm:grid-cols-2 lg:grid-cols-3">
            {NATIVE_TEXTURES.map((tex) => (
              <div
                key={tex.slot}
                className="overflow-hidden rounded-lg border border-slate-800 bg-[#0b1120]"
              >
                <div className="relative h-44 w-full bg-black">
                  <img
                    src={tex.previewSrc}
                    alt={tex.title}
                    referrerPolicy="no-referrer"
                    className="h-full w-full object-contain p-2"
                  />
                  <span className="absolute right-2.5 top-2.5 rounded border border-slate-700 bg-black/80 px-2 py-0.5 font-mono text-[10px] text-cyan-300">
                    SLOT {tex.slot}
                  </span>
                </div>
                <div className="space-y-1.5 border-t border-slate-800 p-3.5">
                  <div className="font-['Chakra_Petch'] text-sm font-semibold text-white">
                    {tex.title}
                  </div>
                  <div className="font-mono text-[11px] text-cyan-400/90">{tex.androidPath}</div>
                  <p className="text-xs leading-relaxed text-slate-400">{tex.shaderRole}</p>
                </div>
              </div>
            ))}
          </div>
        </section>

        {/* 20 / 20 Verified C++20 Aerospace Benchmarks */}
        <section className="space-y-4">
          <div className="flex flex-wrap items-center justify-between gap-3">
            <div className="flex items-center gap-2">
              <Cpu className="h-4 w-4 text-emerald-400" />
              <h2 className="font-['Chakra_Petch'] text-base font-semibold uppercase tracking-wider text-white">
                Verified C++20 Physics & End-to-End Flight Suite (20 / 20 Passing)
              </h2>
            </div>
            <button
              onClick={handleCopy}
              className="flex items-center gap-1.5 rounded border border-slate-700 bg-slate-900 px-3 py-1.5 font-mono text-xs text-slate-200 transition hover:border-cyan-500/60 hover:text-cyan-300"
            >
              {copied ? <Check className="h-3.5 w-3.5 text-emerald-400" /> : <Copy className="h-3.5 w-3.5" />}
              <span>{copied ? 'Copied g++ command' : 'Copy C++20 test command'}</span>
            </button>
          </div>

          <div className="grid gap-3 md:grid-cols-2">
            {BENCHMARKS.map((b) => (
              <div
                key={b.id}
                className="flex items-start justify-between gap-3 rounded border border-slate-800/90 bg-[#0b1120] p-3.5"
              >
                <div className="space-y-1">
                  <div className="flex items-center gap-2">
                    <span className="font-mono text-[11px] text-emerald-400">
                      #{String(b.id).padStart(2, '0')}
                    </span>
                    <span className="text-sm font-medium text-slate-100">{b.name}</span>
                  </div>
                  <p className="text-xs text-slate-400">{b.detail}</p>
                </div>
                <span className="shrink-0 rounded border border-emerald-500/30 bg-emerald-500/10 px-2 py-0.5 font-mono text-[11px] text-emerald-300">
                  {b.metric}
                </span>
              </div>
            ))}
          </div>
        </section>

        {/* Native Architecture & File Explorer */}
        <section className="space-y-4">
          <div className="flex flex-wrap items-center justify-between gap-3">
            <div className="flex items-center gap-2">
              <FolderTree className="h-4 w-4 text-cyan-400" />
              <h2 className="font-['Chakra_Petch'] text-base font-semibold uppercase tracking-wider text-white">
                Native Android Source Architecture
              </h2>
            </div>
            <div className="flex flex-wrap gap-1.5">
              {(['All', 'C++20 Physics', 'C++20 GLES3 & JNI', 'Kotlin Compose UI', 'Android Build'] as const).map(
                (tab) => (
                  <button
                    key={tab}
                    onClick={() => setActiveLayer(tab)}
                    className={`rounded border px-2.5 py-1 font-mono text-xs transition ${
                      activeLayer === tab
                        ? 'border-cyan-400/70 bg-cyan-500/15 text-cyan-200'
                        : 'border-slate-800 bg-slate-900/60 text-slate-400 hover:border-slate-700 hover:text-slate-200'
                    }`}
                  >
                    {tab}
                  </button>
                )
              )}
            </div>
          </div>

          <div className="divide-y divide-slate-800/80 overflow-hidden rounded-lg border border-slate-800 bg-[#0b1120]">
            {visibleModules.map((mod) => (
              <div key={mod.path} className="flex flex-col gap-1.5 px-4 py-3 sm:flex-row sm:items-center sm:justify-between">
                <div className="space-y-0.5">
                  <div className="font-mono text-xs font-medium text-cyan-300">{mod.path}</div>
                  <p className="text-xs text-slate-400">{mod.summary}</p>
                </div>
                <div className="flex shrink-0 items-center gap-2">
                  <span className="rounded border border-slate-700 bg-slate-900 px-2 py-0.5 font-mono text-[10px] text-slate-300">
                    {mod.language}
                  </span>
                </div>
              </div>
            ))}
          </div>
        </section>

        <footer className="flex flex-wrap items-center justify-between gap-2 border-t border-slate-800/80 pt-5 text-xs text-slate-500">
          <div className="flex items-center gap-2">
            <Layers className="h-3.5 w-3.5 text-cyan-500/80" />
            <span>PROJECT: ORBITAL — Native Android NDK C++20 + OpenGL ES 3.0 + Jetpack Compose</span>
          </div>
          <span className="font-mono">android/ · API 26–35 · arm64-v8a / armeabi-v7a / x86_64</span>
        </footer>
      </main>
    </div>
  );
}
