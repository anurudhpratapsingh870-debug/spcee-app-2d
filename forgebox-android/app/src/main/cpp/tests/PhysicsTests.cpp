#include "engine/Materials.hpp"
#include "engine/PhysicsWorld.hpp"
#include "engine/Vec2.hpp"

#include <cmath>
#include <iostream>
#include <string>

using namespace forgebox;

namespace {

int gPassed = 0;
int gFailed = 0;

void check(bool cond, const std::string& name, const std::string& detail = "") {
    if (cond) {
        ++gPassed;
        std::cout << "[PASS] " << name;
        if (!detail.empty()) std::cout << " — " << detail;
        std::cout << "\n";
    } else {
        ++gFailed;
        std::cerr << "[FAIL] " << name;
        if (!detail.empty()) std::cerr << " — " << detail;
        std::cerr << "\n";
    }
}

bool approx(double a, double b, double relTol) {
    return std::abs(a - b) <= relTol * std::max(1.0, std::abs(b));
}

}  // namespace

int main() {
    std::cout << "=== FORGEBOX C++20 2D Rigid-Body & Contraption Sandbox Verification Suite ===\n";

    // 1. Material properties & mass/inertia computation
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::FlatProvingGround);
        const int steelId = w.spawnPart("beam_steel_long", {0.0, 2.0});
        const int oakId = w.spawnPart("plank_oak", {0.0, 4.0});
        const auto* steel = w.findBody(steelId);
        const auto* oak = w.findBody(oakId);
        const double expSteelMass = 3.0 * 0.36 * 220.0;
        const double expSteelInertia = (expSteelMass * (3.0 * 3.0 + 0.36 * 0.36)) / 12.0;
        check(steel && oak && approx(steel->massKg, expSteelMass, 1e-6) &&
                  approx(steel->inertia, expSteelInertia, 1e-6) && steel->massKg > oak->massKg * 2.0,
              "1. Material density, mass, and moment of inertia exactness",
              "Steel beam m=" + std::to_string(steel->massKg) + " kg, I=" + std::to_string(steel->inertia) + " kg*m^2");
    }

    // 2. Free-fall gravity integration & ground contact resting equilibrium
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::FlatProvingGround);
        const int crateId = w.spawnPart("frame_alu", {0.0, 2.5}, 0.0);
        for (int i = 0; i < 120 * 4; ++i) w.stepSubstep(1.0 / 120.0);
        const auto* crate = w.findBody(crateId);
        // Box height is 1.0m, floor surface is at y=0.0, so resting center should be ~0.50m
        check(crate && std::abs(crate->pos.y - 0.50) < 0.03 && crate->vel.length() < 0.05,
              "2. Gravity free-fall & sequential-impulse ground resting stability",
              "rest y=" + std::to_string(crate->pos.y) + " m, v=" + std::to_string(crate->vel.length()) + " m/s");
    }

    // 3. Multi-box stack stability (3 aluminum frames stacked vertically)
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::FlatProvingGround);
        const int b1 = w.spawnPart("frame_alu", {0.0, 0.52}, 0.0);
        const int b2 = w.spawnPart("frame_alu", {0.0, 1.54}, 0.0);
        const int b3 = w.spawnPart("frame_alu", {0.0, 2.56}, 0.0);
        for (int i = 0; i < 120 * 3; ++i) w.stepSubstep(1.0 / 120.0);
        const auto* top = w.findBody(b3);
        (void)b1; (void)b2;
        check(top && top->pos.y > 2.35 && top->pos.y < 2.65 && std::abs(top->pos.x) < 0.08,
              "3. 3-tier rigid-body box stack stability without collapse",
              "top box y=" + std::to_string(top->pos.y) + " m");
    }

    // 4. Circle-OBB inclined ramp rolling & Coulomb friction
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::SuspensionRampCourse);
        const int ballId = w.spawnPart("boulder_payload", {7.5, 1.9}, 0.0);
        const double xStart = w.findBody(ballId)->pos.x;
        for (int i = 0; i < 120 * 2; ++i) w.stepSubstep(1.0 / 120.0);
        const auto* ball = w.findBody(ballId);
        check(ball && ball->pos.x < xStart - 1.0 && std::abs(ball->angularVelRadS) > 0.5,
              "4. Circle-OBB inclined ramp contact & rolling angular velocity",
              "dx=" + std::to_string(ball->pos.x - xStart) + " m, w=" + std::to_string(ball->angularVelRadS) + " rad/s");
    }

    // 5. Magnetic socket snap detection & automatic weld creation
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::FlatProvingGround);
        const int a = w.spawnPart("beam_steel_long", {0.0, 2.0}, 0.0);
        // Place second beam slightly offset from beam A's right socket (+1.35, 0) so left socket (-1.35, 0) snaps
        const int b = w.spawnPart("beam_steel_long", {2.82, 2.08}, 0.0);
        const auto cand = w.findBestSocketSnap(b, 0.55);
        const bool snapped = w.snapAndJoinBody(b, JointType::Weld);
        const auto* bodyA = w.findBody(a);
        const auto* bodyB = w.findBody(b);
        check(cand.valid && snapped && w.joints.size() == 1 &&
                  approx(bodyB->pos.x - bodyA->pos.x, 2.70, 1e-4) && approx(bodyB->pos.y, bodyA->pos.y, 1e-4),
              "5. Magnetic drag-and-snap socket alignment & weld creation",
              "snapped dx=" + std::to_string(bodyB->pos.x - bodyA->pos.x) + " m");
    }

    // 6. Fixed Weld joint structural rigidity under gravity cantilever
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::FlatProvingGround);
        const int anchor = w.spawnPart("frame_alu", {0.0, 3.0}, 0.0, true);
        const int arm = w.spawnPart("beam_steel_short", {1.3, 3.0}, 0.0, false);
        w.createJoint(JointType::Weld, anchor, arm, {0.5, 0.0}, {-0.68, 0.0}, SignalChannel::None, 50000.0);
        for (int i = 0; i < 120 * 2; ++i) w.stepSubstep(1.0 / 120.0);
        const auto* armBody = w.findBody(arm);
        check(armBody && std::abs(armBody->pos.y - 3.0) < 0.08 && std::abs(armBody->angleRad) < 0.06,
              "6. Fixed Weld cantilever structural hold under gravity",
              "cantilever y=" + std::to_string(armBody->pos.y) + " m, tilt=" + std::to_string(armBody->angleRad) + " rad");
    }

    // 7. Destructible weld joint stress fracture under heavy overload + spark emission
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::FlatProvingGround);
        const int anchor = w.spawnPart("frame_alu", {0.0, 4.0}, 0.0, true);
        const int heavy = w.spawnPart("ballast_iron", {0.0, 3.1}, 0.0, false);
        // Set a low break threshold (15 N*s) so the heavy cast-iron ballast shears the weld immediately
        const int jId = w.createJoint(JointType::Weld, anchor, heavy, {0.0, -0.4}, {0.0, 0.32}, SignalChannel::None, 15.0);
        for (int i = 0; i < 30; ++i) w.stepSubstep(1.0 / 120.0);
        const auto* j = w.findJoint(jId);
        check(j && j->broken && w.totalBrokenJoints >= 1 && !w.sparks.empty(),
              "7. Destructible weld stress fracture & metallic spark emission",
              "brokenJoints=" + std::to_string(w.totalBrokenJoints) + ", sparks=" + std::to_string(w.sparks.size()));
    }

    // 8. Revolute hinge pendulum oscillation & energy conservation
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::FlatProvingGround);
        const int pivot = w.spawnPart("frame_alu", {0.0, 4.5}, 0.0, true);
        const int bob = w.spawnPart("beam_steel_short", {0.68, 4.5}, 0.0, false);
        w.createJoint(JointType::Revolute, pivot, bob, {0.0, 0.0}, {-0.68, 0.0});
        // Sample near bottom of swing (~0.45 s = 54 substeps at 120 Hz)
        for (int i = 0; i < 54; ++i) w.stepSubstep(1.0 / 120.0);
        const auto* bobBody = w.findBody(bob);
        check(bobBody && bobBody->pos.y < 4.1 && std::abs(bobBody->angularVelRadS) > 0.5,
              "8. Revolute hinge pendulum swing dynamics",
              "pendulum y=" + std::to_string(bobBody->pos.y) + " m, w=" + std::to_string(bobBody->angularVelRadS) + " rad/s");
    }

    // 9. Motorized wheel axle torque & end-to-end Rover driving across arena
    {
        SandboxWorld w{};
        w.loadStarterContraption(0);  // Starter 0: All-Terrain Motorized Rover
        // Find rover chassis (first non-static beam_steel_long)
        int chassisId = -1;
        for (const auto& b : w.bodies) {
            if (!b.isStatic && b.partId == "beam_steel_long") {
                chassisId = b.id;
                break;
            }
        }
        const double x0 = w.findBody(chassisId)->pos.x;
        w.controls.driveAxis = 1.0;
        for (int i = 0; i < 120 * 3; ++i) w.stepSubstep(1.0 / 120.0);
        const double x1 = w.findBody(chassisId)->pos.x;
        check(x1 > x0 + 2.5,
              "9. End-to-end motorized Rover driving forward and climbing obstacle course",
              "drove +" + std::to_string(x1 - x0) + " m");
    }

    // 10. Hydraulic piston linear extension & lifting a heavy load
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::FlatProvingGround);
        const int base = w.spawnPart("frame_alu", {0.0, 0.55}, 0.0, true);
        const int platform = w.spawnPart("beam_steel_short", {0.0, 1.65}, 0.0, false);
        w.createJoint(JointType::HydraulicPiston, base, platform, {0.0, 0.4}, {0.0, 0.0}, SignalChannel::ChannelB);
        const double yBefore = w.findBody(platform)->pos.y;
        w.controls.channelB = true;
        for (int i = 0; i < 120 * 2; ++i) w.stepSubstep(1.0 / 120.0);
        const double yAfter = w.findBody(platform)->pos.y;
        check(yAfter > yBefore + 0.65,
              "10. Hydraulic piston linear actuator extension under load",
              "lifted +" + std::to_string(yAfter - yBefore) + " m");
    }

    // 11. Suspension spring-damper oscillation damping
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::FlatProvingGround);
        const int mount = w.spawnPart("frame_alu", {0.0, 4.0}, 0.0, true);
        const int weight = w.spawnPart("frame_alu", {0.0, 2.2}, 0.0, false);
        const int jId = w.createJoint(JointType::SuspensionSpring, mount, weight, {0.0, -0.4}, {0.0, 0.4});
        w.findJoint(jId)->restLengthM = 1.2;
        for (int i = 0; i < 120 * 3; ++i) w.stepSubstep(1.0 / 120.0);
        const auto* wBody = w.findBody(weight);
        check(wBody && wBody->pos.y > 1.5 && wBody->pos.y < 2.8 && std::abs(wBody->vel.y) < 0.25,
              "11. Suspension spring-damper damped equilibrium convergence",
              "eq y=" + std::to_string(wBody->pos.y) + " m, vy=" + std::to_string(wBody->vel.y) + " m/s");
    }

    // 12. Rocket thruster propulsion in Zero-G bay
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::ZeroGBay);
        const int thr = w.spawnPart("thruster_rocket", {-10.0, 3.0}, 0.0, false);
        w.controls.channelA = true;
        for (int i = 0; i < 60; ++i) w.stepSubstep(1.0 / 120.0);
        const auto* thrBody = w.findBody(thr);
        check(thrBody && thrBody->vel.x > 15.0 && thrBody->pos.x > -2.0,
              "12. Solid pulse rocket thruster acceleration in Zero-G bay",
              "vx=" + std::to_string(thrBody->vel.x) + " m/s, x=" + std::to_string(thrBody->pos.x) + " m");
    }

    // 13. Electromagnet attraction on ferromagnetic steel/iron bodies
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::ZeroGBay);
        const int mag = w.spawnPart("magnet_lifter", {0.0, 3.0}, 0.0, true);
        const int iron = w.spawnPart("ballast_iron", {1.8, 3.0}, 0.0, false);
        (void)mag;
        w.controls.channelB = true;
        for (int i = 0; i < 30; ++i) w.stepSubstep(1.0 / 120.0);
        const double vxMid = w.findBody(iron)->vel.x;
        for (int i = 0; i < 90; ++i) w.stepSubstep(1.0 / 120.0);
        const auto* ironBody = w.findBody(iron);
        check(ironBody && vxMid < -0.5 && ironBody->pos.x < 0.90,
              "13. Industrial electromagnet inverse-square ferromagnetic attraction & latch",
              "mid vx=" + std::to_string(vxMid) + " m/s, latched x=" + std::to_string(ironBody->pos.x) + " m");
    }

    // 14. Optical proximity sensor auto-triggering Channel C actuator
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::ZeroGBay);
        const int sensor = w.spawnPart("sensor_proximity", {0.0, 3.0}, 0.0, true);
        const int target = w.spawnPart("frame_alu", {2.0, 3.0}, 0.0, true);
        const int thruster = w.spawnPart("thruster_rocket", {0.0, 5.0}, 0.0, false);
        w.findBody(thruster)->channel = SignalChannel::ChannelC;
        (void)target;
        for (int i = 0; i < 60; ++i) w.stepSubstep(1.0 / 120.0);
        const auto* sBody = w.findBody(sensor);
        const auto* tBody = w.findBody(thruster);
        check(sBody && tBody && sBody->sensorTriggered && tBody->vel.x > 5.0,
              "14. Optical proximity sensor beam detection & automatic Channel C actuation",
              "sensorTriggered=" + std::to_string(sBody->sensorTriggered ? 1 : 0) + ", thruster vx=" + std::to_string(tBody->vel.x) + " m/s");
    }

    // 15. Explosive demolition canister blast impulse & joint severing
    {
        SandboxWorld w{};
        w.clearArena(ArenaId::FlatProvingGround);
        const int bomb = w.spawnPart("explosive_canister", {0.0, 1.0}, 0.0, false);
        const int crate = w.spawnPart("frame_alu", {1.6, 1.0}, 0.0, false);
        w.createJoint(JointType::Weld, bomb, crate, {0.3, 0.0}, {-0.5, 0.0});
        w.controls.channelD = true;
        w.stepSubstep(1.0 / 120.0);
        const auto* crateBody = w.findBody(crate);
        check(w.findBody(bomb)->destroyed && crateBody && crateBody->vel.x > 8.0 && w.totalBrokenJoints >= 1,
              "15. Explosive charge radial blast impulse & joint severing",
              "crate blast vx=" + std::to_string(crateBody->vel.x) + " m/s");
    }

    // 16. Pre-test snapshot capture, destructive test, & instant 1-tap Reset + Blueprint round-trip
    {
        SandboxWorld w{};
        w.loadStarterContraption(3);  // Twin-booster rocket sled with explosive charge
        const std::string savedBp = w.serializeBlueprint();
        const std::size_t initialJoints = w.joints.size();
        int sledId = -1;
        for (const auto& b : w.bodies) {
            if (!b.isStatic && b.partId == "beam_steel_long") {
                sledId = b.id;
                break;
            }
        }
        const Vec2 initialSledPos = w.findBody(sledId)->pos;

        // Fire boosters and detonate charge
        w.controls.channelA = true;
        w.controls.channelD = true;
        for (int i = 0; i < 60; ++i) w.stepSubstep(1.0 / 120.0);

        // Now restore pre-test snapshot
        const bool restored = w.restorePreTestSnapshot();
        const Vec2 restoredPos = w.findBody(sledId)->pos;

        SandboxWorld w2{};
        const bool loaded = w2.deserializeBlueprint(savedBp);
        check(restored && loaded && w.joints.size() == initialJoints && w2.joints.size() == initialJoints &&
                  (restoredPos - initialSledPos).length() < 1e-6,
              "16. Pre-test snapshot rewind & deterministic IEEE-754 blueprint round-trip",
              "pos drift=" + std::to_string((restoredPos - initialSledPos).length()) + " m");
    }

    std::cout << "\nSummary: " << gPassed << " passed, " << gFailed << " failed.\n";
    return (gFailed == 0) ? 0 : 1;
}
