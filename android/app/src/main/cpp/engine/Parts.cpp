#include "Parts.hpp"
#include "Constants.hpp"

#include <algorithm>
#include <cmath>

namespace orbital {

const std::vector<PartDef>& getPartCatalog() noexcept {
    static const std::vector<PartDef> kCatalog = {
        {"capsule_mk1", "Mk-1 Command Capsule", "Command", 950.0, 0.0, PropellantType::None,
         0.0, 0.0, 0.0, 0.0, 2.4, 2.0, 0.24, 11'000.0, 0.0, 0.0, 65.0, 450.0, 1650.0, 14.0, 0.0,
         false, false, false, false, false},
        {"docking_port", "APAS Docking Port", "Control", 140.0, 0.0, PropellantType::None,
         0.0, 0.0, 0.0, 0.0, 1.4, 0.65, 0.22, 0.0, 0.0, 0.0, 15.0, 0.0, 1450.0, 12.0, 0.0,
         false, false, false, false, true},
        {"parachute_main", "Mk-2 Main Parachute", "Recovery", 120.0, 0.0, PropellantType::None,
         0.0, 0.0, 0.0, 0.0, 1.5, 0.55, 0.22, 0.0, 0.0, 0.0, 0.0, 0.0, 1450.0, 12.0, 520.0,
         false, false, true, false, false},
        {"heat_shield", "Ablative Heat Shield", "Recovery", 260.0, 0.0, PropellantType::None,
         0.0, 0.0, 0.0, 0.0, 2.6, 0.45, 0.34, 0.0, 0.0, 0.0, 0.0, 0.0, 2850.0, 16.0, 0.0,
         false, true, false, false, false},
        {"rcs_block", "Quad RCS Thruster Pack", "Control", 180.0, 0.0, PropellantType::None,
         0.0, 0.0, 0.0, 0.0, 2.4, 0.60, 0.24, 18'000.0, 4'500.0, 0.0, 20.0, 0.0, 1450.0, 14.0, 0.0,
         false, false, false, false, false},
        {"solar_panels", "Deployable Solar Array", "Power", 110.0, 0.0, PropellantType::None,
         0.0, 0.0, 0.0, 0.0, 2.2, 0.55, 0.22, 0.0, 0.0, 1'600.0, 0.0, 80.0, 1400.0, 12.0, 0.0,
         false, false, false, false, false},
        {"battery_pack", "Li-Ion Avionics Battery", "Power", 160.0, 0.0, PropellantType::None,
         0.0, 0.0, 0.0, 0.0, 2.2, 0.65, 0.22, 0.0, 0.0, 0.0, 5.0, 1'200.0, 1400.0, 12.0, 0.0,
         false, false, false, false, false},
        {"comms_antenna", "Deep-Space Dish", "Payload", 90.0, 0.0, PropellantType::None,
         0.0, 0.0, 0.0, 0.0, 1.6, 0.75, 0.28, 0.0, 0.0, 0.0, 25.0, 0.0, 1400.0, 12.0, 0.0,
         false, false, false, false, false},
        {"payload_science", "Orbital Science Lab", "Payload", 650.0, 0.0, PropellantType::None,
         0.0, 0.0, 0.0, 0.0, 2.4, 1.80, 0.24, 0.0, 0.0, 0.0, 90.0, 200.0, 1450.0, 12.0, 0.0,
         false, false, false, false, false},
        {"landing_legs", "Hydraulic Landing Legs", "Recovery", 210.0, 0.0, PropellantType::None,
         0.0, 0.0, 0.0, 0.0, 2.6, 0.75, 0.25, 0.0, 0.0, 0.0, 0.0, 0.0, 1500.0, 14.0, 0.0,
         false, false, false, true, false},
        {"tank_small", "FL-200 Upper Tank", "Fuel", 320.0, 2'600.0, PropellantType::Liquid,
         0.0, 0.0, 0.0, 0.0, 2.4, 2.20, 0.22, 0.0, 0.0, 0.0, 0.0, 0.0, 1450.0, 14.0, 0.0,
         false, false, false, false, false},
        {"tank_medium", "FL-600 Core Tank", "Fuel", 820.0, 7'200.0, PropellantType::Liquid,
         0.0, 0.0, 0.0, 0.0, 2.8, 4.20, 0.22, 0.0, 0.0, 0.0, 0.0, 0.0, 1450.0, 14.0, 0.0,
         false, false, false, false, false},
        {"tank_heavy", "FL-1400 Heavy Tank", "Fuel", 1'550.0, 16'000.0, PropellantType::Liquid,
         0.0, 0.0, 0.0, 0.0, 3.2, 6.00, 0.23, 0.0, 0.0, 0.0, 0.0, 0.0, 1450.0, 14.0, 0.0,
         false, false, false, false, false},
        {"decoupler", "Stage Decoupler", "Structure", 110.0, 0.0, PropellantType::None,
         0.0, 0.0, 0.0, 0.0, 2.6, 0.50, 0.22, 0.0, 0.0, 0.0, 0.0, 0.0, 1450.0, 14.0, 0.0,
         true, false, false, false, false},
        {"engine_vacuum", "RL-90 Vacuum Engine", "Engine", 380.0, 0.0, PropellantType::Liquid,
         68'000.0, 34'000.0, 385.0, 195.0, 2.0, 1.40, 0.26, 0.0, 0.0, 0.0, 0.0, 0.0, 1700.0, 14.0, 0.0,
         false, false, false, false, false},
        {"engine_lifter", "Vulcan-420 Booster", "Engine", 1'150.0, 0.0, PropellantType::Liquid,
         460'000.0, 410'000.0, 325.0, 290.0, 2.8, 2.10, 0.28, 0.0, 0.0, 0.0, 0.0, 0.0, 1800.0, 15.0, 0.0,
         false, false, false, false, false},
        {"engine_srb", "SRB-300 Solid Booster", "Engine", 950.0, 5'600.0, PropellantType::Solid,
         340'000.0, 305'000.0, 265.0, 240.0, 2.4, 4.50, 0.27, 0.0, 0.0, 0.0, 0.0, 0.0, 1800.0, 16.0, 0.0,
         false, false, false, false, false},
        {"engine_ion", "Hall-X Ion Drive", "Engine", 280.0, 650.0, PropellantType::Electric,
         12'000.0, 1'500.0, 2'800.0, 400.0, 1.8, 1.10, 0.24, 0.0, 0.0, 0.0, 1'400.0, 0.0, 1550.0, 12.0, 0.0,
         false, false, false, false, false}
    };
    return kCatalog;
}

const PartDef* findPartDef(const std::string& id) noexcept {
    for (const auto& def : getPartCatalog()) {
        if (id == def.id) return &def;
    }
    return nullptr;
}

std::vector<std::string> getPresetPartIds(int presetIdx) {
    switch (presetIdx) {
        case 1:
            return {"parachute_main", "capsule_mk1", "heat_shield", "rcs_block", "landing_legs",
                    "tank_small", "engine_vacuum", "decoupler", "tank_medium", "engine_vacuum",
                    "decoupler", "tank_heavy", "engine_lifter"};
        case 2:
            return {"docking_port", "parachute_main", "capsule_mk1", "heat_shield",
                    "solar_panels", "rcs_block", "tank_small", "engine_vacuum"};
        case 3:
            return {"comms_antenna", "capsule_mk1", "solar_panels", "battery_pack", "rcs_block",
                    "engine_ion", "decoupler", "tank_medium", "engine_vacuum", "decoupler",
                    "tank_heavy", "engine_lifter"};
        case 0:
        default:
            return {"parachute_main", "capsule_mk1", "heat_shield", "rcs_block",
                    "tank_small", "engine_vacuum", "decoupler", "tank_medium", "tank_medium", "engine_lifter"};
    }
}

const char* getPresetName(int presetIdx) noexcept {
    switch (presetIdx) {
        case 1: return "Artemis Lunar Explorer";
        case 2: return "Soyuz-C Rendezvous";
        case 3: return "Odyssey Interplanetary";
        case 0:
        default: return "Vanguard-II Orbital";
    }
}

std::vector<ActivePart> instantiatePartsFromIds(const std::vector<std::string>& ids) {
    std::vector<ActivePart> out;
    out.reserve(ids.size());
    int stage = 0;
    for (const auto& id : ids) {
        const auto* def = findPartDef(id);
        if (!def) continue;
        ActivePart p{};
        p.partId = def->id;
        p.stage = stage;
        p.fuelKg = def->fuelMassKg;
        p.maxFuelKg = def->fuelMassKg;
        p.ignited = false;
        out.push_back(std::move(p));
        if (def->isDecoupler) ++stage;
    }
    return out;
}

StackAnalysis analyzePartStack(const std::vector<ActivePart>& parts) noexcept {
    StackAnalysis out{};
    if (parts.empty()) return out;

    int maxStage = 0;
    double weightedY = 0.0;
    double yCursor = 0.0;
    for (auto it = parts.rbegin(); it != parts.rend(); ++it) {
        const auto* def = findPartDef(it->partId);
        if (!def) continue;
        const double m = def->dryMassKg + it->fuelKg;
        weightedY += m * (yCursor + def->heightM * 0.5);
        yCursor += def->heightM;
        out.wetMassKg += m;
        out.dryMassKg += def->dryMassKg;
        out.fuelMassKg += it->fuelKg;
        maxStage = std::max(maxStage, it->stage);
    }
    out.totalHeightM = yCursor;
    out.comFromBottomM = (out.wetMassKg > 0.0) ? (weightedY / out.wetMassKg) : 0.0;
    out.stageCount = maxStage + 1;

    for (int s = maxStage; s >= 0; --s) {
        double upperMass = 0.0, sDry = 0.0, sFuel = 0.0;
        double tVac = 0.0, tSl = 0.0, mDotVac = 0.0;
        for (const auto& p : parts) {
            const auto* def = findPartDef(p.partId);
            if (!def) continue;
            if (p.stage < s) {
                upperMass += def->dryMassKg + p.fuelKg;
            } else if (p.stage == s) {
                sDry += def->dryMassKg;
                sFuel += p.fuelKg;
                if (def->thrustVacN > 0.0 && def->ispVacS > 0.0) {
                    tVac += def->thrustVacN;
                    tSl += def->thrustSlN;
                    mDotVac += def->thrustVacN / (def->ispVacS * kStandardGravity);
                }
            }
        }
        const double sWet = upperMass + sDry + sFuel;
        const double sEnd = sWet - (tVac > 0.0 ? sFuel : 0.0);
        const double effIsp = (mDotVac > 0.0) ? (tVac / (mDotVac * kStandardGravity)) : 0.0;
        if (effIsp > 0.0 && sEnd > 0.0 && sWet > sEnd) {
            out.totalDeltaVVacMs += effIsp * kStandardGravity * std::log(sWet / sEnd);
        }
        if (s == maxStage && sWet > 0.0) {
            out.launchTwrSl = tSl / (sWet * kStandardGravity);
        }
    }
    return out;
}

}  // namespace orbital
