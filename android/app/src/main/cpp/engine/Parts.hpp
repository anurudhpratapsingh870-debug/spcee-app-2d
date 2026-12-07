#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace orbital {

enum class PropellantType : std::uint8_t {
    None = 0,
    Liquid = 1,
    Solid = 2,
    Electric = 3
};

struct PartDef {
    const char* id;
    const char* name;
    const char* category;
    double dryMassKg;
    double fuelMassKg;
    PropellantType fuelType;
    double thrustVacN;
    double thrustSlN;
    double ispVacS;
    double ispSlS;
    double widthM;
    double heightM;
    double dragCoeff;
    double rcsTorqueNm;
    double rcsThrustN;
    double powerGenW;
    double powerDrawW;
    double batteryWh;
    double maxTempK;
    double maxGLoad;
    double parachuteAreaM2;
    bool isDecoupler;
    bool isHeatShield;
    bool isParachute;
    bool isLandingLeg;
    bool isDockingPort;
};

struct ActivePart {
    std::string partId;
    int stage{0};
    double fuelKg{0.0};
    double maxFuelKg{0.0};
    bool ignited{false};
    double localYFromBottomM{0.0};
};

struct StackAnalysis {
    double wetMassKg{0.0};
    double dryMassKg{0.0};
    double fuelMassKg{0.0};
    double totalDeltaVVacMs{0.0};
    double launchTwrSl{0.0};
    double totalHeightM{0.0};
    double comFromBottomM{0.0};
    int stageCount{1};
};

const PartDef* findPartDef(const std::string& id) noexcept;
const std::vector<PartDef>& getPartCatalog() noexcept;
std::vector<std::string> getPresetPartIds(int presetIdx);
const char* getPresetName(int presetIdx) noexcept;
std::vector<ActivePart> instantiatePartsFromIds(const std::vector<std::string>& ids);
StackAnalysis analyzePartStack(const std::vector<ActivePart>& parts) noexcept;

}  // namespace orbital
