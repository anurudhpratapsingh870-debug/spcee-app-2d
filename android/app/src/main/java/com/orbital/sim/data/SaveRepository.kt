package com.orbital.sim.data

import android.content.Context
import com.orbital.sim.model.*
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

class SaveRepository(context: Context) {
    private val prefs = context.getSharedPreferences("orbital_prefs_v1", Context.MODE_PRIVATE)
    private val savesDir: File = File(context.filesDir, "orbital_saves").apply { mkdirs() }
    private val dateFmt = SimpleDateFormat("yyyy-MM-dd HH:mm", Locale.US)

    fun saveSlot(slotId: String, label: String, missionId: Int, craftName: String, metS: Double, payload: String) {
        File(savesDir, "$slotId.orb").writeText(payload)
        prefs.edit().putString("slot_meta_$slotId", "$label|$missionId|$craftName|${dateFmt.format(Date())}|$metS").apply()
    }

    fun loadSlotPayload(slotId: String): String? {
        val f = File(savesDir, "$slotId.orb")
        return if (f.exists()) f.readText() else null
    }

    fun listSaveSlots(): List<SaveSlotMeta> = listOf("autosave", "slot_1", "slot_2", "slot_3").mapNotNull { id ->
        val p = (prefs.getString("slot_meta_$id", null) ?: return@mapNotNull null).split("|")
        if (p.size < 5) null else SaveSlotMeta(id, p[0], p[3], p[1].toIntOrNull() ?: 1, p[2], p[4].toDoubleOrNull() ?: 0.0)
    }

    fun saveCustomBlueprint(bp: CraftBlueprint) {
        val list = loadCustomBlueprints().filterNot { it.id == bp.id } + bp
        prefs.edit().putString("custom_blueprints", list.joinToString("\n") { "${it.id}|${it.name}|${it.partIds.joinToString(",")}" }).apply()
    }

    fun loadCustomBlueprints(): List<CraftBlueprint> {
        val raw = prefs.getString("custom_blueprints", "") ?: ""
        if (raw.isBlank()) return emptyList()
        return raw.lines().mapNotNull { line ->
            val p = line.split("|")
            if (p.size < 3) null else CraftBlueprint(p[0], p[1], p[2].split(",").filter { it.isNotBlank() })
        }
    }

    fun loadSettings(): SimSettings = SimSettings(
        flightMode = FlightMode.entries.getOrElse(prefs.getInt("flight_mode", 1)) { FlightMode.Assisted },
        nBodyGravity = prefs.getBoolean("nbody_gravity", false),
        qualityLevel = prefs.getInt("quality_level", 2),
        showPerfMonitor = prefs.getBoolean("show_perf", true),
        showHints = prefs.getBoolean("show_hints", true)
    )

    fun saveSettings(s: SimSettings) {
        prefs.edit()
            .putInt("flight_mode", s.flightMode.code)
            .putBoolean("nbody_gravity", s.nBodyGravity)
            .putInt("quality_level", s.qualityLevel)
            .putBoolean("show_perf", s.showPerfMonitor)
            .putBoolean("show_hints", s.showHints)
            .apply()
    }

    fun loadCareer(): CareerState = CareerState(
        sandboxUnrestricted = prefs.getBoolean("sandbox_mode", false),
        funds = prefs.getInt("career_funds", 45_000),
        unlockTier = prefs.getInt("career_tier", 0),
        completedMissionIds = (prefs.getString("completed_missions", "") ?: "").split(",").mapNotNull { it.toIntOrNull() }.toSet()
    )

    fun saveCareer(c: CareerState) {
        prefs.edit()
            .putBoolean("sandbox_mode", c.sandboxUnrestricted)
            .putInt("career_funds", c.funds)
            .putInt("career_tier", c.unlockTier)
            .putString("completed_missions", c.completedMissionIds.joinToString(","))
            .apply()
    }
}
