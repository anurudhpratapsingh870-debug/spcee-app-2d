# FORGEBOX — Native Android 2D Modular Contraption & Vehicle Sandbox

**FORGEBOX** is a native Android 2D rigid-body physics and contraption-building sandbox built with **C++20 (NDK/CMake)**, **OpenGL ES 3.0**, and **Kotlin Jetpack Compose**.

## Core Architecture
- **C++20 120 Hz Sequential Impulse Rigid-Body & Constraint Solver** (`app/src/main/cpp/engine/PhysicsWorld.cpp`):
  - Oriented Bounding Box (OBB) 4-axis SAT collision detection with 2-point contact manifolds, Circle-OBB, and Circle-Circle narrowphase.
  - Accumulated Sequential Impulse normal & Coulomb friction solver.
  - 6 destructible joint types (`Weld`, `Revolute`, `MotorAxle`, `HydraulicPiston`, `SuspensionSpring`, `DistanceRope`) with live stress ratio computation and metallic fracture sparks.
  - Rocket thrusters, inverse-square ferromagnetic electromagnets, optical proximity laser sensors (`Channel C` auto-trigger), and radial demolition charges.
  - Magnetic drag-and-snap socket alignment (`findBestSocketSnap` / `snapAndJoinBody`), 1-tap Pre-Test Snapshot rewind, 24-level Undo/Redo stack, and deterministic IEEE-754 blueprint serialization (`FORGEBOX_BP_V1`).
- **Native OpenGL ES 3.0 Workshop Renderer** (`app/src/main/cpp/renderer/WorkshopRenderer.cpp`):
  - Anodized slate drafting canvas (`#11161E`) with 1m and 0.25m engraved gridlines (`#1C2430`).
  - Live **Stress Heat Overlay** (`Cool Cyan -> Safety Amber -> Fracture Crimson #EF4444`).
- **Kotlin Jetpack Compose Industrial Workshop HUD** (`app/src/main/java/com/forgebox/sandbox/ui/WorkshopScreen.kt`):
  - Full-bleed `SurfaceView` occupying $\ge 85\%$ of the viewport, 3-zone Top Workshop Ribbon (`Freeze 0× / Slow 0.25× / Play 1× / Reset`), Contextual Part Inspector, and automatic Build/Play Bottom Thumb Deck.

## Running the C++20 Physics Verification Suite (16 / 16 Tests)
```bash
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined \
  -Iforgebox-android/app/src/main/cpp \
  forgebox-android/app/src/main/cpp/engine/Materials.cpp \
  forgebox-android/app/src/main/cpp/engine/PhysicsWorld.cpp \
  forgebox-android/app/src/main/cpp/tests/PhysicsTests.cpp \
  -o /tmp/forgebox_tests && /tmp/forgebox_tests
```
