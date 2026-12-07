#include "PhysicsEngine.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace orbital {

namespace {

double getStageMaxThrustN(const SpacecraftState& craft, double atmFraction) noexcept {
    double thrust = 0.0;
    const double c = std::clamp(atmFraction, 0.0, 1.0);
    for (const auto& p : craft.parts) {
        if (p.stage != craft.currentStage) continue;
        const auto* def = findPartDef(p.partId);
        if (def && def->thrustVacN > 0.0) thrust += def->thrustVacN * (1.0 - c) + def->thrustSlN * c;
    }
    return thrust;
}

struct PropulsionStep {
    double thrustN{0.0};
    double fuelFlowKgS{0.0};
    double powerDrawW{0.0};
};

PropulsionStep evaluatePropulsion(SpacecraftState& craft, double atmRatio, double dt) noexcept {
    PropulsionStep out{};
    const double c = std::clamp(atmRatio, 0.0, 1.0);
    double totalLiquid = 0.0;
    for (const auto& p : craft.parts) {
        if (p.stage != craft.currentStage) continue;
        const auto* def = findPartDef(p.partId);
        if (def && def->fuelType == PropellantType::Liquid && p.fuelKg > 1e-4) totalLiquid += p.fuelKg;
    }

    for (auto& p : craft.parts) {
        if (p.stage != craft.currentStage) continue;
        const auto* def = findPartDef(p.partId);
        if (!def || def->thrustVacN <= 0.0) continue;
        const double maxT = def->thrustVacN * (1.0 - c) + def->thrustSlN * c;
        const double isp = def->ispVacS * (1.0 - c) + def->ispSlS * c;
        if (isp <= 1.0) continue;

        if (def->fuelType == PropellantType::Solid) {
            if (craft.engineActive && craft.throttle > 0.05 && p.fuelKg > 1e-4) p.ignited = true;
            if (p.ignited && p.fuelKg > 1e-4) {
                const double mDot = maxT / (isp * kStandardGravity);
                const double burn = mDot * dt;
                const double frac = (burn > p.fuelKg) ? (p.fuelKg / burn) : 1.0;
                out.thrustN += maxT * frac;
                out.fuelFlowKgS += mDot * frac;
                p.fuelKg = std::max(0.0, p.fuelKg - burn);
                if (p.fuelKg <= 1e-4) p.ignited = false;
            }
        } else if (def->fuelType == PropellantType::Liquid) {
            if (craft.engineActive && craft.throttle > 0.001 && totalLiquid > 1e-4) {
                const double tN = maxT * craft.throttle;
                const double mDot = tN / (isp * kStandardGravity);
                const double burn = mDot * dt;
                const double frac = (burn > totalLiquid) ? (totalLiquid / burn) : 1.0;
                out.thrustN += tN * frac;
                out.fuelFlowKgS += mDot * frac;
                double rem = burn * frac;
                for (auto it = craft.parts.rbegin(); it != craft.parts.rend() && rem > 0.0; ++it) {
                    if (it->stage != craft.currentStage) continue;
                    const auto* td = findPartDef(it->partId);
                    if (td && td->fuelType == PropellantType::Liquid && it->fuelKg > 0.0) {
                        const double take = std::min(it->fuelKg, rem);
                        it->fuelKg = std::max(0.0, it->fuelKg - take);
                        rem -= take;
                        totalLiquid = std::max(0.0, totalLiquid - take);
                    }
                }
            }
        } else if (def->fuelType == PropellantType::Electric) {
            if (craft.engineActive && craft.throttle > 0.001 && p.fuelKg > 1e-4 && craft.batteryWh > 0.5) {
                const double tN = maxT * craft.throttle;
                const double mDot = tN / (isp * kStandardGravity);
                const double burn = mDot * dt;
                const double frac = (burn > p.fuelKg) ? (p.fuelKg / burn) : 1.0;
                out.thrustN += tN * frac;
                out.fuelFlowKgS += mDot * frac;
                out.powerDrawW += def->powerDrawW * craft.throttle * frac;
                p.fuelKg = std::max(0.0, p.fuelKg - burn * frac);
            }
        }
    }
    return out;
}

struct AutopilotCmd {
    bool hasAngle{false};
    bool hasThrottle{false};
    bool dampOnly{false};
    double targetAng{0.0};
    double thr{0.0};
    double rcsFwd{0.0};
    double rcsLat{0.0};
};

AutopilotCmd evaluateAutopilot(
    PhysicsWorld& w, const Vec2& relPos, const Vec2& relVel, const Vec2& airVel,
    double altM, const OrbitalElements& orb
) noexcept {
    AutopilotCmd cmd{};
    auto& craft = w.craft;
    const auto& body = getBody(w.dominantBodyId);
    const double r = relPos.length();
    const double v = relVel.length();
    const double radOut = std::atan2(relPos.y, relPos.x);
    const double pro = (v > 1.0) ? std::atan2(relVel.y, relVel.x) : radOut;
    const double retro = normalizeAngle(pro + kPi);
    const double airSpeed = airVel.length();
    const double airRetro = (airSpeed > 1.0) ? normalizeAngle(std::atan2(airVel.y, airVel.x) + kPi) : retro;

    switch (w.autopilot) {
        case AutopilotMode::Off: return cmd;
        case AutopilotMode::Stabilize: cmd.dampOnly = true; return cmd;
        case AutopilotMode::Prograde: cmd.hasAngle = true; cmd.targetAng = pro; return cmd;
        case AutopilotMode::Retrograde:
            cmd.hasAngle = true;
            cmd.targetAng = (body.atmosphere.present && altM < body.atmosphere.maxAltitudeM && airSpeed > 1.5) ? airRetro : retro;
            return cmd;
        case AutopilotMode::RadialOut: cmd.hasAngle = true; cmd.targetAng = radOut; return cmd;
        case AutopilotMode::RadialIn: cmd.hasAngle = true; cmd.targetAng = normalizeAngle(radOut + kPi); return cmd;
        case AutopilotMode::TargetPrograde:
        case AutopilotMode::TargetRetrograde: {
            Vec2 tv{};
            bool ok = false;
            if (w.targetStation) { tv = w.station.vel; ok = true; }
            else if (w.targetBodyId.has_value()) { tv = getBodyStateAtTime(w.targetBodyId.value(), w.simTimeS).vel; ok = true; }
            if (ok && (craft.vel - tv).length() > 0.2) {
                const double a = std::atan2(craft.vel.y - tv.y, craft.vel.x - tv.x);
                cmd.hasAngle = true;
                cmd.targetAng = (w.autopilot == AutopilotMode::TargetPrograde) ? a : normalizeAngle(a + kPi);
                return cmd;
            }
            cmd.dampOnly = true;
            return cmd;
        }
        case AutopilotMode::Maneuver: {
            if (!w.maneuverNode.active) { cmd.dampOnly = true; return cmd; }
            const auto ep = getBodyStateAtTime(w.dominantBodyId, w.simTimeS);
            const Vec2 rv = craft.vel - ep.vel;
            const Vec2 rr = craft.pos - ep.pos;
            if (!w.maneuverNode.burnInitialized && rv.length() > 1.0 && rr.length() > 1.0) {
                w.maneuverNode.remainingDvVec = rv.normalized() * w.maneuverNode.progradeMs
                                              + rr.normalized() * w.maneuverNode.radialMs;
            }
            const Vec2 dv = w.maneuverNode.remainingDvVec;
            const double remMag = dv.length();
            if (remMag <= 0.45) {
                w.maneuverNode.active = false;
                w.maneuverNode.burnInitialized = false;
                w.autopilot = AutopilotMode::Stabilize;
                cmd.hasThrottle = true;
                cmd.thr = 0.0;
                cmd.dampOnly = true;
                return cmd;
            }
            const double burnAng = std::atan2(dv.y, dv.x);
            const double maxA = std::max(0.5, getStageMaxThrustN(craft, 0.0) / craft.massKg);
            const double estBurnT = remMag / maxA;
            const double dtNode = w.maneuverNode.epochS - w.simTimeS;
            cmd.hasAngle = true;
            cmd.targetAng = burnAng;
            cmd.hasThrottle = true;
            cmd.thr = 0.0;

            if (dtNode <= estBurnT * 0.52 || w.maneuverNode.burnInitialized) {
                w.maneuverNode.burnInitialized = true;
                if (std::abs(normalizeAngle(burnAng - craft.angleRad)) < 0.16) {
                    // Smooth proportional throttle down over the final 25 m/s for < 0.5 m/s cutoff accuracy
                    cmd.thr = std::clamp(remMag / std::max(6.0, maxA * 0.9), 0.04, 1.0);
                }
            }
            return cmd;
        }
        case AutopilotMode::AutoOrbit: {
            const double tAlt = (body.id == BodyId::Terra) ? 140'000.0 : std::max(45'000.0, body.radiusM * 0.2);
            const double tang = normalizeAngle(radOut + kPi * 0.5);
            if (orb.periapsisAltM >= tAlt * 0.84 && orb.apoapsisAltM >= tAlt * 0.92 && orb.eccentricity < 0.05) {
                w.autopilot = AutopilotMode::Stabilize;
                cmd.hasAngle = true;
                cmd.targetAng = tang;
                cmd.hasThrottle = true;
                cmd.thr = 0.0;
                return cmd;
            }
            if (orb.apoapsisAltM < tAlt) {
                // Realistic pitch-over gravity turn: vertical climb to clear lower air, then smooth pitch to horizon
                const double prog = std::clamp((altM - 2'500.0) / (tAlt * 0.55), 0.0, 1.0);
                const double pitchRad = std::pow(prog, 0.72) * (kPi * 0.5);
                cmd.hasAngle = true;
                cmd.targetAng = normalizeAngle(radOut + pitchRad);
                cmd.hasThrottle = true;
                // Keep aerodynamic q moderate through Max-Q while maintaining brisk ascent
                cmd.thr = (craft.dynamicPressurePa > 42'000.0) ? 0.72 : 1.0;
                return cmd;
            }
            // Coast to Apoapsis, then closed-loop circularization
            const double vCirc = std::sqrt(body.mu / std::max(1.0, r));
            const double vDeficit = vCirc - orb.horizontalSpeedMs;
            const double maxA = std::max(1.0, getStageMaxThrustN(craft, 0.0) / craft.massKg);
            const double halfBurnT = std::max(12.0, (std::max(0.0, vDeficit) / maxA) * 0.55);
            const bool inCircularizeWindow = (altM >= tAlt * 0.85) ||
                (orb.timeToApoapsisS <= halfBurnT && orb.verticalSpeedMs > -50.0);
            const double pitchCorrect = std::clamp(-orb.verticalSpeedMs * 0.004, -0.22, 0.22);
            cmd.hasAngle = true;
            cmd.targetAng = normalizeAngle(tang - pitchCorrect);
            cmd.hasThrottle = true;
            if (inCircularizeWindow && vDeficit > 2.0) {
                const bool aligned = std::abs(normalizeAngle(cmd.targetAng - craft.angleRad)) < 0.24;
                cmd.thr = aligned ? std::clamp(vDeficit / std::max(15.0, maxA * 1.2), 0.08, 1.0) : 0.0;
            } else {
                cmd.thr = 0.0;
            }
            return cmd;
        }
        case AutopilotMode::AutoCircularize: {
            const double dir = (orb.specificAngularMomentum >= 0.0) ? 1.0 : -1.0;
            const double tang = normalizeAngle(radOut + dir * kPi * 0.5);
            const double vErr = std::sqrt(body.mu / std::max(1.0, r)) - std::abs(orb.horizontalSpeedMs);
            const double rErr = -orb.verticalSpeedMs;
            if (std::abs(vErr) < 3.0 && std::abs(rErr) < 3.0) {
                w.autopilot = AutopilotMode::Stabilize;
                cmd.hasThrottle = true;
                cmd.thr = 0.0;
                cmd.dampOnly = true;
                return cmd;
            }
            const Vec2 dv{std::cos(tang) * vErr + std::cos(radOut) * rErr * 0.7,
                          std::sin(tang) * vErr + std::sin(radOut) * rErr * 0.7};
            const double ang = std::atan2(dv.y, dv.x);
            cmd.hasAngle = true;
            cmd.targetAng = ang;
            cmd.hasThrottle = true;
            cmd.thr = (std::abs(normalizeAngle(ang - craft.angleRad)) < 0.25)
                ? std::clamp(dv.length() / 65.0, 0.06, 1.0) : 0.0;
            return cmd;
        }
        case AutopilotMode::AutoLand: {
            if (craft.landedBodyId.has_value()) {
                w.autopilot = AutopilotMode::Off;
                cmd.hasThrottle = true;
                cmd.thr = 0.0;
                return cmd;
            }
            if (altM < 2500.0) craft.landingLegsDeployed = true;
            const double gLoc = body.mu / (r * r);
            const double maxA = std::max(0.1, getStageMaxThrustN(craft, 1.0) / craft.massKg);
            const double netD = std::max(0.5, maxA - gLoc);
            const Vec2 rHat = relPos / std::max(1.0, r);
            const double vSpd = airVel.dot(rHat);
            const double hSpd = std::abs(-airVel.x * rHat.y + airVel.y * rHat.x);
            const double tAng = (airSpeed > 5.0 && (hSpd > 3.5 || altM > 350.0)) ? airRetro : radOut;
            const double desV = (altM > 1500.0)
                ? -std::sqrt(2.0 * netD * std::max(0.0, altM - 180.0)) * 0.70
                : (altM > 120.0 ? -std::max(3.5, altM * 0.055) : -2.0);
            double thr = 0.0;
            if (hSpd > 14.0 && altM < 35'000.0) thr = std::min(1.0, hSpd / 55.0);
            else if (vSpd < desV) thr = std::clamp((gLoc + (desV - vSpd) * 1.45) / maxA, 0.0, 1.0);
            if (std::abs(normalizeAngle(tAng - craft.angleRad)) > 0.55) thr = 0.0;
            cmd.hasAngle = true;
            cmd.targetAng = tAng;
            cmd.hasThrottle = true;
            cmd.thr = thr;
            return cmd;
        }
        case AutopilotMode::AutoDock: {
            const auto dock = w.computeDockingTelemetry();
            if (!dock.valid || craft.dockedToStation) {
                w.autopilot = AutopilotMode::Stabilize;
                cmd.hasThrottle = true;
                cmd.thr = 0.0;
                cmd.dampOnly = true;
                return cmd;
            }
            const double desAng = normalizeAngle(w.station.angleRad + kPi);
            const Vec2 portDir{std::cos(w.station.angleRad), std::sin(w.station.angleRad)};
            const Vec2 stationLat{-portDir.y, portDir.x};
            const auto& terraBody = getBody(BodyId::Terra);
            const double omegaSt = std::sqrt(terraBody.mu / (w.station.orbitRadiusM * w.station.orbitRadiusM * w.station.orbitRadiusM));

            // Two-phase LVLH docking corridor: align laterally first (hold +26m standoff while |y| > 5m), then close gently
            const double dy = dock.relPosLocal.y;
            const double holdX = (std::abs(dy) > 5.0) ? 26.0 : 0.0;
            const double dx = dock.relPosLocal.x - holdX;
            const double appSpd = (dock.distanceM > 90.0) ? 4.2 : (dock.distanceM > 30.0 ? 1.8 : 0.75);
            const double desLocalDotX = -(dx >= 0.0 ? 1.0 : -1.0) * std::min(appSpd, std::abs(dx) * 0.22);
            const double desLocalDotY = -(dy >= 0.0 ? 1.0 : -1.0) * std::min(2.2, std::abs(dy) * 0.28);

            // Compensate for station orbital frame rotation: x_dot = vx + w*y, y_dot = vy - w*x
            const double desVx = desLocalDotX - omegaSt * dock.relPosLocal.y;
            const double desVy = desLocalDotY + omegaSt * dock.relPosLocal.x;

            cmd.hasAngle = true;
            cmd.targetAng = desAng;
            cmd.hasThrottle = true;
            cmd.thr = 0.0;
            if (std::abs(normalizeAngle(desAng - craft.angleRad)) < 0.22) {
                const double errVx = desVx - dock.relVelLocal.x;
                const double errVy = desVy - dock.relVelLocal.y;
                const Vec2 dvWorld = portDir * errVx + stationLat * errVy;
                const Vec2 fwd{std::cos(craft.angleRad), std::sin(craft.angleRad)};
                const Vec2 lat{fwd.y, -fwd.x};
                cmd.rcsFwd = std::clamp(dvWorld.dot(fwd) * 1.35, -1.0, 1.0);
                cmd.rcsLat = std::clamp(dvWorld.dot(lat) * 1.35, -1.0, 1.0);
            }
            return cmd;
        }
    }
    return cmd;
}

}  // namespace

CraftPhysicalProps PhysicsWorld::recalculateCraftProperties() noexcept {
    CraftPhysicalProps p{};
    p.totalMassKg = 0.0; p.dryMassKg = 0.0; p.heightM = 0.0; p.maxWidthM = 1.2;
    p.rcsTorqueNm = 0.0; p.maxTempK = 1450.0; p.maxGLoad = 12.0; p.maxBatteryWh = 0.0;
    double dragSum = 0.0, yCursor = 0.0, weightedY = 0.0;

    for (auto it = craft.parts.rbegin(); it != craft.parts.rend(); ++it) {
        const auto* def = findPartDef(it->partId);
        if (!def) continue;
        it->localYFromBottomM = yCursor;
        const double m = def->dryMassKg + it->fuelKg;
        weightedY += m * (yCursor + def->heightM * 0.5);
        yCursor += def->heightM;
        p.totalMassKg += m; p.dryMassKg += def->dryMassKg;
        p.fuelKg += it->fuelKg; p.maxFuelKg += it->maxFuelKg;
        p.heightM += def->heightM; p.maxWidthM = std::max(p.maxWidthM, def->widthM);
        dragSum += def->dragCoeff; p.maxBatteryWh += def->batteryWh;
        p.powerGenW += def->powerGenW; p.basePowerDrawW += def->powerDrawW;
        p.rcsTorqueNm += def->rcsTorqueNm; p.rcsThrustN += def->rcsThrustN;
        if (def->isHeatShield) { p.hasHeatShield = true; p.maxTempK = std::max(p.maxTempK, def->maxTempK); }
        if (def->isParachute) { p.hasParachute = true; p.parachuteAreaM2 += def->parachuteAreaM2; }
        if (def->isLandingLeg) p.hasLandingLegs = true;
        if (def->isDockingPort) p.hasDockingPort = true;
        if (def->rcsThrustN > 0.0) p.hasRcs = true;
        p.maxGLoad = std::max(p.maxGLoad, def->maxGLoad);
    }

    const double comY = (p.totalMassKg > 0.0) ? (weightedY / p.totalMassKg) : (p.heightM * 0.5);
    double moi = 0.0;
    for (const auto& part : craft.parts) {
        const auto* def = findPartDef(part.partId);
        if (!def) continue;
        const double m = def->dryMassKg + part.fuelKg;
        const double dy = part.localYFromBottomM + def->heightM * 0.5 - comY;
        moi += m * (dy * dy + (def->widthM * def->widthM + def->heightM * def->heightM) / 12.0);
    }

    craft.massKg = std::max(50.0, p.totalMassKg);
    craft.dryMassKg = std::max(50.0, p.dryMassKg);
    craft.momentOfInertia = std::max(250.0, moi);
    craft.maxBatteryWh = std::max(100.0, p.maxBatteryWh);
    craft.batteryWh = std::min(craft.batteryWh, craft.maxBatteryWh);
    p.totalMassKg = craft.massKg; p.dryMassKg = craft.dryMassKg; p.momentOfInertia = craft.momentOfInertia;
    p.rcsTorqueNm = std::max(6000.0, p.rcsTorqueNm);
    p.baseDragCoeff = std::max(0.18, dragSum / std::max<std::size_t>(1, craft.parts.size()));
    p.crossSectionAreaM2 = kPi * (p.maxWidthM * 0.5) * (p.maxWidthM * 0.5);
    return p;
}

double PhysicsWorld::computeRemainingDeltaV() const noexcept { return analyzePartStack(craft.parts).totalDeltaVVacMs; }

DockingTelemetry PhysicsWorld::computeDockingTelemetry() const noexcept {
    DockingTelemetry out{};
    if ((craft.pos - station.pos).length() > 250'000.0 && !targetStation) return out;
    out.valid = true;
    const Vec2 portDir{std::cos(station.angleRad), std::sin(station.angleRad)};
    const Vec2 portPos = station.pos + portDir * station.dockingPortOffsetM;
    const Vec2 nosePos = craft.pos + Vec2{std::cos(craft.angleRad), std::sin(craft.angleRad)} * 5.5;
    const Vec2 r = nosePos - portPos;
    const Vec2 rv = craft.vel - station.vel;

    out.distanceM = r.length();
    out.relSpeedMs = rv.length();
    out.closingSpeedMs = (out.distanceM > 0.1) ? (-r.dot(rv) / out.distanceM) : 0.0;
    out.relPosLocal = {r.x * portDir.x + r.y * portDir.y, -r.x * portDir.y + r.y * portDir.x};
    out.relVelLocal = {rv.x * portDir.x + rv.y * portDir.y, -rv.x * portDir.y + rv.y * portDir.x};
    out.alignmentErrorDeg = std::abs(normalizeAngle(craft.angleRad - normalizeAngle(station.angleRad + kPi)) * 180.0 / kPi);

    bool hasPort = false;
    for (const auto& p : craft.parts) {
        const auto* d = findPartDef(p.partId);
        if (d && d->isDockingPort) { hasPort = true; break; }
    }
    out.canDock = hasPort && out.distanceM <= 18.0 && out.relSpeedMs <= 1.5 && out.alignmentErrorDeg <= 15.0;
    return out;
}

bool PhysicsWorld::triggerStageSeparation() {
    if (craft.destroyed || craft.currentStage <= 0) return false;
    const int dropStage = craft.currentStage;
    double droppedH = 0.0;
    std::vector<ActivePart> remain;
    for (const auto& p : craft.parts) {
        if (p.stage == dropStage) {
            if (const auto* d = findPartDef(p.partId)) droppedH += d->heightM;
        } else remain.push_back(p);
    }
    if (remain.empty() || remain.size() == craft.parts.size()) return false;

    const Vec2 tail{-std::cos(craft.angleRad), -std::sin(craft.angleRad)};
    debris.push_back({craft.pos + tail * (droppedH * 0.6 + 2.0), craft.vel + tail * 4.5,
                      craft.angleRad, craft.angularVelRadS + 0.18, 2.4, std::max(2.0, droppedH), 90.0});
    if (debris.size() > 16) debris.erase(debris.begin());

    int nextStage = 0;
    for (const auto& p : remain) nextStage = std::max(nextStage, p.stage);
    craft.parts.clear();
    for (const auto& p : remain) {
        const auto* d = findPartDef(p.partId);
        if (p.stage == nextStage && d && d->isDecoupler) continue;
        craft.parts.push_back(p);
    }
    craft.currentStage = nextStage;
    craft.vel -= tail * 1.4;
    recalculateCraftProperties();
    return true;
}

void PhysicsWorld::deployParachute() noexcept {
    if (craft.destroyed || craft.landedBodyId.has_value()) return;
    if (craft.parachuteState == ParachuteState::Stowed) {
        // Hypersonic dynamic pressure shreds an unreefed chute immediately
        if (craft.dynamicPressurePa > 48'000.0) {
            craft.parachuteState = ParachuteState::Cut;
            craft.parachuteDeployFrac = 0.0;
            return;
        }
        craft.parachuteState = ParachuteState::Drogue;
        craft.parachuteDeployFrac = 0.08;
    } else if (craft.parachuteState == ParachuteState::Drogue) {
        if (craft.dynamicPressurePa > 36'000.0) {
            craft.parachuteState = ParachuteState::Cut;
            craft.parachuteDeployFrac = 0.0;
            return;
        }
        craft.parachuteState = ParachuteState::Deployed;
        craft.parachuteDeployFrac = 0.08;
    }
}

void PhysicsWorld::toggleLandingLegs() noexcept { craft.landingLegsDeployed = !craft.landingLegsDeployed; }
void PhysicsWorld::toggleSolarPanels() noexcept { craft.solarPanelsDeployed = !craft.solarPanelsDeployed; }

void PhysicsWorld::undockFromStation() noexcept {
    if (!craft.dockedToStation) return;
    craft.dockedToStation = false;
    const Vec2 push{std::cos(station.angleRad), std::sin(station.angleRad)};
    craft.pos += push * 4.0;
    craft.vel += push * 1.2;
}

void PhysicsWorld::stepFixed(double dt, const ControlInput& input) {
    if (paused || dt <= 0.0) return;
    craft.prevPos = craft.pos;
    craft.prevAngleRad = craft.angleRad;
    const double t0 = simTimeS;
    simTimeS += dt;
    metS += dt;
    // Keep station at epoch t0 while craft is at t0 (avoids heliocentric orbital velocity frame skew during autopilot!)
    station = getStationStateAtTime(t0, station.orbitInitialAngleRad);

    for (auto it = debris.begin(); it != debris.end(); ) {
        it->ttlS -= dt;
        if (it->ttlS <= 0.0) { it = debris.erase(it); continue; }
        it->vel += computeGravityAcceleration(it->pos, t0, false, dominantBodyId) * dt;
        it->pos += it->vel * dt;
        it->angleRad = normalizeAngle(it->angleRad + it->angularVelRadS * dt);
        ++it;
    }

    if (craft.destroyed) {
        station = getStationStateAtTime(simTimeS, station.orbitInitialAngleRad);
        craft.thrustN = 0.0; craft.fuelFlowKgS = 0.0;
        return;
    }
    if (craft.dockedToStation) {
        station = getStationStateAtTime(simTimeS, station.orbitInitialAngleRad);
        craft.pos = station.pos + Vec2{std::cos(station.angleRad), std::sin(station.angleRad)} * (station.dockingPortOffsetM + 5.5);
        craft.vel = station.vel;
        craft.angleRad = normalizeAngle(station.angleRad + kPi);
        craft.angularVelRadS = 0.0;
        craft.thrustN = 0.0; craft.fuelFlowKgS = 0.0; craft.gForce = 0.0;
        craft.warningFlags = 0;
        dominantBodyId = BodyId::Terra;
        return;
    }

    if (input.throttleUp) { craft.throttle = std::min(1.0, craft.throttle + 0.75 * dt); if (craft.throttle > 0.01) craft.engineActive = true; }
    if (input.throttleDown) { craft.throttle = std::max(0.0, craft.throttle - 0.75 * dt); if (craft.throttle <= 0.001) craft.engineActive = false; }

    const auto ephems0 = getAllBodiesAtTime(t0);
    dominantBodyId = findDominantBody(craft.pos, ephems0);
    const auto& body = getBody(dominantBodyId);
    const auto& bodyEphem0 = ephems0[static_cast<std::size_t>(dominantBodyId)];
    const auto props = recalculateCraftProperties();
    const double massBeforeBurn = craft.massKg;

    const Vec2 relPos = craft.pos - bodyEphem0.pos;
    const Vec2 relVel = craft.vel - bodyEphem0.vel;
    const Vec2 surfVel = computeSurfaceVelocity(body, relPos);
    const Vec2 airVel = relVel - surfVel;
    const double altM = std::max(0.0, relPos.length() - body.radiusM);
    const auto orbit = computeOrbitalElements(relPos, relVel, body.mu, body.radiusM, dominantBodyId, craft.landedBodyId.has_value());

    const double manualRot = (input.rotateLeft ? 1.0 : 0.0) - (input.rotateRight ? 1.0 : 0.0);
    if (manualRot != 0.0 && settings.flightMode == FlightMode::Realistic &&
        autopilot != AutopilotMode::Off && autopilot != AutopilotMode::Stabilize) {
        autopilot = AutopilotMode::Off;
    }

    const auto autoCmd = evaluateAutopilot(*this, relPos, relVel, airVel, altM, orbit);
    if (autoCmd.hasThrottle) { craft.throttle = autoCmd.thr; craft.engineActive = craft.throttle > 0.005; }

    if (craft.parachuteState == ParachuteState::Drogue) {
        craft.parachuteDeployFrac = std::min(1.0, craft.parachuteDeployFrac + 0.35 * dt);
    } else if (craft.parachuteState == ParachuteState::Deployed) {
        craft.parachuteDeployFrac = std::min(1.0, craft.parachuteDeployFrac + 0.25 * dt);
    } else {
        craft.parachuteDeployFrac = 0.0;
    }

    const auto aero0 = computeAerodynamicForces(body, altM, airVel, craft.angleRad,
        props.baseDragCoeff, props.crossSectionAreaM2, craft.parachuteState, props.parachuteAreaM2,
        props.hasHeatShield, craft.parachuteDeployFrac);

    // Automatic drogue -> main parachute transition once drogue has slowed capsule to safe main opening q
    if (craft.parachuteState == ParachuteState::Drogue && altM < 3500.0 &&
        aero0.telemetry.inAtmosphere && aero0.telemetry.dynamicPressurePa < 3200.0) {
        craft.parachuteState = ParachuteState::Deployed;
        craft.parachuteDeployFrac = 0.08;
    }
    if (craft.landedBodyId.has_value() &&
        (craft.parachuteState == ParachuteState::Deployed || craft.parachuteState == ParachuteState::Drogue)) {
        craft.parachuteState = ParachuteState::Cut;
        craft.parachuteDeployFrac = 0.0;
    }

    const auto prop = evaluatePropulsion(craft, std::min(1.0, aero0.telemetry.pressurePa / 101'325.0), dt);

    // Auto-stage in Beginner mode OR while executing AutoOrbit / AutoCircularize / AutoLand
    const bool allowAutoStage = (settings.flightMode == FlightMode::Beginner) ||
        (autopilot == AutopilotMode::AutoOrbit || autopilot == AutopilotMode::AutoCircularize || autopilot == AutopilotMode::AutoLand);
    if (allowAutoStage && craft.engineActive && craft.throttle > 0.05 && prop.thrustN < 1.0 && craft.currentStage > 0) {
        triggerStageSeparation();
    } else if (prop.fuelFlowKgS > 0.0) {
        // Keep craft.massKg and momentOfInertia exact with post-burn fuel tanks at end of every step
        recalculateCraftProperties();
    }

    // Realistic inverse-square solar irradiance power generation
    const double solarFactor = solarIrradianceFactor(craft.pos);
    const double genW = props.powerGenW * solarFactor * (craft.solarPanelsDeployed ? 1.0 : 0.25);
    const double netW = genW - (props.basePowerDrawW + prop.powerDrawW);
    craft.batteryWh = std::clamp(craft.batteryWh + (netW * dt) / 3600.0, 0.0, craft.maxBatteryWh);

    double torqueNm = aero0.aeroTorqueNm;
    const double maxCtrl = props.rcsTorqueNm + (prop.thrustN > 0.0 ? prop.thrustN * 0.14 : 0.0);
    if (manualRot != 0.0) {
        torqueNm += manualRot * maxCtrl;
        craft.rcsRotateVisual = manualRot;
    } else if (autoCmd.hasAngle) {
        const double ctrl = std::clamp(
            (4.2 * normalizeAngle(autoCmd.targetAng - craft.angleRad) - 3.1 * craft.angularVelRadS) * craft.momentOfInertia,
            -maxCtrl, maxCtrl);
        torqueNm += ctrl;
        craft.rcsRotateVisual = (std::abs(ctrl) > maxCtrl * 0.12) ? (ctrl > 0.0 ? 1.0 : -1.0) : 0.0;
    } else if (autoCmd.dampOnly || settings.flightMode == FlightMode::Beginner) {
        torqueNm += std::clamp(-craft.angularVelRadS * craft.momentOfInertia * 3.5, -maxCtrl, maxCtrl);
        craft.rcsRotateVisual = 0.0;
    } else {
        craft.rcsRotateVisual = 0.0;
    }

    craft.rcsForwardVisual = std::clamp(((input.rcsForward ? 1.0 : 0.0) - (input.rcsBackward ? 1.0 : 0.0)) + autoCmd.rcsFwd, -1.0, 1.0);
    craft.rcsLateralVisual = std::clamp(((input.rcsRight ? 1.0 : 0.0) - (input.rcsLeft ? 1.0 : 0.0)) + autoCmd.rcsLat, -1.0, 1.0);

    Vec2 rcsForce{};
    if ((craft.rcsActive || autopilot == AutopilotMode::AutoDock) && props.rcsThrustN > 0.0) {
        const Vec2 fwd{std::cos(craft.angleRad), std::sin(craft.angleRad)};
        const Vec2 lat{fwd.y, -fwd.x};
        rcsForce = (fwd * craft.rcsForwardVisual + lat * craft.rcsLateralVisual) * props.rcsThrustN;
    }

    if (craft.landedBodyId.has_value()) {
        const auto& lBody = getBody(craft.landedBodyId.value());
        const auto lEpNext = getBodyStateAtTime(craft.landedBodyId.value(), simTimeS);
        const double sAng = craft.landedAngleOnBodyRad + lEpNext.rotationRad;
        const Vec2 radDir{std::cos(sAng), std::sin(sAng)};
        const Vec2 padRel = radDir * (lBody.radiusM + 0.5);
        const Vec2 padVel = lEpNext.vel + computeSurfaceVelocity(lBody, padRel);
        const double tRad = Vec2{std::cos(craft.angleRad), std::sin(craft.angleRad)}.dot(radDir) * prop.thrustN;

        if (tRad > massBeforeBurn * lBody.surfaceGravity * 1.02) {
            craft.landedBodyId.reset();
            craft.pos = lEpNext.pos + radDir * (lBody.radiusM + 1.2);
            craft.vel = padVel + radDir * (((tRad - massBeforeBurn * lBody.surfaceGravity) / massBeforeBurn) * dt);
        } else {
            craft.pos = lEpNext.pos + padRel;
            craft.vel = padVel;
            craft.angleRad = sAng;
            craft.angularVelRadS = 0.0;
            craft.thrustN = prop.thrustN;
            craft.fuelFlowKgS = prop.fuelFlowKgS;
            craft.dragForceN = 0.0; craft.liftForceN = 0.0;
            craft.dynamicPressurePa = 0.0; craft.machNumber = 0.0;
            craft.gForce = std::max(1.0, (prop.thrustN / massBeforeBurn) / kStandardGravity);
            craft.temperatureK = std::max(lBody.atmosphere.present ? lBody.atmosphere.surfaceTempK : 250.0, craft.temperatureK - 40.0 * dt);
            craft.warningFlags = 0;
            station = getStationStateAtTime(simTimeS, station.orbitInitialAngleRad);
            return;
        }
    }

    const Vec2 nose{std::cos(craft.angleRad), std::sin(craft.angleRad)};
    const Vec2 thrustAndRcsN = nose * prop.thrustN + rcsForce;
    const bool pureBallistic = (thrustAndRcsN.lengthSq() < 1e-6) && !aero0.telemetry.inAtmosphere;

    if (pureBallistic && dt > 0.05) {
        // High time-warp coasting: use adaptive RKF45 for machine-grade energy & momentum conservation
        const OrbitState next = integrateOrbitAdaptiveRKF45(craft.pos, craft.vel, t0, dt, settings.nBodyGravity, dominantBodyId, 1e-4);
        craft.pos = next.pos;
        craft.vel = next.vel;
    } else {
        // Full coupled 4th-order Runge-Kutta integrating gravity, velocity-dependent aerodynamics, AND time-varying mass m(t)
        auto accAt = [&](const Vec2& p, const Vec2& v, double time) noexcept -> Vec2 {
            const double elapsed = std::clamp(time - t0, 0.0, dt);
            const double mAtT = std::max(craft.dryMassKg, massBeforeBurn - prop.fuelFlowKgS * elapsed);
            Vec2 a = computeGravityAcceleration(p, time, settings.nBodyGravity, dominantBodyId) + (thrustAndRcsN / mAtT);
            if (body.atmosphere.present) {
                const auto be = getBodyStateAtTime(dominantBodyId, time);
                const Vec2 rp = p - be.pos;
                const double h = std::max(0.0, rp.length() - body.radiusM);
                if (h < body.atmosphere.maxAltitudeM) {
                    const Vec2 av = (v - be.vel) - computeSurfaceVelocity(body, rp);
                    const auto ae = computeAerodynamicForces(body, h, av, craft.angleRad,
                        props.baseDragCoeff, props.crossSectionAreaM2, craft.parachuteState, props.parachuteAreaM2,
                        props.hasHeatShield, craft.parachuteDeployFrac);
                    a += (ae.dragForceN + ae.liftForceN) / mAtT;
                }
            }
            return a;
        };

        const Vec2 k1r = craft.vel;
        const Vec2 k1v = accAt(craft.pos, craft.vel, t0);

        const Vec2 k2r = craft.vel + k1v * (0.5 * dt);
        const Vec2 k2v = accAt(craft.pos + k1r * (0.5 * dt), k2r, t0 + 0.5 * dt);

        const Vec2 k3r = craft.vel + k2v * (0.5 * dt);
        const Vec2 k3v = accAt(craft.pos + k2r * (0.5 * dt), k3r, t0 + 0.5 * dt);

        const Vec2 k4r = craft.vel + k3v * dt;
        const Vec2 k4v = accAt(craft.pos + k3r * dt, k4r, t0 + dt);

        craft.pos += (k1r + k2r * 2.0 + k3r * 2.0 + k4r) * (dt / 6.0);
        craft.vel += (k1v + k2v * 2.0 + k3v * 2.0 + k4v) * (dt / 6.0);
    }

    // Closed-loop maneuver node remaining delta-v decrement using exact Tsiolkovsky impulse applied this step
    if (maneuverNode.active && maneuverNode.burnInitialized && prop.thrustN > 0.0) {
        const double mEnd = std::max(craft.dryMassKg, massBeforeBurn - prop.fuelFlowKgS * dt);
        const double dvStep = (prop.fuelFlowKgS > 1e-6 && massBeforeBurn > mEnd)
            ? (prop.thrustN / prop.fuelFlowKgS) * std::log(massBeforeBurn / mEnd)
            : (prop.thrustN / massBeforeBurn) * dt;
        maneuverNode.remainingDvVec -= nose * dvStep;
    }

    craft.angularVelRadS = std::clamp(craft.angularVelRadS + (torqueNm / craft.momentOfInertia) * dt, -4.5, 4.5);
    craft.angleRad = normalizeAngle(craft.angleRad + craft.angularVelRadS * dt);

    const double mMid = std::max(craft.dryMassKg, massBeforeBurn - 0.5 * prop.fuelFlowKgS * dt);
    const Vec2 feltAcc = (thrustAndRcsN + aero0.dragForceN + aero0.liftForceN) / mMid;
    craft.thrustN = prop.thrustN;
    craft.fuelFlowKgS = prop.fuelFlowKgS;
    craft.dragForceN = aero0.dragForceN.length();
    craft.liftForceN = aero0.liftForceN.length();
    craft.dynamicPressurePa = aero0.telemetry.dynamicPressurePa;
    craft.machNumber = aero0.telemetry.machNumber;
    craft.gForce = feltAcc.length() / kStandardGravity;

    const auto thermal = updateThermalState(craft.temperatureK, aero0.telemetry, airVel, craft.angleRad, props.hasHeatShield, dt);
    craft.temperatureK = thermal.temperatureK;
    craft.heatFluxWM2 = thermal.absorbedFluxWM2;

    std::uint32_t flags = 0;
    if (craft.dynamicPressurePa > 48'000.0) flags |= 1u;
    if (craft.temperatureK > props.maxTempK * 0.65) flags |= 2u;
    if (craft.gForce > props.maxGLoad * 0.72) flags |= 4u;
    if (std::abs(craft.angularVelRadS) > 2.2) flags |= 8u;
    craft.warningFlags = flags;

    if (craft.temperatureK >= props.maxTempK) {
        craft.destroyed = true;
        craft.destructionReason = "Thermal structural failure";
        craft.engineActive = false; craft.throttle = 0.0;
        return;
    }
    if (craft.gForce > props.maxGLoad * 1.35 || craft.dynamicPressurePa > 140'000.0) {
        craft.destroyed = true;
        craft.destructionReason = "Structural overload";
        craft.engineActive = false; craft.throttle = 0.0;
        return;
    }

    // Advance station to post-step epoch simTimeS before docking capture & telemetry
    station = getStationStateAtTime(simTimeS, station.orbitInitialAngleRad);
    const auto dock = computeDockingTelemetry();
    if (dock.valid && dock.canDock && !craft.dockedToStation) {
        craft.dockedToStation = true;
        craft.engineActive = false; craft.throttle = 0.0;
        autopilot = AutopilotMode::Off;
        timeWarp = 1.0;
        return;
    }

    const auto nextEp = getBodyStateAtTime(dominantBodyId, simTimeS);
    const Vec2 newRel = craft.pos - nextEp.pos;
    if (newRel.length() <= body.radiusM + 0.5) {
        const Vec2 surfRelVel = (craft.vel - nextEp.vel) - computeSurfaceVelocity(body, newRel);
        const double impSpd = surfRelVel.length();
        const double safe = (craft.parachuteState == ParachuteState::Deployed)
            ? 11.5 : (props.hasLandingLegs && craft.landingLegsDeployed ? 11.0 : 7.5);
        const double sAng = std::atan2(newRel.y, newRel.x);
        const double tilt = std::abs(normalizeAngle(craft.angleRad - sAng) * 180.0 / kPi);
        if (body.type == BodyType::GasGiant || body.type == BodyType::Star || impSpd > safe || (tilt > 42.0 && impSpd > 4.5)) {
            craft.destroyed = true;
            craft.destructionReason = "Surface impact crash";
            craft.engineActive = false; craft.throttle = 0.0;
            craft.pos = nextEp.pos + Vec2{std::cos(sAng), std::sin(sAng)} * body.radiusM;
            craft.vel = nextEp.vel + computeSurfaceVelocity(body, Vec2{std::cos(sAng), std::sin(sAng)} * body.radiusM);
            return;
        }
        craft.landedBodyId = dominantBodyId;
        craft.landedAngleOnBodyRad = normalizeAngle(sAng - nextEp.rotationRad);
        const Vec2 landedRel = Vec2{std::cos(sAng), std::sin(sAng)} * (body.radiusM + 0.5);
        craft.pos = nextEp.pos + landedRel;
        craft.vel = nextEp.vel + computeSurfaceVelocity(body, landedRel);
        craft.angleRad = sAng;
        craft.angularVelRadS = 0.0;
        craft.engineActive = false; craft.throttle = 0.0;
        timeWarp = 1.0;
        if (autopilot == AutopilotMode::AutoLand) autopilot = AutopilotMode::Off;
    }
}

double PhysicsWorld::advanceFrame(double frameDtS, const ControlInput& input) {
    const auto t0 = std::chrono::steady_clock::now();
    if (paused) return 0.0;
    const double clampedDt = std::clamp(frameDtS, 0.0005, 0.05);
    const auto& body = getBody(dominantBodyId);
    const auto ep = getBodyStateAtTime(dominantBodyId, simTimeS);
    const double altM = std::max(0.0, (craft.pos - ep.pos).length() - body.radiusM);

    if (timeWarp > 1.0) {
        if (craft.engineActive && craft.throttle > 0.01 && timeWarp > 5.0) timeWarp = 5.0;
        if (body.atmosphere.present && altM < body.atmosphere.maxAltitudeM && timeWarp > 5.0) timeWarp = 5.0;
        if (altM < 15'000.0 && !craft.landedBodyId.has_value() && timeWarp > 2.0) timeWarp = 1.0;
        if ((craft.pos - station.pos).length() < 2500.0 && !craft.dockedToStation && timeWarp > 2.0) timeWarp = 1.0;
    }

    const double fixedDt = (timeWarp <= 5.0) ? (1.0 / 60.0) : (timeWarp <= 50.0 ? 0.2 : 1.0);
    accumulatorS += clampedDt * timeWarp;
    int steps = 0;
    while (accumulatorS >= fixedDt && steps < 48) {
        stepFixed(fixedDt, input);
        accumulatorS -= fixedDt;
        ++steps;
        if (craft.destroyed) { accumulatorS = 0.0; break; }
    }
    if (steps == 48) accumulatorS = 0.0;
    interpolationAlpha = std::clamp(accumulatorS / fixedDt, 0.0, 1.0);
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

TelemetrySnapshot PhysicsWorld::buildTelemetry(double fps, double physicsMs) const {
    TelemetrySnapshot s{};
    s.simTimeS = simTimeS; s.metS = metS; s.timeWarp = timeWarp; s.paused = paused; s.dominantBodyId = dominantBodyId;
    const auto& body = getBody(dominantBodyId);
    const auto ep = getBodyStateAtTime(dominantBodyId, simTimeS);
    const Vec2 relPos = craft.pos - ep.pos;
    const Vec2 relVel = craft.vel - ep.vel;
    const Vec2 airVel = relVel - computeSurfaceVelocity(body, relPos);
    s.orbit = computeOrbitalElements(relPos, relVel, body.mu, body.radiusM, dominantBodyId, craft.landedBodyId.has_value());
    s.atmosphere = computeAtmosphereState(body, s.orbit.altitudeM, airVel.length());
    s.docking = computeDockingTelemetry();
    s.massKg = craft.massKg; s.dryMassKg = craft.dryMassKg;
    for (const auto& p : craft.parts) {
        s.fuelKg += p.fuelKg;
        s.maxFuelKg += p.maxFuelKg;
        s.totalStages = std::max(s.totalStages, p.stage + 1);
    }
    s.fuelFlowKgS = craft.fuelFlowKgS; s.throttle = craft.throttle; s.thrustN = craft.thrustN;
    s.deltaVRemainingMs = computeRemainingDeltaV(); s.currentStage = craft.currentStage;
    s.gForce = craft.gForce; s.temperatureK = craft.temperatureK;
    s.batteryPercent = (craft.maxBatteryWh > 0.0) ? (craft.batteryWh / craft.maxBatteryWh) * 100.0 : 100.0;
    s.engineActive = craft.engineActive; s.rcsActive = craft.rcsActive; s.autopilot = autopilot;
    s.parachuteState = craft.parachuteState; s.landingLegsDeployed = craft.landingLegsDeployed;
    s.landed = craft.landedBodyId.has_value(); s.docked = craft.dockedToStation; s.destroyed = craft.destroyed;
    s.warningFlags = craft.warningFlags; s.fps = fps; s.physicsStepMs = physicsMs;
    return s;
}

}  // namespace orbital
