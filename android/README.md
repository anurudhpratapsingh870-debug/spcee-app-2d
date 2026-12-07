# ORBITAL — Native Android 2D Spaceflight Simulator

A **100% native Android** realistic 2D spaceflight simulator built with **C++20, Kotlin, Android NDK, JNI, CMake, OpenGL ES 3.0 (+ Vulkan 1.1 runtime capability probe), AndroidX, and Jetpack Compose**. Zero web simulation engines, zero Flutter/React Native/Unity/WebView dependencies.

## Photorealistic 2D OpenGL ES 3.0 Rendering Pipeline

Bundled natively in `app/src/main/assets/textures/` and uploaded via `AssetManager` + `BitmapFactory` → JNI (`nativeUploadTexture`) → `GL_TEXTURE_2D` mipmaps:

| Texture Asset | Slot | Real-Time GLSL 300 es Shader Pipeline |
|---|---|---|
| `planet_terra.jpg` | 0 | Spherical normal day/night solar terminator from Helios, Rayleigh sapphire atmospheric limb glow, sunset amber scattering, night-side city lights, live rotation sync |
| `planet_luna.jpg` | 1 | High-contrast Apollo crater relief with dynamic solar terminator shading |
| `planet_ares.jpg` | 2 | Basaltic canyons + dusty rust Rayleigh atmosphere scattering |
| `planet_jove.jpg` | 3 | Turbulent banded cloud deck + translucent icy planetary ring system |
| `station_alpha.jpg` | 4 | Orthographic ISS-grade modular station + solar specular + illuminated docking port beacon |
| `spacecraft_atlas.jpg` | 5 | Stage-aware UV slicing (full 2-stage stack → upper stage → capsule), solar metallic specular, dynamic engine-plume bounce light, plus live GLSL Mach-diamond / vacuum-bell exhaust & Sutton-Graves re-entry bow-shock plasma shaders |

## How to Build & Play on Android

1. Install **Android Studio** (Ladybug / Meerkat or newer) with **Android SDK 35**, **NDK (Side by side)**, and **CMake 3.22.1** via **Tools → SDK Manager → SDK Tools**.
2. Open the `android/` directory in Android Studio and wait for Gradle Sync.
3. Connect an Android 8.0+ (API 26+) device with USB Debugging enabled, or launch an Android Emulator with OpenGL ES 3.0 hardware acceleration.
4. Click **Run** (`Shift + F10`) to compile `liborbital_native.so` (`arm64-v8a`, `armeabi-v7a`, `x86_64`) and launch **ORBITAL**.

## Verified C++20 Aerospace Physics Test Suite (`20 / 20 PASS`)

Compiled & executed natively with:
```bash
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined \
  -Iapp/src/main/cpp \
  app/src/main/cpp/engine/Orbit.cpp \
  app/src/main/cpp/engine/Atmosphere.cpp \
  app/src/main/cpp/engine/Parts.cpp \
  app/src/main/cpp/engine/PhysicsEngine.cpp \
  app/src/main/cpp/engine/Missions.cpp \
  app/src/main/cpp/tests/PhysicsTests.cpp \
  -o orbital_tests && ./orbital_tests
```

- **20 / 20 tests passing** (`0` compiler warnings under `-Werror`, `0` AddressSanitizer / UBSan errors):
  1. Circular orbit stability (full 2,199 s period RK4): **0.000016 m** max radial drift
  2. Elliptical Keplerian elements & Kepler 3rd Law period exactness (`e = 0.208965`)
  3. Conservation of specific orbital energy: **0.000000** max relative error
  4. Conservation of specific angular momentum: **0.000000** max relative error
  5. Escape velocity & hyperbolic trajectory (`v_esc = 3180.3 m/s`, `e = 1.3328`)
  6. Hohmann & Bi-Elliptic transfer optimality (`r2/r1 > 11.94`)
  7. Tsiolkovsky equation & coupled finite-burn RK4 mass integration (`3572.203` vs `3572.223 m/s`)
  8. Solid booster non-throttleable burn & empty-tank engine cutoff
  9. Planetary co-rotation (`+185.33 m/s` Terra surface boost) & zero-wind launchpad
  10. Transonic wave drag (`1.534x` peak), directional heat shield, & hypersonic chute shred interlock
  11. Stage separation mass drop (`22,110 → 4,810 kg`) & ballistic tumbling debris
  12. Surface collision: safe parachute touchdown vs fatal impact crash
  13. End-to-end LVLH rotating-frame AutoDock to Orbital Station Alpha (Mission 5): **docked in 57.13 s**
  14. End-to-end launch-to-orbit from Terra pad (Mission 2): **Ap 168.6 km, Pe 95.0 km, e = 0.048**
  15. End-to-end orbital deorbit, Sutton-Graves re-entry heating, smooth drogue→main parachute inflation & Terra touchdown (Mission 6): **418.4 K peak, 4.14 G max, landed in 1,242.6 s**
  16. Closed-loop Maneuver Node Hohmann burn accuracy: **458.97 km vs 460.0 km target**
  17. N-body gravitational slingshot heliocentric energy gain (Jove flyby): **+14.14 MJ/kg**
  18. Adaptive RKF45 energy conservation under 100x time warp (`6,000 s`, **0.000000** rel error)
  19. Inverse-square solar irradiance (`Terra 1.00`, `Ares 0.43`, `Jove 0.08`) & Hall-X ion power cutoff
  20. Deterministic IEEE-754 save/load round-trip state parity
