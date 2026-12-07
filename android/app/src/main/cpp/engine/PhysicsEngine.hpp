#pragma once

#include "Atmosphere.hpp"
#include "Constants.hpp"
#include "Orbit.hpp"
#include "Parts.hpp"
#include "Vec2.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace orbital {

enum class FlightMode : std::uint8_t { Beginner = 0, Assisted = 1, Realistic = 2 };

enum class AutopilotMode : std::uint8_t {
    Off = 0, Stabilize = 1, Prograde = 2, Retrograde = 3, RadialIn = 4, RadialOut = 5,
    TargetPrograde = 6, TargetRetrograde = 7, Maneuver = 8,
    AutoOrbit = 9, AutoCircularize = 10, AutoLand = 11, AutoDock = 12
};

struct ControlInput {
    bool rotateLeft{false}, rotateRight{false}, throttleUp{false}, throttleDown{false};
    bool rcsForward{false}, rcsBackward{false}, rcsLeft{false}, rcsRight{false};
};

struct DebrisBody {
    Vec2 pos{}, vel{};
    double angleRad{0.0}, angularVelRadS{0.0}, widthM{2.4}, heightM{4.0}, ttlS{60.0};
};

struct DockingTelemetry {
    bool valid{false};
    double distanceM{0.0}, relSpeedMs{0.0}, closingSpeedMs{0.0};
    Vec2 relPosLocal{}, relVelLocal{};
    double alignmentErrorDeg{0.0};
    bool canDock{false};
};

struct CraftPhysicalProps {
    double totalMassKg{1000.0}, dryMassKg{1000.0}, fuelKg{0.0}, maxFuelKg{0.0};
    double momentOfInertia{5000.0}, heightM{5.0}, maxWidthM{2.4};
    double baseDragCoeff{0.25}, crossSectionAreaM2{4.5};
    bool hasHeatShield{false}, hasParachute{false};
    double parachuteAreaM2{0.0};
    bool hasLandingLegs{false}, hasDockingPort{false}, hasRcs{false};
    double rcsTorqueNm{9500.0}, rcsThrustN{0.0}, maxTempK{1450.0}, maxGLoad{12.0};
    double powerGenW{0.0}, basePowerDrawW{0.0}, maxBatteryWh{400.0};
};

struct SpacecraftState {
    std::string name{"Vanguard-II Orbital"};
    Vec2 pos{}, vel{}, prevPos{};
    double prevAngleRad{0.0}, angleRad{kPi * 0.5}, angularVelRadS{0.0};
    double throttle{0.0};
    bool engineActive{false}, rcsActive{false};
    double rcsRotateVisual{0.0}, rcsForwardVisual{0.0}, rcsLateralVisual{0.0};
    std::vector<ActivePart> parts;
    int currentStage{0};
    double batteryWh{400.0}, maxBatteryWh{400.0}, temperatureK{288.0}, heatFluxWM2{0.0};
    double dynamicPressurePa{0.0}, machNumber{0.0}, gForce{0.0};
    double dragForceN{0.0}, liftForceN{0.0}, thrustN{0.0}, fuelFlowKgS{0.0};
    double massKg{1000.0}, dryMassKg{1000.0}, momentOfInertia{5000.0};
    std::optional<BodyId> landedBodyId;
    double landedAngleOnBodyRad{kPi * 0.5};
    bool dockedToStation{false};
    ParachuteState parachuteState{ParachuteState::Stowed};
    double parachuteDeployFrac{0.0};
    bool landingLegsDeployed{false}, solarPanelsDeployed{false}, destroyed{false};
    std::string destructionReason;
    std::uint32_t warningFlags{0};
};

struct SimSettings {
    FlightMode flightMode{FlightMode::Assisted};
    bool nBodyGravity{false};
    int qualityLevel{2};
};

struct TelemetrySnapshot {
    double simTimeS{0.0}, metS{0.0}, timeWarp{1.0};
    bool paused{false};
    BodyId dominantBodyId{BodyId::Terra};
    OrbitalElements orbit{};
    AtmosphereTelemetry atmosphere{};
    DockingTelemetry docking{};
    double massKg{0.0}, dryMassKg{0.0}, fuelKg{0.0}, maxFuelKg{0.0}, fuelFlowKgS{0.0};
    double throttle{0.0}, thrustN{0.0}, deltaVRemainingMs{0.0};
    int currentStage{0}, totalStages{1};
    double gForce{0.0}, temperatureK{288.0}, batteryPercent{100.0};
    bool engineActive{false}, rcsActive{false};
    AutopilotMode autopilot{AutopilotMode::Stabilize};
    ParachuteState parachuteState{ParachuteState::Stowed};
    bool landingLegsDeployed{false}, landed{false}, docked{false}, destroyed{false};
    std::uint32_t warningFlags{0};
    int missionStatus{0}, objectivesCompleted{0}, objectivesTotal{0};
    double fps{60.0}, physicsStepMs{0.0};
};

class PhysicsWorld {
public:
    double simTimeS{0.0}, metS{0.0}, timeWarp{1.0};
    bool paused{false};
    BodyId dominantBodyId{BodyId::Terra};
    std::optional<BodyId> targetBodyId;
    bool targetStation{false};
    SpacecraftState craft{};
    SpaceStationState station{};
    std::vector<DebrisBody> debris;
    ManeuverNode maneuverNode{};
    AutopilotMode autopilot{AutopilotMode::Stabilize};
    SimSettings settings{};
    double accumulatorS{0.0}, interpolationAlpha{1.0};

    CraftPhysicalProps recalculateCraftProperties() noexcept;
    double computeRemainingDeltaV() const noexcept;
    DockingTelemetry computeDockingTelemetry() const noexcept;
    bool triggerStageSeparation();
    void deployParachute() noexcept;
    void toggleLandingLegs() noexcept;
    void toggleSolarPanels() noexcept;
    void undockFromStation() noexcept;

    void stepFixed(double dt, const ControlInput& input);
    double advanceFrame(double frameDtS, const ControlInput& input);
    TelemetrySnapshot buildTelemetry(double fps, double physicsMs) const;
};

}  // namespace orbital
