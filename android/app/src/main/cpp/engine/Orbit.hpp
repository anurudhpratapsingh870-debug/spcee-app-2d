#pragma once

#include "Constants.hpp"
#include "Vec2.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace orbital {

enum class TrajectoryType : std::uint8_t {
    Landed = 0,
    Suborbital = 1,
    Circular = 2,
    Elliptical = 3,
    Parabolic = 4,
    Hyperbolic = 5
};

struct OrbitalElements {
    BodyId bodyId{BodyId::Terra};
    TrajectoryType trajectoryType{TrajectoryType::Suborbital};
    double radiusM{0.0};
    double altitudeM{0.0};
    double orbitalSpeedMs{0.0};
    double verticalSpeedMs{0.0};
    double horizontalSpeedMs{0.0};
    double escapeVelocityMs{0.0};
    double circularVelocityMs{0.0};
    double specificEnergy{0.0};
    double specificAngularMomentum{0.0};
    double semiMajorAxisM{0.0};
    double eccentricity{0.0};
    double inclinationDeg{0.0};
    double argPeriapsisRad{0.0};
    double trueAnomalyRad{0.0};
    double apoapsisRadiusM{0.0};
    double periapsisRadiusM{0.0};
    double apoapsisAltM{0.0};
    double periapsisAltM{0.0};
    double periodS{0.0};
    double timeToApoapsisS{0.0};
    double timeToPeriapsisS{0.0};
};

struct HohmannResult {
    double deltaV1Ms{0.0};
    double deltaV2Ms{0.0};
    double totalDeltaVMs{0.0};
    double transferTimeS{0.0};
    double phaseAngleRad{0.0};
};

struct BiEllipticResult {
    double deltaV1Ms{0.0};
    double deltaV2Ms{0.0};
    double deltaV3Ms{0.0};
    double totalDeltaVMs{0.0};
};

struct ManeuverNode {
    bool active{false};
    double epochS{0.0};
    double progradeMs{0.0};
    double radialMs{0.0};
    BodyId referenceBodyId{BodyId::Terra};
    bool burnInitialized{false};
    Vec2 remainingDvVec{};
};

struct OrbitState {
    Vec2 pos{};
    Vec2 vel{};
};

struct TrajectoryPoint {
    Vec2 worldPos{};
    double timeS{0.0};
    BodyId dominantBodyId{BodyId::Terra};
};

struct TrajectoryPrediction {
    std::vector<TrajectoryPoint> points;
    std::optional<BodyId> impactBodyId;
    std::optional<double> closestTargetDistanceM;
    double closestApproachTimeS{0.0};
};

OrbitalElements computeOrbitalElements(
    const Vec2& relPos, const Vec2& relVel, double mu, double bodyRadiusM,
    BodyId bodyId, bool isLanded = false
) noexcept;

HohmannResult computeHohmannTransfer(double r1, double r2, double mu) noexcept;
BiEllipticResult computeBiEllipticTransfer(double r1, double r2, double rb, double mu) noexcept;

std::vector<Vec2> sampleConicOrbitPoints(const OrbitalElements& el, int numPoints = 180);

Vec2 computeGravityAcceleration(const Vec2& worldPos, double t, bool nBody, BodyId dominantBodyId) noexcept;

OrbitState integrateOrbitAdaptiveRKF45(
    const Vec2& startPos, const Vec2& startVel, double t0, double durationS,
    bool nBody, BodyId dominantBodyId, double absTolM = 1e-3
) noexcept;

TrajectoryPrediction predictTrajectoryRK4(
    const Vec2& startPos, const Vec2& startVel, double startTimeS, double durationS,
    int steps, bool nBody, const ManeuverNode* maneuverNode = nullptr,
    std::optional<BodyId> targetBodyId = std::nullopt, bool targetStation = false
);

}  // namespace orbital
