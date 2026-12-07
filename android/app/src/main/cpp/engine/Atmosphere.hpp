#pragma once

#include "Constants.hpp"
#include "Vec2.hpp"

namespace orbital {

enum class ParachuteState : std::uint8_t { Stowed = 0, Drogue = 1, Deployed = 2, Cut = 3 };

struct AtmosphereTelemetry {
    bool inAtmosphere{false};
    double densityKgM3{0.0};
    double pressurePa{0.0};
    double ambientTempK{3.0};
    double speedOfSoundMs{0.0};
    double machNumber{0.0};
    double dynamicPressurePa{0.0};
    double heatingFluxWM2{0.0};
};

struct AeroResult {
    Vec2 dragForceN{};
    Vec2 liftForceN{};
    double aeroTorqueNm{0.0};
    AtmosphereTelemetry telemetry{};
};

struct ThermalUpdateResult {
    double temperatureK{288.0};
    double absorbedFluxWM2{0.0};
    bool shieldAligned{false};
};

AtmosphereTelemetry computeAtmosphereState(const CelestialBody& body, double altitudeM, double speedMs) noexcept;
AeroResult computeAerodynamicForces(
    const CelestialBody& body, double altitudeM, const Vec2& relVel, double angleRad,
    double baseDragCoeff, double crossSectionAreaM2, ParachuteState parachuteState,
    double parachuteAreaM2, bool hasHeatShield, double parachuteDeployFrac = 1.0
) noexcept;
ThermalUpdateResult updateThermalState(
    double currentTempK, const AtmosphereTelemetry& atmo, const Vec2& relVel,
    double angleRad, bool hasHeatShield, double dt
) noexcept;

}  // namespace orbital
