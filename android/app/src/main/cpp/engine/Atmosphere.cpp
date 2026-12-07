#include "Atmosphere.hpp"

#include <algorithm>
#include <cmath>

namespace orbital {

AtmosphereTelemetry computeAtmosphereState(const CelestialBody& body, double altitudeM, double speedMs) noexcept {
    AtmosphereTelemetry out{};
    const auto& atm = body.atmosphere;
    if (!atm.present || altitudeM >= atm.maxAltitudeM) {
        out.inAtmosphere = false;
        out.ambientTempK = 3.0;
        return out;
    }

    const double h = std::max(0.0, altitudeM);
    const double taperStart = atm.maxAltitudeM * 0.85;
    const double taper = (h > taperStart) ? std::max(0.0, 1.0 - (h - taperStart) / (atm.maxAltitudeM - taperStart)) : 1.0;
    const double expFactor = std::exp(-h / atm.scaleHeightM) * taper;

    out.inAtmosphere = true;
    out.densityKgM3 = atm.surfaceDensityKgM3 * expFactor;
    out.pressurePa = atm.surfacePressurePa * expFactor;
    const double lapse = std::min(1.0, h / (atm.maxAltitudeM * 0.4));
    out.ambientTempK = std::max(165.0, atm.surfaceTempK * (1.0 - 0.28 * lapse));
    out.speedOfSoundMs = std::sqrt(atm.gamma * atm.gasConstant * out.ambientTempK);
    out.machNumber = (out.speedOfSoundMs > 1.0) ? (speedMs / out.speedOfSoundMs) : 0.0;
    out.dynamicPressurePa = 0.5 * out.densityKgM3 * speedMs * speedMs;

    constexpr double kNoseRadiusM = 1.8;
    if (speedMs > 250.0 && out.densityKgM3 > 1e-8) {
        out.heatingFluxWM2 = atm.suttonGravesK * std::sqrt(out.densityKgM3 / kNoseRadiusM) * speedMs * speedMs * speedMs;
    }
    return out;
}

AeroResult computeAerodynamicForces(
    const CelestialBody& body, double altitudeM, const Vec2& relVel, double angleRad,
    double baseDragCoeff, double crossSectionAreaM2, ParachuteState parachuteState,
    double parachuteAreaM2, bool hasHeatShield, double parachuteDeployFrac
) noexcept {
    AeroResult res{};
    const double speed = relVel.length();
    res.telemetry = computeAtmosphereState(body, altitudeM, speed);
    if (!res.telemetry.inAtmosphere || speed < 0.05) return res;

    const Vec2 vHat = relVel / speed;
    const Vec2 nose{std::cos(angleRad), std::sin(angleRad)};
    const double dot = std::clamp(nose.dot(vHat), -1.0, 1.0);
    const double cross = nose.cross(vHat);
    const double sinAoa = std::abs(cross);
    const double mach = res.telemetry.machNumber;
    const double waveDrag = (mach > 0.8 && mach < 1.6) ? 1.0 + 0.55 * std::exp(-std::pow((mach - 1.1) / 0.25, 2.0)) : 1.0;

    const double effectiveCd = (baseDragCoeff * (1.0 + 1.8 * sinAoa * sinAoa) + ((hasHeatShield && dot < -0.5) ? 0.65 : 0.0)) * waveDrag;
    double dragArea = effectiveCd * crossSectionAreaM2;

    const double infl = std::clamp(parachuteDeployFrac, 0.05, 1.0);
    if (parachuteState == ParachuteState::Drogue && parachuteAreaM2 > 0.0) {
        // Realistic supersonic/subsonic drogue chute (~6% of main canopy area) with smooth inflation
        dragArea += 1.25 * (parachuteAreaM2 * 0.06) * infl;
    } else if (parachuteState == ParachuteState::Deployed && parachuteAreaM2 > 0.0) {
        // Smooth reefed-to-full main canopy inflation (keeps opening shock realistic at 3-6 G)
        const double mainArea = parachuteAreaM2 * (0.06 + 0.94 * infl * infl);
        dragArea += 1.75 * mainArea;
    }

    res.dragForceN = -vHat * (res.telemetry.dynamicPressurePa * dragArea);
    res.liftForceN = Vec2{-vHat.y, vHat.x} * (res.telemetry.dynamicPressurePa * crossSectionAreaM2 * 0.56 * dot * cross);

    if (parachuteState == ParachuteState::Deployed || parachuteState == ParachuteState::Drogue) {
        res.aeroTorqueNm = normalizeAngle(std::atan2(-vHat.y, -vHat.x) - angleRad) * std::min(120'000.0, res.telemetry.dynamicPressurePa * 45.0);
    } else if (hasHeatShield && dot < -0.2) {
        res.aeroTorqueNm = normalizeAngle(std::atan2(-vHat.y, -vHat.x) - angleRad) * std::min(40'000.0, res.telemetry.dynamicPressurePa * 3.5);
    } else {
        res.aeroTorqueNm = normalizeAngle(std::atan2(vHat.y, vHat.x) - angleRad) * std::min(25'000.0, res.telemetry.dynamicPressurePa * 1.4);
    }
    return res;
}

ThermalUpdateResult updateThermalState(
    double currentTempK, const AtmosphereTelemetry& atmo, const Vec2& relVel,
    double angleRad, bool hasHeatShield, double dt
) noexcept {
    ThermalUpdateResult out{};
    const double speed = relVel.length();
    double absorption = 0.42;
    if (hasHeatShield && speed > 100.0) {
        const double dot = Vec2{std::cos(angleRad), std::sin(angleRad)}.dot(relVel / speed);
        if (dot < -0.65) { out.shieldAligned = true; absorption = 0.085; }
        else if (dot < -0.25) { absorption = 0.22; }
    }
    const double absorbed = atmo.heatingFluxWM2 * absorption;
    const double ambientK = atmo.inAtmosphere ? atmo.ambientTempK : 240.0;
    const double radCool = 0.85 * kStefanBoltzmann * (std::pow(currentTempK, 4.0) - std::pow(ambientK, 4.0));
    const double airCool = (atmo.inAtmosphere && speed < 900.0) ? 25.0 * atmo.densityKgM3 * (currentTempK - ambientK) : 0.0;
    out.temperatureK = std::clamp(currentTempK + ((absorbed - radCool - airCool) / 4200.0) * dt, 180.0, 4500.0);
    out.absorbedFluxWM2 = absorbed;
    return out;
}

}  // namespace orbital
