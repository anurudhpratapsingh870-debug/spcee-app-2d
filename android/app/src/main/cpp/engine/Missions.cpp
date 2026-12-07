#include "Missions.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace orbital {

void initializeMissionWorld(PhysicsWorld& world, MissionRuntime& mission, MissionId missionId,
                            const std::vector<std::string>* customPartIds) {
    world = PhysicsWorld{};
    mission = MissionRuntime{};
    mission.id = missionId;

    int presetIdx = 0;
    if (missionId == MissionId::LunarExploration) presetIdx = 1;
    else if (missionId == MissionId::SpaceStationDocking) presetIdx = 2;
    else if (missionId == MissionId::Interplanetary) presetIdx = 3;

    const auto partIds = (customPartIds && !customPartIds->empty()) ? *customPartIds : getPresetPartIds(presetIdx);
    world.craft.name = std::string(getPresetName(presetIdx));
    world.craft.parts = instantiatePartsFromIds(partIds);
    int maxStage = 0;
    for (const auto& p : world.craft.parts) maxStage = std::max(maxStage, p.stage);
    world.craft.currentStage = maxStage;

    if ((missionId == MissionId::OrbitalManeuvers || missionId == MissionId::AtmosphericReentry) && maxStage >= 1) {
        std::vector<ActivePart> upper;
        for (const auto& p : world.craft.parts) if (p.stage == 0) upper.push_back(p);
        if (!upper.empty()) { world.craft.parts = std::move(upper); world.craft.currentStage = 0; }
    }

    world.simTimeS = 0.0; world.metS = 0.0; world.dominantBodyId = BodyId::Terra;
    world.station = getStationStateAtTime(0.0);
    const auto& terra = getBody(BodyId::Terra);
    const auto terraEphem = getBodyStateAtTime(BodyId::Terra, 0.0);

    auto spawnCircular = [&](double altM) {
        const double r = terra.radiusM + altM;
        const double vC = std::sqrt(terra.mu / r);
        world.craft.pos = {terraEphem.pos.x, terraEphem.pos.y + r};
        world.craft.vel = {terraEphem.vel.x - vC, terraEphem.vel.y};
        world.craft.angleRad = kPi;
        world.craft.landedBodyId.reset();
        world.craft.solarPanelsDeployed = true;
    };

    switch (missionId) {
        case MissionId::OrbitalManeuvers: spawnCircular(150'000.0); mission.objectiveCount = 3; break;
        case MissionId::LunarExploration: spawnCircular(160'000.0); world.targetBodyId = BodyId::Luna; mission.objectiveCount = 3; break;
        case MissionId::SpaceStationDocking: {
            const Vec2 pd{std::cos(world.station.angleRad), std::sin(world.station.angleRad)}, lat{-pd.y, pd.x};
            world.craft.pos = world.station.pos + pd * 165.0 + lat * 18.0;
            world.craft.vel = world.station.vel - pd * 1.4 - lat * 0.25;
            world.craft.angleRad = normalizeAngle(world.station.angleRad + kPi);
            world.craft.rcsActive = true; world.craft.solarPanelsDeployed = true; world.targetStation = true;
            mission.objectiveCount = 3; break;
        }
        case MissionId::AtmosphericReentry: spawnCircular(140'000.0); mission.objectiveCount = 3; break;
        case MissionId::Interplanetary: spawnCircular(320'000.0); world.targetBodyId = BodyId::Ares; mission.objectiveCount = 3; break;
        case MissionId::Sandbox: world.targetBodyId = BodyId::Luna; mission.objectiveCount = 0; [[fallthrough]];
        case MissionId::BasicSpaceflight:
        case MissionId::AchieveOrbit:
        default: {
            const Vec2 padRel{0.0, terra.radiusM + 0.5};
            world.craft.pos = terraEphem.pos + padRel;
            world.craft.vel = terraEphem.vel + computeSurfaceVelocity(terra, padRel);
            world.craft.angleRad = kPi * 0.5;
            world.craft.landedBodyId = BodyId::Terra;
            world.craft.landedAngleOnBodyRad = kPi * 0.5;
            mission.objectiveCount = (missionId == MissionId::Sandbox) ? 0 : 3;
            break;
        }
    }

    world.craft.prevPos = world.craft.pos; world.craft.prevAngleRad = world.craft.angleRad;
    world.recalculateCraftProperties();
    world.craft.batteryWh = world.craft.maxBatteryWh;
}

void evaluateMission(const PhysicsWorld& world, MissionRuntime& mission) noexcept {
    if (mission.status != 0 || mission.id == MissionId::Sandbox) return;
    const auto& craft = world.craft;
    if (craft.destroyed) { mission.status = 2; return; }

    const auto& body = getBody(world.dominantBodyId);
    const auto ep = getBodyStateAtTime(world.dominantBodyId, world.simTimeS);
    const auto orb = computeOrbitalElements(craft.pos - ep.pos, craft.vel - ep.vel, body.mu, body.radiusM, world.dominantBodyId, craft.landedBodyId.has_value());
    mission.peakTempK = std::max(mission.peakTempK, craft.temperatureK);
    if (world.dominantBodyId == BodyId::Terra) mission.maxAltitudeM = std::max(mission.maxAltitudeM, orb.altitudeM);

    auto setObj = [&](int i, bool ok) { if (ok) mission.objectiveMask |= (1u << i); };
    switch (mission.id) {
        case MissionId::BasicSpaceflight:
            setObj(0, !craft.landedBodyId.has_value() && orb.altitudeM > 50.0);
            setObj(1, orb.altitudeM >= 20'000.0); setObj(2, orb.altitudeM >= 50'000.0); break;
        case MissionId::AchieveOrbit:
            setObj(0, !craft.landedBodyId.has_value() && orb.altitudeM > 50.0);
            setObj(1, world.dominantBodyId == BodyId::Terra && orb.apoapsisAltM >= 120'000.0);
            setObj(2, world.dominantBodyId == BodyId::Terra && orb.periapsisAltM >= 95'000.0 && orb.eccentricity < 1.0); break;
        case MissionId::OrbitalManeuvers:
            setObj(0, world.dominantBodyId == BodyId::Terra && orb.apoapsisAltM >= 420'000.0);
            if (world.dominantBodyId == BodyId::Terra && orb.apoapsisAltM >= 420'000.0 && orb.periapsisAltM >= 380'000.0 && orb.eccentricity < 0.25) mission.reachedHighOrbit = true;
            setObj(1, mission.reachedHighOrbit);
            setObj(2, mission.reachedHighOrbit && world.dominantBodyId == BodyId::Terra && orb.apoapsisAltM <= 230'000.0 && orb.periapsisAltM >= 100'000.0); break;
        case MissionId::LunarExploration:
            setObj(0, world.dominantBodyId == BodyId::Luna);
            if (world.dominantBodyId == BodyId::Luna && orb.eccentricity < 0.95 && orb.periapsisAltM > 5000.0) mission.reachedLunarOrbit = true;
            setObj(1, mission.reachedLunarOrbit); setObj(2, craft.landedBodyId == BodyId::Luna); break;
        case MissionId::SpaceStationDocking: {
            const auto d = world.computeDockingTelemetry();
            if (d.valid) { setObj(0, d.distanceM <= 80.0); setObj(1, d.distanceM <= 120.0 && d.relSpeedMs <= 1.5); }
            setObj(2, craft.dockedToStation); break;
        }
        case MissionId::AtmosphericReentry:
            setObj(0, world.dominantBodyId == BodyId::Terra && orb.periapsisAltM < 35'000.0);
            setObj(1, craft.parachuteState == ParachuteState::Deployed || craft.parachuteState == ParachuteState::Cut);
            setObj(2, craft.landedBodyId == BodyId::Terra); break;
        case MissionId::Interplanetary:
            setObj(0, world.dominantBodyId == BodyId::Helios || world.dominantBodyId == BodyId::Ares);
            setObj(1, world.dominantBodyId == BodyId::Ares);
            setObj(2, world.dominantBodyId == BodyId::Ares && orb.eccentricity < 0.98 && orb.periapsisAltM > 20'000.0); break;
        default: break;
    }
    const std::uint32_t allMask = (1u << mission.objectiveCount) - 1u;
    if (mission.objectiveCount > 0 && (mission.objectiveMask & allMask) == allMask) mission.status = 1;
}

int countCompletedObjectives(const MissionRuntime& m) noexcept {
    int c = 0;
    for (int i = 0; i < m.objectiveCount; ++i) if ((m.objectiveMask & (1u << i)) != 0u) ++c;
    return c;
}

std::string serializeWorldState(const PhysicsWorld& world, const MissionRuntime& mission) {
    std::ostringstream os;
    os.precision(17);
    os << "ORBITAL_SAVE_V1\n"
       << world.simTimeS << " " << world.metS << " " << static_cast<int>(world.dominantBodyId) << " "
       << static_cast<int>(world.autopilot) << " " << (world.settings.nBodyGravity ? 1 : 0) << "\n"
       << world.craft.pos.x << " " << world.craft.pos.y << " " << world.craft.vel.x << " " << world.craft.vel.y << " "
       << world.craft.angleRad << " " << world.craft.angularVelRadS << "\n"
       << world.craft.throttle << " " << (world.craft.engineActive ? 1 : 0) << " "
       << (world.craft.rcsActive ? 1 : 0) << " " << world.craft.currentStage << " "
       << world.craft.batteryWh << " " << world.craft.temperatureK << " "
       << (world.craft.landedBodyId.has_value() ? static_cast<int>(world.craft.landedBodyId.value()) : -1) << " "
       << world.craft.landedAngleOnBodyRad << " " << (world.craft.dockedToStation ? 1 : 0) << " "
       << static_cast<int>(world.craft.parachuteState) << " "
       << (world.craft.landingLegsDeployed ? 1 : 0) << " " << (world.craft.solarPanelsDeployed ? 1 : 0) << "\n"
       << static_cast<int>(mission.id) << " " << mission.status << " "
       << mission.objectiveMask << " " << mission.objectiveCount << " "
       << (mission.reachedHighOrbit ? 1 : 0) << " " << (mission.reachedLunarOrbit ? 1 : 0) << "\n"
       << world.craft.parts.size() << "\n";
    for (const auto& p : world.craft.parts) {
        os << p.partId << " " << p.stage << " " << p.fuelKg << " " << p.maxFuelKg << " " << (p.ignited ? 1 : 0) << "\n";
    }
    return os.str();
}

bool deserializeWorldState(const std::string& data, PhysicsWorld& world, MissionRuntime& mission) {
    std::istringstream is(data);
    std::string magic;
    if (!(is >> magic) || magic != "ORBITAL_SAVE_V1") return false;
    int domId = 1, ap = 1, nbody = 0;
    if (!(is >> world.simTimeS >> world.metS >> domId >> ap >> nbody)) return false;
    world.dominantBodyId = static_cast<BodyId>(domId);
    world.autopilot = static_cast<AutopilotMode>(ap);
    world.settings.nBodyGravity = (nbody != 0);

    if (!(is >> world.craft.pos.x >> world.craft.pos.y >> world.craft.vel.x >> world.craft.vel.y
             >> world.craft.angleRad >> world.craft.angularVelRadS)) return false;
    int eng = 0, rcs = 0, landedId = -1, docked = 0, chute = 0, legs = 0, solar = 0;
    if (!(is >> world.craft.throttle >> eng >> rcs >> world.craft.currentStage
             >> world.craft.batteryWh >> world.craft.temperatureK >> landedId
             >> world.craft.landedAngleOnBodyRad >> docked >> chute >> legs >> solar)) return false;
    world.craft.engineActive = (eng != 0); world.craft.rcsActive = (rcs != 0);
    if (landedId >= 0) world.craft.landedBodyId = static_cast<BodyId>(landedId); else world.craft.landedBodyId.reset();
    world.craft.dockedToStation = (docked != 0); world.craft.parachuteState = static_cast<ParachuteState>(chute);
    world.craft.parachuteDeployFrac = (world.craft.parachuteState == ParachuteState::Drogue || world.craft.parachuteState == ParachuteState::Deployed) ? 1.0 : 0.0;
    world.craft.landingLegsDeployed = (legs != 0); world.craft.solarPanelsDeployed = (solar != 0);
    world.craft.destroyed = false;

    int mid = 1, hiOrb = 0, luOrb = 0;
    if (!(is >> mid >> mission.status >> mission.objectiveMask >> mission.objectiveCount >> hiOrb >> luOrb)) return false;
    mission.id = static_cast<MissionId>(mid);
    mission.reachedHighOrbit = (hiOrb != 0); mission.reachedLunarOrbit = (luOrb != 0);

    std::size_t n = 0;
    if (!(is >> n) || n > 128) return false;
    world.craft.parts.clear(); world.craft.parts.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        ActivePart p{}; int ign = 0;
        if (!(is >> p.partId >> p.stage >> p.fuelKg >> p.maxFuelKg >> ign)) return false;
        p.ignited = (ign != 0); world.craft.parts.push_back(std::move(p));
    }
    world.craft.prevPos = world.craft.pos; world.craft.prevAngleRad = world.craft.angleRad;
    world.station = getStationStateAtTime(world.simTimeS);
    world.recalculateCraftProperties();
    return true;
}

}  // namespace orbital
