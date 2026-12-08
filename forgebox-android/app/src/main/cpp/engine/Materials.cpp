#include "Materials.hpp"

namespace forgebox {

const std::vector<PartDef>& getPartCatalog() noexcept {
    static const std::vector<PartDef> kCatalog = {
        {
            "beam_steel_long", "Steel Chassis Beam (3.0m)", "Structure",
            ShapeType::Box, MaterialId::Steel, 3.0, 0.36, 0.0,
            ActuatorType::None, SignalChannel::None, 0.0,
            {{-1.35, 0.0}, {-0.68, 0.0}, {0.0, 0.0}, {0.68, 0.0}, {1.35, 0.0}}
        },
        {
            "beam_steel_short", "Steel Strut (1.6m)", "Structure",
            ShapeType::Box, MaterialId::Steel, 1.6, 0.32, 0.0,
            ActuatorType::None, SignalChannel::None, 0.0,
            {{-0.68, 0.0}, {0.0, 0.0}, {0.68, 0.0}}
        },
        {
            "plank_oak", "Reinforced Oak Timber (2.4m)", "Structure",
            ShapeType::Box, MaterialId::Oak, 2.4, 0.32, 0.0,
            ActuatorType::None, SignalChannel::None, 0.0,
            {{-1.05, 0.0}, {0.0, 0.0}, {1.05, 0.0}}
        },
        {
            "frame_alu", "Aluminum Truss Box (1.2m)", "Structure",
            ShapeType::Box, MaterialId::Aluminum, 1.2, 1.0, 0.0,
            ActuatorType::None, SignalChannel::None, 0.0,
            {{-0.5, 0.0}, {0.5, 0.0}, {0.0, 0.4}, {0.0, -0.4}, {0.0, 0.0}}
        },
        {
            "ballast_iron", "Cast-Iron Counterweight", "Structure",
            ShapeType::Box, MaterialId::CastIron, 0.85, 0.85, 0.0,
            ActuatorType::None, SignalChannel::None, 0.0,
            {{0.0, 0.0}, {-0.32, 0.0}, {0.32, 0.0}, {0.0, 0.32}, {0.0, -0.32}}
        },
        {
            "boulder_payload", "Steel Wrecking Sphere", "Payload",
            ShapeType::Circle, MaterialId::CastIron, 0.8, 0.8, 0.42,
            ActuatorType::None, SignalChannel::None, 0.0,
            {{0.0, 0.0}}
        },
        {
            "wheel_drive", "Motorized Off-Road Wheel", "Mobility",
            ShapeType::Circle, MaterialId::Rubber, 1.1, 1.1, 0.55,
            ActuatorType::WheelMotor, SignalChannel::Drive, 2600.0,
            {{0.0, 0.0}}
        },
        {
            "wheel_heavy", "Heavy Crawler Tire", "Mobility",
            ShapeType::Circle, MaterialId::Rubber, 1.5, 1.5, 0.75,
            ActuatorType::WheelMotor, SignalChannel::Drive, 4400.0,
            {{0.0, 0.0}}
        },
        {
            "thruster_rocket", "Solid Pulse Thruster", "Propulsion",
            ShapeType::Box, MaterialId::Steel, 0.90, 0.42, 0.0,
            ActuatorType::RocketThruster, SignalChannel::ChannelA, 7800.0,
            {{-0.35, 0.0}, {0.0, 0.0}, {0.35, 0.0}}
        },
        {
            "magnet_lifter", "Industrial Electromagnet", "Actuators",
            ShapeType::Box, MaterialId::Steel, 0.85, 0.50, 0.0,
            ActuatorType::Electromagnet, SignalChannel::ChannelB, 6500.0,
            {{0.0, 0.15}, {0.0, -0.15}}
        },
        {
            "explosive_canister", "Demolition Charge", "Special",
            ShapeType::Box, MaterialId::Explosive, 0.72, 0.72, 0.0,
            ActuatorType::ExplosiveCharge, SignalChannel::ChannelD, 14000.0,
            {{0.0, 0.0}, {0.0, -0.28}, {0.0, 0.28}}
        },
        {
            "sensor_proximity", "Optical Proximity Sensor", "Logic",
            ShapeType::Box, MaterialId::Aluminum, 0.55, 0.40, 0.0,
            ActuatorType::ProximitySensor, SignalChannel::ChannelC, 3.8,
            {{0.0, 0.0}}
        }
    };
    return kCatalog;
}

const PartDef* findPartDef(const std::string& id) noexcept {
    for (const auto& def : getPartCatalog()) {
        if (id == def.id) return &def;
    }
    return nullptr;
}

}  // namespace forgebox
