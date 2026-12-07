#include "engine/Atmosphere.hpp"
#include "engine/Constants.hpp"
#include "engine/Missions.hpp"
#include "engine/Orbit.hpp"
#include "engine/Parts.hpp"
#include "engine/PhysicsEngine.hpp"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

using namespace orbital;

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
    std::cout << "=== ORBITAL C++20 Aerospace Physics & End-to-End Flight Verification Suite ===\n";

    const auto& terra = getBody(BodyId::Terra);

    // 1. Circular orbit stability (full orbital period RK4)
    {
        PhysicsWorld w{};
        MissionRuntime m{};
        initializeMissionWorld(w, m, MissionId::OrbitalManeuvers);
        w.autopilot = AutopilotMode::Off;
        w.craft.engineActive = false;
        const auto ep0 = getBodyStateAtTime(BodyId::Terra, 0.0);
        const auto el0 = computeOrbitalElements(w.craft.pos - ep0.pos, w.craft.vel - ep0.vel, terra.mu, terra.radiusM, BodyId::Terra);
        const double r0 = el0.radiusM;
        const double dt = 0.5;
        const int steps = static_cast<int>(std::round(el0.periodS / dt));
        double maxRadialDrift = 0.0;
        for (int i = 0; i < steps; ++i) {
            w.stepFixed(dt, ControlInput{});
            const auto ep = getBodyStateAtTime(BodyId::Terra, w.simTimeS);
            maxRadialDrift = std::max(maxRadialDrift, std::abs((w.craft.pos - ep.pos).length() - r0));
        }
        check(maxRadialDrift < 1.0, "1. Circular orbit stability (full period RK4)",
              "max radial drift = " + std::to_string(maxRadialDrift) + " m over " + std::to_string(el0.periodS) + " s");
    }

    // 2. Elliptical orbit Keplerian elements & Kepler 3rd Law period
    {
        const double rp = terra.radiusM + 120'000.0;
        const double ra = terra.radiusM + 520'000.0;
        const double aExp = 0.5 * (rp + ra);
        const double eExp = (ra - rp) / (ra + rp);
        const double vp = std::sqrt(terra.mu * (2.0 / rp - 1.0 / aExp));
        const double periodExp = kTwoPi * std::sqrt((aExp * aExp * aExp) / terra.mu);
        const auto el = computeOrbitalElements({rp, 0.0}, {0.0, vp}, terra.mu, terra.radiusM, BodyId::Terra);
        check(approx(el.eccentricity, eExp, 1e-6) && approx(el.semiMajorAxisM, aExp, 1e-6) &&
                  approx(el.periodS, periodExp, 1e-6) && approx(el.apoapsisAltM, 520'000.0, 1e-5) &&
                  el.trajectoryType == TrajectoryType::Elliptical,
              "2. Elliptical orbit elements & Kepler 3rd Law period",
              "e=" + std::to_string(el.eccentricity) + ", T=" + std::to_string(el.periodS) + " s");
    }

    // 3 & 4. Conservation of specific orbital energy & specific angular momentum
    {
        PhysicsWorld w{};
        MissionRuntime m{};
        initializeMissionWorld(w, m, MissionId::OrbitalManeuvers);
        w.autopilot = AutopilotMode::Off;
        const auto ep0 = getBodyStateAtTime(BodyId::Terra, 0.0);
        const double rp = terra.radiusM + 150'000.0;
        const double ra = terra.radiusM + 600'000.0;
        const double a = 0.5 * (rp + ra);
        const double vp = std::sqrt(terra.mu * (2.0 / rp - 1.0 / a));
        w.craft.pos = ep0.pos + Vec2{rp, 0.0};
        w.craft.vel = ep0.vel + Vec2{0.0, vp};
        const auto el0 = computeOrbitalElements(w.craft.pos - ep0.pos, w.craft.vel - ep0.vel, terra.mu, terra.radiusM, BodyId::Terra);
        const double dt = 0.5;
        const int steps = static_cast<int>(std::round(el0.periodS / dt));
        double maxE = 0.0, maxH = 0.0;
        for (int i = 0; i < steps; ++i) {
            w.stepFixed(dt, ControlInput{});
            const auto ep = getBodyStateAtTime(BodyId::Terra, w.simTimeS);
            const auto el = computeOrbitalElements(w.craft.pos - ep.pos, w.craft.vel - ep.vel, terra.mu, terra.radiusM, BodyId::Terra);
            maxE = std::max(maxE, std::abs(el.specificEnergy - el0.specificEnergy) / std::abs(el0.specificEnergy));
            maxH = std::max(maxH, std::abs(el.specificAngularMomentum - el0.specificAngularMomentum) / std::abs(el0.specificAngularMomentum));
        }
        check(maxE < 1e-5, "3. Conservation of specific orbital energy", "max rel err = " + std::to_string(maxE));
        check(maxH < 1e-5, "4. Conservation of specific angular momentum", "max rel err = " + std::to_string(maxH));
    }

    // 5. Escape velocity & hyperbolic trajectory
    {
        const double r = terra.radiusM + 150'000.0;
        const double vEsc = std::sqrt(2.0 * terra.mu / r);
        const auto elHyp = computeOrbitalElements({r, 0.0}, {0.0, vEsc * 1.08}, terra.mu, terra.radiusM, BodyId::Terra);
        check(approx(elHyp.escapeVelocityMs, vEsc, 1e-9) &&
                  elHyp.trajectoryType == TrajectoryType::Hyperbolic &&
                  elHyp.specificEnergy > 0.0 && elHyp.eccentricity > 1.0,
              "5. Escape velocity & hyperbolic trajectory",
              "v_esc=" + std::to_string(vEsc) + " m/s, e=" + std::to_string(elHyp.eccentricity));
    }

    // 6. Hohmann & Bi-Elliptic analytical transfers
    {
        const double r1 = terra.radiusM + 150'000.0;
        const double r2 = terra.radiusM + 450'000.0;
        const auto h = computeHohmannTransfer(r1, r2, terra.mu);
        const auto bi = computeBiEllipticTransfer(r1, r1 * 18.0, r1 * 45.0, terra.mu);
        const auto hLarge = computeHohmannTransfer(r1, r1 * 18.0, terra.mu);
        // Theoretical aerospace fact: Bi-elliptic beats Hohmann when r2/r1 > 11.94!
        check(h.deltaV1Ms > 0.0 && h.deltaV2Ms > 0.0 && approx(h.totalDeltaVMs, h.deltaV1Ms + h.deltaV2Ms, 1e-9) &&
                  bi.totalDeltaVMs < hLarge.totalDeltaVMs,
              "6. Hohmann & Bi-Elliptic transfer optimality (r2/r1 > 11.94)",
              "Hohmann dv=" + std::to_string(h.totalDeltaVMs) + " m/s; Bi-elliptic beats Hohmann at 18x");
    }

    // 7. Tsiolkovsky rocket equation exactness + finite-burn RK4 mass integration verification
    {
        const std::vector<std::string> stack{"capsule_mk1", "tank_small", "engine_vacuum"};
        const auto parts = instantiatePartsFromIds(stack);
        const auto summary = analyzePartStack(parts);
        const double expectedDv = 385.0 * kStandardGravity * std::log(4250.0 / 1650.0);

        // Now perform an actual finite burn in zero-g deep space using coupled RK4 and verify achieved dv!
        PhysicsWorld w{};
        MissionRuntime m{};
        initializeMissionWorld(w, m, MissionId::OrbitalManeuvers, &stack);
        w.craft.pos = {1.0e11, 0.0};  // Far from all bodies (negligible gravity)
        w.craft.vel = {0.0, 0.0};
        w.craft.angleRad = 0.0;
        w.craft.throttle = 1.0;
        w.craft.engineActive = true;
        w.autopilot = AutopilotMode::Off;
        w.recalculateCraftProperties();
        for (int i = 0; i < 60 * 160; ++i) {
            w.stepFixed(1.0 / 60.0, ControlInput{});
            if (w.craft.thrustN < 1.0 && i > 10) break;
        }
        const double achievedDv = w.craft.vel.x;
        check(approx(summary.totalDeltaVVacMs, expectedDv, 1e-6) && approx(achievedDv, expectedDv, 2e-3),
              "7. Tsiolkovsky equation & finite-burn RK4 mass integration",
              "analytic=" + std::to_string(expectedDv) + " m/s, RK4 burn=" + std::to_string(achievedDv) + " m/s");
    }

    // 8. Propellant depletion, SRB non-throttleable burn, & empty-tank engine cutoff
    {
        PhysicsWorld w{};
        MissionRuntime m{};
        const std::vector<std::string> srbStack{"capsule_mk1", "engine_srb"};
        initializeMissionWorld(w, m, MissionId::OrbitalManeuvers, &srbStack);
        w.autopilot = AutopilotMode::Off;
        w.craft.throttle = 1.0;
        w.craft.engineActive = true;
        w.stepFixed(0.1, ControlInput{});
        // Try cutting throttle on solid booster — real SRB CANNOT be throttled down once ignited!
        w.craft.throttle = 0.0;
        w.craft.engineActive = false;
        w.stepFixed(0.1, ControlInput{});
        const bool srbStillBurning = w.craft.thrustN > 100'000.0;
        for (int i = 0; i < 800; ++i) w.stepFixed(0.1, ControlInput{});
        const bool srbBurnedOut = (w.craft.thrustN == 0.0 && approx(w.craft.massKg, 1900.0, 1e-3));
        check(srbStillBurning && srbBurnedOut,
              "8. Solid booster non-throttleable burn & empty-tank cutoff",
              "mass_final=" + std::to_string(w.craft.massKg) + " kg");
    }

    // 9. Planetary rotation velocity & co-rotating atmosphere
    {
        PhysicsWorld w{};
        MissionRuntime m{};
        initializeMissionWorld(w, m, MissionId::BasicSpaceflight);
        const auto ep0 = getBodyStateAtTime(BodyId::Terra, 0.0);
        const Vec2 rel0 = w.craft.pos - ep0.pos;
        const Vec2 expectedPadVel = computeSurfaceVelocity(terra, rel0);
        const auto tel0 = w.buildTelemetry(60.0, 0.1);
        // Advance 20 seconds on the pad — rocket must rotate seamlessly with Terra & feel 0 m/s wind!
        for (int i = 0; i < 200; ++i) w.stepFixed(0.1, ControlInput{});
        const auto telAfter = w.buildTelemetry(60.0, 0.1);
        check(expectedPadVel.length() > 150.0 && tel0.atmosphere.dynamicPressurePa < 1e-6 &&
                  telAfter.atmosphere.dynamicPressurePa < 1e-6 && telAfter.landed,
              "9. Planetary co-rotation & zero-wind launchpad",
              "surface_v=" + std::to_string(expectedPadVel.length()) + " m/s, pad q=" + std::to_string(telAfter.atmosphere.dynamicPressurePa) + " Pa");
    }

    // 10. Atmospheric drag, Mach wave drag, directional heat shield, & hypersonic chute safety
    {
        const Vec2 vSub{220.0, 0.0}, vTrans{375.0, 0.0}, vEntry{2300.0, 0.0};
        const auto aeroSub = computeAerodynamicForces(terra, 8'000.0, vSub, 0.0, 0.25, 4.5, ParachuteState::Stowed, 220.0, true);
        const auto aeroTrans = computeAerodynamicForces(terra, 8'000.0, vTrans, 0.0, 0.25, 4.5, ParachuteState::Stowed, 220.0, true);
        const double cdRatio = (aeroTrans.dragForceN.length() / aeroTrans.telemetry.dynamicPressurePa) /
                               (aeroSub.dragForceN.length() / aeroSub.telemetry.dynamicPressurePa);
        const auto aeroEntry = computeAerodynamicForces(terra, 30'000.0, vEntry, kPi, 0.25, 4.5, ParachuteState::Stowed, 220.0, true);
        const auto tShielded = updateThermalState(300.0, aeroEntry.telemetry, vEntry, kPi, true, 1.0);
        const auto tUnshielded = updateThermalState(300.0, aeroEntry.telemetry, vEntry, 0.0, true, 1.0);

        PhysicsWorld wChute{};
        MissionRuntime mChute{};
        initializeMissionWorld(wChute, mChute, MissionId::AtmosphericReentry);
        wChute.craft.dynamicPressurePa = 60'000.0;
        wChute.deployParachute();
        const bool shreddedAtHighQ = (wChute.craft.parachuteState == ParachuteState::Cut);

        check(cdRatio > 1.25 && tShielded.shieldAligned && tShielded.temperatureK < tUnshielded.temperatureK && shreddedAtHighQ,
              "10. Transonic wave drag, directional heat shield & hypersonic chute interlock",
              "transonic Cd boost=" + std::to_string(cdRatio) + "x");
    }

    // 11. Stage separation mass drop & ballistic debris
    {
        PhysicsWorld w{};
        MissionRuntime m{};
        initializeMissionWorld(w, m, MissionId::AchieveOrbit);
        const double mBefore = w.craft.massKg;
        const int stBefore = w.craft.currentStage;
        const bool ok = w.triggerStageSeparation();
        check(ok && w.craft.currentStage == stBefore - 1 && w.craft.massKg < mBefore * 0.5 && w.debris.size() == 1,
              "11. Stage separation mass drop & ballistic debris",
              "m " + std::to_string(mBefore) + " -> " + std::to_string(w.craft.massKg) + " kg");
    }

    // 12. Surface collision: safe touchdown vs fatal crash
    {
        PhysicsWorld wSafe{}, wCrash{};
        MissionRuntime m{};
        const auto ep = getBodyStateAtTime(BodyId::Terra, 0.0);
        const Vec2 rel{0.0, terra.radiusM + 10.0};
        const Vec2 surfV = computeSurfaceVelocity(terra, rel);

        initializeMissionWorld(wSafe, m, MissionId::AtmosphericReentry);
        wSafe.craft.landedBodyId.reset();
        wSafe.craft.pos = ep.pos + rel;
        wSafe.craft.vel = ep.vel + surfV + Vec2{0.0, -3.0};
        wSafe.craft.angleRad = kPi * 0.5;
        wSafe.craft.parachuteState = ParachuteState::Deployed;
        wSafe.craft.parachuteDeployFrac = 1.0;
        wSafe.autopilot = AutopilotMode::Off;
        for (int i = 0; i < 400 && !wSafe.craft.landedBodyId.has_value() && !wSafe.craft.destroyed; ++i)
            wSafe.stepFixed(0.02, ControlInput{});

        initializeMissionWorld(wCrash, m, MissionId::AtmosphericReentry);
        wCrash.craft.landedBodyId.reset();
        wCrash.craft.pos = ep.pos + rel;
        wCrash.craft.vel = ep.vel + surfV + Vec2{0.0, -70.0};
        wCrash.craft.angleRad = kPi * 0.5;
        wCrash.autopilot = AutopilotMode::Off;
        for (int i = 0; i < 200 && !wCrash.craft.destroyed; ++i)
            wCrash.stepFixed(0.02, ControlInput{});

        check(wSafe.craft.landedBodyId == BodyId::Terra && !wSafe.craft.destroyed && wCrash.craft.destroyed,
              "12. Surface collision: safe parachute touchdown vs fatal impact");
    }

    // 13. Full End-to-End AutoDock flight (Mission 5: Space Station Docking!)
    {
        PhysicsWorld w{};
        MissionRuntime m{};
        initializeMissionWorld(w, m, MissionId::SpaceStationDocking);
        w.autopilot = AutopilotMode::AutoDock;
        for (int i = 0; i < 60 * 180 && !w.craft.dockedToStation && !w.craft.destroyed; ++i) {
            w.stepFixed(1.0 / 60.0, ControlInput{});
            evaluateMission(w, m);
        }
        check(w.craft.dockedToStation && m.status == 1,
              "13. End-to-end AutoDock flight to Orbital Station Alpha (Mission 5)",
              "docked in " + std::to_string(w.metS) + " s");
    }

    // 14. Full End-to-End Launch-to-Orbit (Mission 2: Achieve Orbit from Terra launchpad!)
    {
        PhysicsWorld w{};
        MissionRuntime m{};
        initializeMissionWorld(w, m, MissionId::AchieveOrbit);
        w.autopilot = AutopilotMode::AutoOrbit;
        for (int i = 0; i < 60 * 900 && m.status == 0 && !w.craft.destroyed; ++i) {
            w.stepFixed(1.0 / 60.0, ControlInput{});
            evaluateMission(w, m);
        }
        const auto tel = w.buildTelemetry(60.0, 0.1);
        check(m.status == 1 && !w.craft.destroyed && tel.orbit.periapsisAltM >= 95'000.0 && tel.orbit.eccentricity < 0.15,
              "14. End-to-end launch-to-orbit from Terra pad (Mission 2)",
              "Ap=" + std::to_string(tel.orbit.apoapsisAltM / 1000.0) + " km, Pe=" +
              std::to_string(tel.orbit.periapsisAltM / 1000.0) + " km, e=" + std::to_string(tel.orbit.eccentricity));
    }

    // 15. Full End-to-End Atmospheric Re-entry & Parachute Recovery (Mission 6!)
    {
        PhysicsWorld w{};
        MissionRuntime m{};
        initializeMissionWorld(w, m, MissionId::AtmosphericReentry);
        // Step 1: Deorbit retrograde burn until Pe < 20 km
        w.autopilot = AutopilotMode::Retrograde;
        for (int i = 0; i < 60 * 60; ++i) {
            const auto ep = getBodyStateAtTime(BodyId::Terra, w.simTimeS);
            const auto orb = computeOrbitalElements(w.craft.pos - ep.pos, w.craft.vel - ep.vel, terra.mu, terra.radiusM, BodyId::Terra);
            if (orb.periapsisAltM > 20'000.0) {
                const double retroAng = normalizeAngle(std::atan2((w.craft.vel - ep.vel).y, (w.craft.vel - ep.vel).x) + kPi);
                const bool aligned = std::abs(normalizeAngle(retroAng - w.craft.angleRad)) < 0.25;
                w.craft.throttle = aligned ? 0.6 : 0.0;
                w.craft.engineActive = aligned;
            } else {
                w.craft.throttle = 0.0;
                w.craft.engineActive = false;
                break;
            }
            w.stepFixed(1.0 / 60.0, ControlInput{});
            evaluateMission(w, m);
        }
        // Step 2: Hold heat shield retrograde through atmospheric peak heating, deploy drogue below 10 km & q < 18 kPa
        double peakTemp = 0.0;
        for (int i = 0; i < 60 * 1400 && !w.craft.landedBodyId.has_value() && !w.craft.destroyed; ++i) {
            const auto tel = w.buildTelemetry(60.0, 0.1);
            peakTemp = std::max(peakTemp, tel.temperatureK);
            if (tel.orbit.altitudeM < 10'000.0 && tel.atmosphere.dynamicPressurePa < 18'000.0 &&
                w.craft.parachuteState == ParachuteState::Stowed) {
                w.deployParachute();
            }
            w.stepFixed(1.0 / 60.0, ControlInput{});
            evaluateMission(w, m);
        }
        check(m.status == 1 && w.craft.landedBodyId == BodyId::Terra && !w.craft.destroyed && peakTemp > 400.0,
              "15. End-to-end orbital deorbit, re-entry heating & parachute landing (Mission 6)",
              "peak T=" + std::to_string(peakTemp) + " K, landed in " + std::to_string(w.metS) + " s");
    }

    // 16. Full End-to-End Closed-Loop Maneuver Node Hohmann Transfer (Mission 3)
    {
        PhysicsWorld w{};
        MissionRuntime m{};
        initializeMissionWorld(w, m, MissionId::OrbitalManeuvers);
        const double r1 = terra.radiusM + 150'000.0;
        const double r2 = terra.radiusM + 460'000.0;
        const auto h = computeHohmannTransfer(r1, r2, terra.mu);
        w.maneuverNode = {true, w.simTimeS + 30.0, h.deltaV1Ms, 0.0, BodyId::Terra, false, {}};
        w.autopilot = AutopilotMode::Maneuver;

        for (int i = 0; i < 60 * 140 && w.maneuverNode.active && !w.craft.destroyed; ++i) {
            w.stepFixed(1.0 / 60.0, ControlInput{});
        }
        const auto telAfterBurn1 = w.buildTelemetry(60.0, 0.1);
        check(!w.maneuverNode.active && std::abs(telAfterBurn1.orbit.apoapsisAltM - 460'000.0) < 12'000.0,
              "16. Closed-loop Maneuver Node Hohmann burn accuracy",
              "target Ap=460 km, achieved Ap=" + std::to_string(telAfterBurn1.orbit.apoapsisAltM / 1000.0) + " km");
    }

    // 17. N-Body Gravity Perturbations & Gravitational Slingshot (Heliocentric Energy Gain)
    {
        const auto& helios = getBody(BodyId::Helios);
        const auto jEp0 = getBodyStateAtTime(BodyId::Jove, 0.0);
        // Set up a prograde trailing hyperbolic flyby behind Jove to harvest orbital momentum!
        const Vec2 jDir = jEp0.vel.normalized();
        const Vec2 jRad = jEp0.pos.normalized();
        Vec2 pos = jEp0.pos - jDir * 28'000'000.0 - jRad * 14'000'000.0;
        Vec2 vel = jEp0.vel + jDir * 2400.0 + jRad * 3200.0;
        const auto eBefore = computeOrbitalElements(pos, vel, helios.mu, helios.radiusM, BodyId::Helios);
        const auto pred = predictTrajectoryRK4(pos, vel, 0.0, 26'000.0, 260, true);
        const Vec2 endPos = pred.points.back().worldPos;
        const Vec2 prevPos = pred.points[pred.points.size() - 2].worldPos;
        const double stepDt = pred.points.back().timeS - pred.points[pred.points.size() - 2].timeS;
        const Vec2 endVel = (endPos - prevPos) / stepDt;
        const auto eAfter = computeOrbitalElements(endPos, endVel, helios.mu, helios.radiusM, BodyId::Helios);
        check(eAfter.specificEnergy > eBefore.specificEnergy + 1.0e5 && !pred.impactBodyId.has_value(),
              "17. N-body gravitational slingshot heliocentric energy gain (Jove flyby)",
              "dE = +" + std::to_string((eAfter.specificEnergy - eBefore.specificEnergy) / 1e6) + " MJ/kg");
    }

    // 18. Adaptive RKF45 Accuracy at High Time-Warp (100x)
    {
        PhysicsWorld w{};
        MissionRuntime m{};
        initializeMissionWorld(w, m, MissionId::OrbitalManeuvers);
        w.autopilot = AutopilotMode::Off;
        const auto ep0 = getBodyStateAtTime(BodyId::Terra, 0.0);
        const double rp = terra.radiusM + 110'000.0;
        const double ra = terra.radiusM + 1'400'000.0;
        const double a = 0.5 * (rp + ra);
        const double vp = std::sqrt(terra.mu * (2.0 / rp - 1.0 / a));
        w.craft.pos = ep0.pos + Vec2{rp, 0.0};
        w.craft.vel = ep0.vel + Vec2{0.0, vp};
        const auto el0 = computeOrbitalElements(w.craft.pos - ep0.pos, w.craft.vel - ep0.vel, terra.mu, terra.radiusM, BodyId::Terra);
        w.timeWarp = 100.0;
        for (int i = 0; i < 60 * 60; ++i) w.advanceFrame(1.0 / 60.0, ControlInput{});
        const auto epEnd = getBodyStateAtTime(BodyId::Terra, w.simTimeS);
        const auto elEnd = computeOrbitalElements(w.craft.pos - epEnd.pos, w.craft.vel - epEnd.vel, terra.mu, terra.radiusM, BodyId::Terra);
        const double relErr = std::abs(elEnd.specificEnergy - el0.specificEnergy) / std::abs(el0.specificEnergy);
        check(relErr < 1e-5 && w.simTimeS > 1000.0,
              "18. Adaptive RKF45 energy conservation under 100x time warp",
              "simTime=" + std::to_string(w.simTimeS) + " s, energy relErr=" + std::to_string(relErr));
    }

    // 19. Inverse-square solar irradiance & Hall-X ion electric propulsion power dependency
    {
        const double sTerra = solarIrradianceFactor(getBodyStateAtTime(BodyId::Terra, 0.0).pos);
        const double sAres = solarIrradianceFactor(getBodyStateAtTime(BodyId::Ares, 0.0).pos);
        const double sJove = solarIrradianceFactor(getBodyStateAtTime(BodyId::Jove, 0.0).pos);

        PhysicsWorld w{};
        MissionRuntime m{};
        const std::vector<std::string> ionStack{"capsule_mk1", "battery_pack", "engine_ion"};
        initializeMissionWorld(w, m, MissionId::OrbitalManeuvers, &ionStack);
        w.autopilot = AutopilotMode::Off;
        w.craft.throttle = 1.0;
        w.craft.engineActive = true;
        w.craft.batteryWh = 5.0;
        w.stepFixed(0.5, ControlInput{});
        const bool thrustWithPower = w.craft.thrustN > 5'000.0;
        w.craft.batteryWh = 0.0;
        w.stepFixed(0.5, ControlInput{});
        const bool cutoffWithoutPower = (w.craft.thrustN == 0.0);
        check(approx(sTerra, 1.0, 1e-6) && sAres < sTerra * 0.5 && sJove < sAres * 0.35 &&
                  thrustWithPower && cutoffWithoutPower,
              "19. Inverse-square solar irradiance & Hall-X ion power cutoff",
              "Irradiance Terra=" + std::to_string(sTerra) + ", Ares=" + std::to_string(sAres) + ", Jove=" + std::to_string(sJove));
    }

    // 20. Deterministic IEEE-754 save/load round-trip
    {
        PhysicsWorld w1{}, w2{};
        MissionRuntime m1{}, m2{};
        initializeMissionWorld(w1, m1, MissionId::AchieveOrbit);
        w1.autopilot = AutopilotMode::AutoOrbit;
        for (int i = 0; i < 60 * 30; ++i) w1.stepFixed(1.0 / 60.0, ControlInput{});
        evaluateMission(w1, m1);

        const std::string saved = serializeWorldState(w1, m1);
        const bool loaded = deserializeWorldState(saved, w2, m2);
        const bool exactMatch = loaded &&
            (w1.craft.pos - w2.craft.pos).length() < 1e-5 &&
            (w1.craft.vel - w2.craft.vel).length() < 1e-6 &&
            std::abs(w1.craft.massKg - w2.craft.massKg) < 1e-5 &&
            m1.objectiveMask == m2.objectiveMask &&
            w1.craft.parts.size() == w2.craft.parts.size();
        check(exactMatch, "20. Deterministic IEEE-754 save/load round-trip");
    }

    std::cout << "\nSummary: " << gPassed << " passed, " << gFailed << " failed.\n";
    return (gFailed == 0) ? 0 : 1;
}
