#pragma once

#include "Vec2.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace forgebox {

enum class MaterialId : std::uint8_t {
    Steel = 0,
    Aluminum = 1,
    Oak = 2,
    Rubber = 3,
    CastIron = 4,
    Explosive = 5,
    Concrete = 6
};

struct MaterialDef {
    MaterialId id{MaterialId::Steel};
    const char* name{"Steel"};
    double densityKgM2{180.0};
    double friction{0.55};
    double restitution{0.18};
    float colorR{0.62f}, colorG{0.68f}, colorB{0.76f};
};

inline constexpr std::array<MaterialDef, 7> kMaterials{{
    {MaterialId::Steel, "Steel", 220.0, 0.52, 0.15, 0.62f, 0.68f, 0.76f},
    {MaterialId::Aluminum, "Aluminum", 95.0, 0.45, 0.20, 0.78f, 0.83f, 0.89f},
    {MaterialId::Oak, "Oak", 68.0, 0.60, 0.22, 0.65f, 0.45f, 0.28f},
    {MaterialId::Rubber, "Rubber", 130.0, 1.35, 0.55, 0.16f, 0.19f, 0.23f},
    {MaterialId::CastIron, "Cast Iron", 420.0, 0.58, 0.08, 0.34f, 0.38f, 0.44f},
    {MaterialId::Explosive, "Explosive", 140.0, 0.50, 0.12, 0.88f, 0.26f, 0.22f},
    {MaterialId::Concrete, "Concrete", 300.0, 0.75, 0.10, 0.18f, 0.23f, 0.30f}
}};

inline const MaterialDef& getMaterial(MaterialId id) noexcept {
    const auto idx = static_cast<std::size_t>(id);
    return kMaterials[idx < kMaterials.size() ? idx : 0];
}

enum class ShapeType : std::uint8_t {
    Box = 0,
    Circle = 1
};

enum class ActuatorType : std::uint8_t {
    None = 0,
    WheelMotor = 1,
    RocketThruster = 2,
    Electromagnet = 3,
    ExplosiveCharge = 4,
    ProximitySensor = 5
};

enum class SignalChannel : std::uint8_t {
    None = 0,
    Drive = 1,
    ChannelA = 2,
    ChannelB = 3,
    ChannelC = 4,
    ChannelD = 5
};

struct PartDef {
    const char* id;
    const char* name;
    const char* category;
    ShapeType shape;
    MaterialId material;
    double widthM;
    double heightM;
    double radiusM;
    ActuatorType actuator;
    SignalChannel defaultChannel;
    double defaultPower;  // torque N*m, thrust N, magnet force N, blast impulse N*s, or sensor range m
    std::vector<Vec2> sockets;
};

const std::vector<PartDef>& getPartCatalog() noexcept;
const PartDef* findPartDef(const std::string& id) noexcept;

}  // namespace forgebox
