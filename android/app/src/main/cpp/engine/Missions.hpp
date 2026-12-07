#pragma once

#include "PhysicsEngine.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace orbital {

enum class MissionId : std::uint8_t {
    Sandbox = 0,
    BasicSpaceflight = 1,
    AchieveOrbit = 2,
    OrbitalManeuvers = 3,
    LunarExploration = 4,
    SpaceStationDocking = 5,
    AtmosphericReentry = 6,
    Interplanetary = 7
};

struct MissionRuntime {
    MissionId id{MissionId::BasicSpaceflight};
    int status{0};  // 0 = Active, 1 = Success, 2 = Failed
    std::uint32_t objectiveMask{0};
    int objectiveCount{3};
    bool reachedHighOrbit{false};
    bool reachedLunarOrbit{false};
    double peakTempK{288.0};
    double maxAltitudeM{0.0};
};

void initializeMissionWorld(
    PhysicsWorld& world, MissionRuntime& mission, MissionId missionId,
    const std::vector<std::string>* customPartIds = nullptr
);

void evaluateMission(const PhysicsWorld& world, MissionRuntime& mission) noexcept;
int countCompletedObjectives(const MissionRuntime& m) noexcept;

std::string serializeWorldState(const PhysicsWorld& world, const MissionRuntime& mission);
bool deserializeWorldState(const std::string& data, PhysicsWorld& world, MissionRuntime& mission);

}  // namespace orbital
