package com.orbital.sim.model

import kotlin.math.ln

enum class NavTab(val label: String) { Flight("Flight"), Spacecraft("Spacecraft"), Missions("Missions"), Map("Map"), Settings("Settings") }

enum class FlightMode(val code: Int, val label: String, val summary: String) {
    Beginner(0, "Beginner", "Stabilized controls with Auto-Orbit & Auto-Landing assistance"),
    Assisted(1, "Assisted", "Prograde/Retrograde SAS, Circularize, Maneuver & Auto-Dock"),
    Realistic(2, "Realistic", "Full manual attitude, staging, RCS docking & manual re-entry")
}

enum class AutopilotMode(val code: Int, val label: String) {
    Off(0, "Off"), Stabilize(1, "SAS"), Prograde(2, "Prograde"), Retrograde(3, "Retrograde"),
    RadialIn(4, "Radial In"), RadialOut(5, "Radial Out"), TargetPrograde(6, "Target +"),
    TargetRetrograde(7, "Target -"), Maneuver(8, "Exec Node"), AutoOrbit(9, "Auto-Orbit"),
    AutoCircularize(10, "Circularize"), AutoLand(11, "Auto-Land"), AutoDock(12, "Auto-Dock")
}

data class MissionInfo(
    val id: Int, val number: Int, val title: String, val subtitle: String,
    val difficulty: String, val description: String, val hint: String, val rewardFunds: Int, val unlockTier: Int
)

data class PartInfo(
    val id: String, val name: String, val category: String, val dryMassKg: Double, val fuelMassKg: Double,
    val thrustVacN: Double, val thrustSlN: Double, val ispVacS: Double, val heightM: Double,
    val isDecoupler: Boolean = false, val cost: Int, val unlockTier: Int
)

data class CraftBlueprint(val id: String, val name: String, val partIds: List<String>)
data class CraftStats(
    val wetMassKg: Double, val dryMassKg: Double, val fuelMassKg: Double, val totalDeltaVMs: Double,
    val launchTwr: Double, val heightM: Double, val comFromBottomM: Double, val totalCost: Int, val stageCount: Int
)
data class SaveSlotMeta(val slotId: String, val label: String, val timestamp: String, val missionId: Int, val craftName: String, val metS: Double)
data class CareerState(val sandboxUnrestricted: Boolean = false, val funds: Int = 45_000, val unlockTier: Int = 0, val completedMissionIds: Set<Int> = emptySet())
data class SimSettings(val flightMode: FlightMode = FlightMode.Assisted, val nBodyGravity: Boolean = false, val qualityLevel: Int = 2, val showPerfMonitor: Boolean = true, val showHints: Boolean = true)

object OrbitalCatalog {
    const val G0 = 9.80665

    val missions: List<MissionInfo> = listOf(
        MissionInfo(1, 1, "Basic Spaceflight", "Suborbital Ascent & Control", "Training",
            "Ignite the booster, control attitude, stage spent hardware, and climb past 50 km.",
            "Raise Throttle to 100% and maintain upright ascent. Tap Stage when first stage empties.", 15_000, 1),
        MissionInfo(2, 2, "Achieve Orbit", "Gravity Turn & Circularization", "Training",
            "Launch from Terra, execute an eastward gravity turn, and achieve a stable orbit (Pe > 95 km).",
            "Pitch east after 8 km. Cut throttle once Apoapsis > 130 km, coast to Ap, then burn Prograde.", 25_000, 1),
        MissionInfo(3, 3, "Orbital Maneuvers", "Hohmann Transfer & Return", "Standard",
            "From 150 km LEO, transfer to > 420 km circular orbit and return to low orbit.",
            "Use Map to plan a prograde Hohmann burn, circularize at Ap, then burn retrograde to return.", 32_000, 1),
        MissionInfo(4, 4, "Lunar Exploration", "Trans-Lunar Injection & Landing", "Advanced",
            "Leave Terra orbit, capture into Lunar orbit, deploy landing legs, and touch down softly.",
            "Burn ~920 m/s prograde toward Luna, brake at Lunar Pe, then descend below 10 m/s.", 55_000, 2),
        MissionInfo(5, 5, "Space Station Docking", "Orbital Rendezvous & Capture", "Advanced",
            "Match relative velocity (< 1.5 m/s) with Orbital Station Alpha, align port (< 15 deg), and dock.",
            "Enable RCS and null lateral drift before closing gently toward the illuminated docking collar.", 45_000, 2),
        MissionInfo(6, 6, "Atmospheric Re-entry", "Heat Shielding & Parachute Recovery", "Standard",
            "Deorbit from 140 km, hold heat shield retrograde through peak heating, deploy chute, and land.",
            "Drop Periapsis below 30 km, lock Retrograde SAS, and deploy Parachute below 12 km.", 30_000, 1),
        MissionInfo(7, 7, "Interplanetary Travel", "Terra to Ares Transfer & Capture", "Expert",
            "Escape Terra SOI, plan a heliocentric transfer to Ares, and capture into Ares orbit.",
            "Exceed Terra escape velocity, open Map to place a Maneuver Node, and capture at Ares Pe.", 85_000, 3),
        MissionInfo(0, 0, "Sandbox Free-Flight", "Unrestricted Solar System", "Open",
            "Fly any custom spacecraft across Terra, Luna, Ares, Vesta, Jove, and Orbital Station Alpha.",
            "Full component catalog unlocked. Experiment with N-body gravity and gravity assists.", 0, 0)
    )

    val parts: List<PartInfo> = listOf(
        PartInfo("capsule_mk1", "Mk-1 Command Capsule", "Command", 950.0, 0.0, 0.0, 0.0, 0.0, 2.0, false, 4500, 0),
        PartInfo("docking_port", "APAS Docking Port", "Control", 140.0, 0.0, 0.0, 0.0, 0.0, 0.65, false, 2800, 1),
        PartInfo("parachute_main", "Mk-2 Main Parachute", "Recovery", 120.0, 0.0, 0.0, 0.0, 0.0, 0.55, false, 1200, 0),
        PartInfo("heat_shield", "Ablative Heat Shield", "Recovery", 260.0, 0.0, 0.0, 0.0, 0.0, 0.45, false, 1800, 0),
        PartInfo("rcs_block", "Quad RCS Thruster Pack", "Control", 180.0, 0.0, 0.0, 0.0, 0.0, 0.60, false, 2200, 0),
        PartInfo("solar_panels", "Deployable Solar Array", "Power", 110.0, 0.0, 0.0, 0.0, 0.0, 0.55, false, 2600, 1),
        PartInfo("battery_pack", "Li-Ion Avionics Battery", "Power", 160.0, 0.0, 0.0, 0.0, 0.0, 0.65, false, 1600, 0),
        PartInfo("comms_antenna", "Deep-Space Dish", "Payload", 90.0, 0.0, 0.0, 0.0, 0.0, 0.75, false, 1900, 1),
        PartInfo("payload_science", "Orbital Science Lab", "Payload", 650.0, 0.0, 0.0, 0.0, 0.0, 1.80, false, 5200, 1),
        PartInfo("landing_legs", "Hydraulic Landing Legs", "Recovery", 210.0, 0.0, 0.0, 0.0, 0.0, 0.75, false, 2100, 0),
        PartInfo("tank_small", "FL-200 Upper Tank", "Fuel", 320.0, 2600.0, 0.0, 0.0, 0.0, 2.20, false, 1600, 0),
        PartInfo("tank_medium", "FL-600 Core Tank", "Fuel", 820.0, 7200.0, 0.0, 0.0, 0.0, 4.20, false, 3400, 0),
        PartInfo("tank_heavy", "FL-1400 Heavy Tank", "Fuel", 1550.0, 16000.0, 0.0, 0.0, 0.0, 6.00, false, 6200, 1),
        PartInfo("decoupler", "Stage Decoupler", "Structure", 110.0, 0.0, 0.0, 0.0, 0.0, 0.50, true, 900, 0),
        PartInfo("engine_vacuum", "RL-90 Vacuum Engine", "Engine", 380.0, 0.0, 68_000.0, 34_000.0, 385.0, 1.40, false, 3900, 0),
        PartInfo("engine_lifter", "Vulcan-420 Booster", "Engine", 1150.0, 0.0, 460_000.0, 410_000.0, 325.0, 2.10, false, 6800, 0),
        PartInfo("engine_srb", "SRB-300 Solid Booster", "Engine", 950.0, 5600.0, 340_000.0, 305_000.0, 265.0, 4.50, false, 3200, 0),
        PartInfo("engine_ion", "Hall-X Ion Drive", "Engine", 280.0, 650.0, 12_000.0, 1_500.0, 2800.0, 1.10, false, 8400, 2)
    )

    val presetBlueprints: List<CraftBlueprint> = listOf(
        CraftBlueprint("vanguard", "Vanguard-II Orbital", listOf(
            "parachute_main", "capsule_mk1", "heat_shield", "rcs_block",
            "tank_small", "engine_vacuum", "decoupler", "tank_medium", "tank_medium", "engine_lifter"
        )),
        CraftBlueprint("artemis", "Artemis Lunar Explorer", listOf(
            "parachute_main", "capsule_mk1", "heat_shield", "rcs_block", "landing_legs",
            "tank_small", "engine_vacuum", "decoupler", "tank_medium", "engine_vacuum",
            "decoupler", "tank_heavy", "engine_lifter"
        )),
        CraftBlueprint("soyuz_c", "Soyuz-C Rendezvous", listOf(
            "docking_port", "parachute_main", "capsule_mk1", "heat_shield",
            "solar_panels", "rcs_block", "tank_small", "engine_vacuum"
        )),
        CraftBlueprint("odyssey", "Odyssey Interplanetary", listOf(
            "comms_antenna", "capsule_mk1", "solar_panels", "battery_pack", "rcs_block",
            "engine_ion", "decoupler", "tank_medium", "engine_vacuum", "decoupler", "tank_heavy", "engine_lifter"
        ))
    )

    fun evaluateCraft(partIds: List<String>): CraftStats {
        val partMap = parts.associateBy { it.id }
        val staged = mutableListOf<Pair<PartInfo, Int>>()
        var stage = 0
        for (id in partIds) {
            val def = partMap[id] ?: continue
            staged.add(def to stage)
            if (def.isDecoupler) stage++
        }
        var wet = 0.0; var dry = 0.0; var fuel = 0.0; var cost = 0; var height = 0.0; var weightedY = 0.0
        for ((def, _) in staged.asReversed()) {
            val m = def.dryMassKg + def.fuelMassKg
            weightedY += m * (height + def.heightM * 0.5)
            height += def.heightM; wet += m; dry += def.dryMassKg; fuel += def.fuelMassKg; cost += def.cost
        }
        val maxStage = staged.maxOfOrNull { it.second } ?: 0
        var totalDv = 0.0; var launchTwr = 0.0
        for (s in maxStage downTo 0) {
            val upperMass = staged.filter { it.second < s }.sumOf { it.first.dryMassKg + it.first.fuelMassKg }
            val sParts = staged.filter { it.second == s }.map { it.first }
            val sDry = sParts.sumOf { it.dryMassKg }; val sFuel = sParts.sumOf { it.fuelMassKg }
            val tVac = sParts.sumOf { it.thrustVacN }; val tSl = sParts.sumOf { it.thrustSlN }
            val mDot = sParts.sumOf { if (it.ispVacS > 0.0) it.thrustVacN / (it.ispVacS * G0) else 0.0 }
            val sWet = upperMass + sDry + sFuel
            val sEnd = sWet - (if (tVac > 0.0) sFuel else 0.0)
            val isp = if (mDot > 0.0) tVac / (mDot * G0) else 0.0
            if (isp > 0.0 && sEnd > 0.0 && sWet > sEnd) totalDv += isp * G0 * ln(sWet / sEnd)
            if (s == maxStage && sWet > 0.0) launchTwr = tSl / (sWet * G0)
        }
        return CraftStats(wet, dry, fuel, totalDv, launchTwr, height, if (wet > 0.0) weightedY / wet else 0.0, cost, maxStage + 1)
    }
}
