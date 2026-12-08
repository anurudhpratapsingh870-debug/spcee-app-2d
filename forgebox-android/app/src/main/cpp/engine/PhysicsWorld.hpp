#pragma once

#include "Materials.hpp"
#include "Vec2.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace forgebox {

enum class JointType : std::uint8_t {
    Weld = 0,
    Revolute = 1,
    MotorAxle = 2,
    HydraulicPiston = 3,
    SuspensionSpring = 4,
    DistanceRope = 5
};

enum class ToolMode : std::uint8_t {
    Move = 0,
    Weld = 1,
    Hinge = 2,
    Piston = 3,
    Spring = 4,
    Delete = 5
};

enum class ArenaId : std::uint8_t {
    FlatProvingGround = 0,
    SuspensionRampCourse = 1,
    DemolitionPit = 2,
    ZeroGBay = 3
};

struct RigidBody {
    int id{0};
    std::string partId{"beam_steel_long"};
    ShapeType shape{ShapeType::Box};
    MaterialId material{MaterialId::Steel};
    bool isStatic{false};

    Vec2 pos{}, prevPos{}, vel{};
    double angleRad{0.0}, prevAngleRad{0.0}, angularVelRadS{0.0};

    double widthM{2.0}, heightM{0.4}, radiusM{0.0};
    double massKg{100.0}, invMass{0.01};
    double inertia{50.0}, invInertia{0.02};
    double friction{0.55}, restitution{0.18};

    ActuatorType actuator{ActuatorType::None};
    SignalChannel channel{SignalChannel::None};
    double actuatorPower{0.0};
    bool actuatorActive{false};
    bool sensorTriggered{false};
    bool destroyed{false};

    std::vector<Vec2> localSockets;

    Vec2 localToWorld(const Vec2& local) const noexcept {
        return pos + local.rotated(angleRad);
    }

    Vec2 worldToLocal(const Vec2& world) const noexcept {
        return (world - pos).rotated(-angleRad);
    }

    AABB2D computeAABB() const noexcept {
        if (shape == ShapeType::Circle) {
            return {pos - Vec2{radiusM, radiusM}, pos + Vec2{radiusM, radiusM}};
        }
        const double c = std::abs(std::cos(angleRad));
        const double s = std::abs(std::sin(angleRad));
        const double hx = 0.5 * widthM * c + 0.5 * heightM * s;
        const double hy = 0.5 * widthM * s + 0.5 * heightM * c;
        return {pos - Vec2{hx, hy}, pos + Vec2{hx, hy}};
    }
};

struct JointConstraint {
    int id{0};
    JointType type{JointType::Weld};
    int bodyIdA{0};
    int bodyIdB{0};
    Vec2 localAnchorA{};
    Vec2 localAnchorB{};
    double refAngleRad{0.0};

    // Motor / Piston / Spring parameters
    SignalChannel channel{SignalChannel::None};
    double motorTargetSpeedRadS{10.0};
    double maxMotorTorqueNm{2600.0};
    double restLengthM{1.0};
    double pistonStrokeM{1.2};
    double pistonForceN{14000.0};
    double springStiffnessNPerM{22000.0};
    double springDampingNsPerM{1800.0};

    // Destructible threshold & live stress telemetry
    double breakImpulseThresholdNs{12000.0};
    double currentImpulseNs{0.0};
    double stressRatio{0.0};
    bool broken{false};
};

struct SparkParticle {
    Vec2 pos{}, vel{};
    float r{1.0f}, g{0.75f}, b{0.25f};
    double ttlS{0.4};
};

struct ControlBus {
    double driveAxis{0.0};  // [-1.0, +1.0]
    bool channelA{false};
    bool channelB{false};
    bool channelC{false};
    bool channelD{false};

    double evaluateChannel(SignalChannel ch, bool sensorSignal = false) const noexcept {
        switch (ch) {
            case SignalChannel::Drive: return driveAxis;
            case SignalChannel::ChannelA: return channelA ? 1.0 : 0.0;
            case SignalChannel::ChannelB: return channelB ? 1.0 : 0.0;
            case SignalChannel::ChannelC: return (channelC || sensorSignal) ? 1.0 : 0.0;
            case SignalChannel::ChannelD: return channelD ? 1.0 : 0.0;
            case SignalChannel::None:
            default: return 0.0;
        }
    }
};

struct SnapCandidate {
    bool valid{false};
    int targetBodyId{0};
    Vec2 targetLocalSocket{};
    Vec2 draggedLocalSocket{};
    Vec2 worldSnapDelta{};
};

struct WorkshopTelemetry {
    double simTimeS{0.0};
    double timeScale{0.0};
    bool isPlaying{false};
    ArenaId arenaId{ArenaId::FlatProvingGround};
    double gravityY{-9.81};
    int bodyCount{0};
    int jointCount{0};
    int brokenJointsCount{0};
    double totalContraptionMassKg{0.0};
    double maxBodySpeedMs{0.0};
    double maxJointStressRatio{0.0};
    int selectedBodyId{-1};
    int selectedJointId{-1};
    double fps{60.0};
    double physicsStepMs{0.0};
};

class SandboxWorld {
public:
    double simTimeS{0.0};
    double timeScale{0.0};  // 0.0 = Freeze (Build), 0.25 = Slow-Mo, 1.0 = Play
    bool isPlaying{false};
    bool showStressOverlay{true};
    ArenaId arenaId{ArenaId::FlatProvingGround};
    Vec2 gravity{0.0, -9.81};
    ToolMode activeTool{ToolMode::Move};

    std::vector<RigidBody> bodies;
    std::vector<JointConstraint> joints;
    std::vector<SparkParticle> sparks;
    ControlBus controls{};

    int selectedBodyId{-1};
    int selectedJointId{-1};
    SnapCandidate activeSnapPreview{};

    double accumulatorS{0.0};
    double interpolationAlpha{1.0};
    int totalBrokenJoints{0};

    void clearArena(ArenaId newArena);
    int spawnPart(const std::string& partId, Vec2 pos, double angleRad = 0.0, bool isStatic = false);
    int createJoint(JointType type, int bodyA, int bodyB, Vec2 localA, Vec2 localB,
                    SignalChannel channel = SignalChannel::None, double breakThresholdNs = 12000.0);
    bool deleteBody(int bodyId);
    bool deleteJoint(int jointId);

    RigidBody* findBody(int id) noexcept;
    const RigidBody* findBody(int id) const noexcept;
    JointConstraint* findJoint(int id) noexcept;
    const JointConstraint* findJoint(int id) const noexcept;

    int hitTestBody(Vec2 worldPt) const noexcept;
    SnapCandidate findBestSocketSnap(int draggedBodyId, double snapRadiusM = 0.55) const noexcept;
    bool snapAndJoinBody(int draggedBodyId, JointType joinType = JointType::Weld);

    void triggerDetonation(int explosiveBodyId);
    void stepSubstep(double dt);
    double advanceFrame(double frameDtS);
    WorkshopTelemetry buildTelemetry(double fps, double physicsMs) const noexcept;

    // Pre-test snapshot & Undo/Redo stack
    void capturePreTestSnapshot();
    bool restorePreTestSnapshot();
    void pushUndoSnapshot();
    bool undo();
    bool redo();

    // Starter contraptions & serialization
    void loadStarterContraption(int presetIndex);
    std::string serializeBlueprint() const;
    bool deserializeBlueprint(const std::string& data);

private:
    int nextBodyId_{1};
    int nextJointId_{1};
    std::string preTestSnapshot_;
    std::vector<std::string> undoStack_;
    std::vector<std::string> redoStack_;
};

}  // namespace forgebox
