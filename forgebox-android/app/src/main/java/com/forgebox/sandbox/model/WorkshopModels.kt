package com.forgebox.sandbox.model

enum class PartCategory(val label: String) {
    Chassis("Chassis & Frames"),
    Wheels("Wheels & Drive"),
    Actuators("Thrusters & Magnets"),
    Special("Sensors, Payloads & Charges")
}

data class WorkshopPartSpec(
    val id: String,
    val name: String,
    val category: PartCategory,
    val subtitle: String,
    val massHint: String
)

enum class WorkshopToolMode(val label: String, val jointTypeCode: Int?) {
    MoveSnap("Move & Snap", 0),
    WeldJoint("Weld Joint", 0),
    HingeJoint("Hinge Pivot", 1),
    MotorAxle("Motor Axle", 2),
    HydraulicPiston("Hydraulic Piston", 3),
    SuspensionSpring("Coil Spring", 4),
    DistanceRope("Steel Cable", 5)
}

enum class ArenaSpec(val id: Int, val title: String, val gravityLabel: String) {
    FlatProvingGround(0, "Flat Proving Ground", "9.81 m/s²"),
    SuspensionRampCourse(1, "Suspension Ramp Course", "9.81 m/s²"),
    DemolitionPit(2, "Demolition Target Pit", "9.81 m/s²"),
    ZeroGBay(3, "Zero-G Orbital Bay", "0.00 m/s²")
}

enum class StarterContraptionSpec(val index: Int, val title: String, val summary: String) {
    Rover(0, "All-Terrain Rover", "Motorized 2-wheel rover + rocket booster on ramp course"),
    Catapult(1, "Hydraulic Catapult", "Counterweight & Channel A hydraulic arm vs crate tower"),
    Crane(2, "Electromagnet Crane", "Mobile crane with hydraulic boom & Channel B magnet"),
    RocketSled(3, "Twin-Booster Sled", "High-impulse rocket sled with Channel D demolition charge")
}

data class NativeTelemetrySnapshot(
    val simTimeS: Double = 0.0,
    val timeScale: Double = 0.0,
    val isPlaying: Boolean = false,
    val arenaId: Int = 1,
    val bodyCount: Int = 0,
    val jointCount: Int = 0,
    val brokenJointsCount: Int = 0,
    val totalMassKg: Double = 0.0,
    val maxSpeedMs: Double = 0.0,
    val maxStressRatio: Double = 0.0,
    val selectedBodyId: Int = -1,
    val selectedBodyMassKg: Double = 0.0,
    val selectedBodyAngleDeg: Double = 0.0,
    val selectedBodyChannel: Int = 0,
    val fps: Double = 60.0
) {
    companion object {
        fun fromDoubleArray(arr: DoubleArray): NativeTelemetrySnapshot {
            if (arr.size < 15) return NativeTelemetrySnapshot()
            return NativeTelemetrySnapshot(
                simTimeS = arr[0],
                timeScale = arr[1],
                isPlaying = arr[2] > 0.5,
                arenaId = arr[3].toInt(),
                bodyCount = arr[4].toInt(),
                jointCount = arr[5].toInt(),
                brokenJointsCount = arr[6].toInt(),
                totalMassKg = arr[7],
                maxSpeedMs = arr[8],
                maxStressRatio = arr[9],
                selectedBodyId = arr[10].toInt(),
                selectedBodyMassKg = arr[11],
                selectedBodyAngleDeg = arr[12],
                selectedBodyChannel = arr[13].toInt(),
                fps = arr[14]
            )
        }
    }
}

val WorkshopCatalog: List<WorkshopPartSpec> = listOf(
    WorkshopPartSpec("beam_steel_long", "3m Steel I-Beam", PartCategory.Chassis, "5 sockets • High tensile", "238 kg"),
    WorkshopPartSpec("beam_steel_short", "1.6m Steel Strut", PartCategory.Chassis, "3 sockets • Rigid brace", "116 kg"),
    WorkshopPartSpec("frame_alu", "1m Aluminum Box", PartCategory.Chassis, "5 sockets • Lightweight", "95 kg"),
    WorkshopPartSpec("plank_oak", "2.2m Oak Plank", PartCategory.Chassis, "3 sockets • Light timber", "42 kg"),
    WorkshopPartSpec("wheel_drive", "Drive Tire 0.50m", PartCategory.Wheels, "Motorized high-grip rubber", "102 kg"),
    WorkshopPartSpec("wheel_heavy", "Off-Road Tire 0.68m", PartCategory.Wheels, "High-torque crawler wheel", "189 kg"),
    WorkshopPartSpec("thruster_rocket", "Solid Rocket Pod", PartCategory.Actuators, "4.5 kN thrust • Channel A", "32 kg"),
    WorkshopPartSpec("magnet_lifter", "Electromagnet Head", PartCategory.Actuators, "5.2 kN pull • Channel B", "91 kg"),
    WorkshopPartSpec("sensor_proximity", "Optical Laser Sensor", PartCategory.Special, "4.5m beam -> Auto Ch C", "11 kg"),
    WorkshopPartSpec("explosive_canister", "Demolition Charge", PartCategory.Special, "8.5 kN·s blast • Channel D", "42 kg"),
    WorkshopPartSpec("ballast_iron", "Cast-Iron Counterweight", PartCategory.Special, "Ferromagnetic heavy block", "242 kg"),
    WorkshopPartSpec("boulder_payload", "Granite Test Boulder", PartCategory.Special, "Spherical impact payload", "181 kg")
)
