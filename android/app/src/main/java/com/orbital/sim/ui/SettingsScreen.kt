package com.orbital.sim.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.orbital.sim.data.SaveRepository
import com.orbital.sim.model.FlightMode
import com.orbital.sim.model.SimSettings
import com.orbital.sim.nativebridge.OrbitalEngineBridge
import com.orbital.sim.nativebridge.TelemetrySnapshot
import com.orbital.sim.ui.theme.OrbitalColors
import java.util.Locale

@Composable
fun SettingsScreen(
    engine: OrbitalEngineBridge,
    repository: SaveRepository,
    settings: SimSettings,
    telemetry: TelemetrySnapshot,
    activeMissionId: Int,
    onUpdateSettings: (SimSettings) -> Unit,
    onLoadedSave: () -> Unit
) {
    var saveSlots by remember { mutableStateOf(repository.listSaveSlots()) }
    var statusBanner by remember { mutableStateOf<String?>(null) }
    val rendererInfo = remember(engine) { engine.getRendererInfo() }

    LazyColumn(
        modifier = Modifier
            .fillMaxSize()
            .background(OrbitalColors.ObsidianBg)
            .padding(14.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        item {
            Text("SIMULATION SETTINGS & SAVES", color = OrbitalColors.TextPrimary, fontWeight = FontWeight.Bold, fontSize = 18.sp)
        }

        if (statusBanner != null) {
            item {
                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .background(OrbitalColors.PanelElevated, RoundedCornerShape(6.dp))
                        .border(1.dp, OrbitalColors.EmeraldNominal, RoundedCornerShape(6.dp))
                        .padding(10.dp)
                ) {
                    Text(statusBanner!!, color = OrbitalColors.EmeraldNominal, fontSize = 12.sp)
                }
            }
        }

        // Control Difficulty Mode
        item {
            SectionCard("FLIGHT CONTROL MODE") {
                FlightMode.entries.forEach { mode ->
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.SpaceBetween
                    ) {
                        Column(modifier = Modifier.weight(1f)) {
                            Text(mode.label, color = OrbitalColors.TextPrimary, fontWeight = FontWeight.SemiBold, fontSize = 13.sp)
                            Text(mode.summary, color = OrbitalColors.TextMuted, fontSize = 11.sp)
                        }
                        RadioButton(
                            selected = settings.flightMode == mode,
                            onClick = { onUpdateSettings(settings.copy(flightMode = mode)) },
                            colors = RadioButtonDefaults.colors(selectedColor = OrbitalColors.CyanAccent)
                        )
                    }
                }
            }
        }

        // Physics & Graphics Options
        item {
            SectionCard("PHYSICS ENGINE & ADAPTIVE GRAPHICS") {
                SettingToggleRow(
                    title = "Multi-Body N-Body Gravity Perturbations",
                    subtitle = "Sums gravitational pull from Helios, Terra, Luna, Ares, Vesta & Jove each RK4 substep.",
                    checked = settings.nBodyGravity,
                    onCheckedChange = { onUpdateSettings(settings.copy(nBodyGravity = it)) }
                )
                SettingToggleRow(
                    title = "Show Real-Time Performance Monitor",
                    subtitle = "Displays native C++20 physics step time (ms) and render FPS on the HUD.",
                    checked = settings.showPerfMonitor,
                    onCheckedChange = { onUpdateSettings(settings.copy(showPerfMonitor = it)) }
                )
                SettingToggleRow(
                    title = "Show Flight Guidance Hints",
                    subtitle = "Displays mission objective checklist and orbital maneuvering prompts.",
                    checked = settings.showHints,
                    onCheckedChange = { onUpdateSettings(settings.copy(showHints = it)) }
                )

                Spacer(Modifier.height(4.dp))
                Text("Adaptive Rendering Quality", color = OrbitalColors.TextPrimary, fontSize = 13.sp, fontWeight = FontWeight.SemiBold)
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
                    listOf(0 to "Battery", 1 to "Balanced", 2 to "High (90/120 Hz)").forEach { (lvl, label) ->
                        val active = settings.qualityLevel == lvl
                        OutlinedButton(
                            onClick = { onUpdateSettings(settings.copy(qualityLevel = lvl)) },
                            modifier = Modifier.weight(1f),
                            shape = RoundedCornerShape(6.dp),
                            colors = ButtonDefaults.outlinedButtonColors(
                                containerColor = if (active) OrbitalColors.CyanAccent else OrbitalColors.PanelElevated,
                                contentColor = if (active) OrbitalColors.ObsidianBg else OrbitalColors.TextPrimary
                            )
                        ) {
                            Text(label, fontSize = 11.sp, fontWeight = FontWeight.SemiBold)
                        }
                    }
                }
            }
        }

        // Persistent Simulation Save / Load Slots
        item {
            SectionCard("PERSISTENT FLIGHT SAVES (EXACT PHYSICAL STATE)") {
                val slotIds = listOf("autosave" to "Quick Autosave", "slot_1" to "Save Slot 1", "slot_2" to "Save Slot 2", "slot_3" to "Save Slot 3")
                slotIds.forEach { (slotId, defaultLabel) ->
                    val existing = saveSlots.find { it.slotId == slotId }
                    Row(
                        modifier = Modifier
                            .fillMaxWidth()
                            .background(OrbitalColors.PanelElevated, RoundedCornerShape(6.dp))
                            .padding(10.dp),
                        horizontalArrangement = Arrangement.SpaceBetween,
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Column(modifier = Modifier.weight(1f)) {
                            Text(defaultLabel, color = OrbitalColors.TextPrimary, fontWeight = FontWeight.SemiBold, fontSize = 13.sp)
                            Text(
                                if (existing != null) "Mission ${existing.missionId} • MET ${String.format(Locale.US, "%.0fs", existing.metS)} • ${existing.timestamp}"
                                else "Empty slot",
                                color = OrbitalColors.TextMuted,
                                fontSize = 11.sp,
                                fontFamily = FontFamily.Monospace
                            )
                        }
                        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                            OutlinedButton(
                                onClick = {
                                    val payload = engine.saveState()
                                    if (payload.isNotBlank()) {
                                        repository.saveSlot(slotId, defaultLabel, activeMissionId, "Active Vehicle", telemetry.metS, payload)
                                        saveSlots = repository.listSaveSlots()
                                        statusBanner = "Saved exact orbital state to $defaultLabel."
                                    }
                                },
                                shape = RoundedCornerShape(6.dp),
                                contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp)
                            ) { Text("SAVE", fontSize = 11.sp, color = OrbitalColors.CyanAccent) }

                            Button(
                                onClick = {
                                    val payload = repository.loadSlotPayload(slotId)
                                    if (payload != null && engine.loadState(payload)) {
                                        statusBanner = "Restored state from $defaultLabel."
                                        onLoadedSave()
                                    } else {
                                        statusBanner = "Failed to load $defaultLabel."
                                    }
                                },
                                enabled = existing != null,
                                colors = ButtonDefaults.buttonColors(containerColor = OrbitalColors.EmeraldNominal, contentColor = OrbitalColors.ObsidianBg),
                                shape = RoundedCornerShape(6.dp),
                                contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp)
                            ) { Text("LOAD", fontSize = 11.sp, fontWeight = FontWeight.Bold) }
                        }
                    }
                }
            }
        }

        // Hardware & Scientific Model Specification
        item {
            SectionCard("NATIVE RUNTIME & SCIENTIFIC CONSTANTS") {
                InfoLine("Graphics Backend", rendererInfo)
                InfoLine("Physics Core", "C++20 Fixed-Timestep RK4 (dt = 1/60s, sub-stepped)")
                InfoLine("Current Frame", String.format(Locale.US, "%.1f FPS | %.3f ms/step", telemetry.fps, telemetry.physicsStepMs))
                InfoLine("Gravity Constant", "G = 6.67430e-11 m^3 kg^-1 s^-2 (SI)")
                InfoLine("Solar System Scale", "1:10 planetary radii (g0 = 9.80665 m/s^2 preserved)")
            }
        }
    }
}

@Composable
private fun SectionCard(title: String, content: @Composable ColumnScope.() -> Unit) {
    Column(
        modifier = Modifier
            .fillMaxWidth()
            .background(OrbitalColors.PanelSurface, RoundedCornerShape(8.dp))
            .border(1.dp, OrbitalColors.HairlineBorder, RoundedCornerShape(8.dp))
            .padding(12.dp),
        verticalArrangement = Arrangement.spacedBy(8.dp)
    ) {
        Text(title, color = OrbitalColors.CyanAccent, fontSize = 11.sp, fontWeight = FontWeight.Bold, fontFamily = FontFamily.Monospace)
        content()
    }
}

@Composable
private fun SettingToggleRow(
    title: String,
    subtitle: String,
    checked: Boolean,
    onCheckedChange: (Boolean) -> Unit
) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically
    ) {
        Column(modifier = Modifier.weight(1f)) {
            Text(title, color = OrbitalColors.TextPrimary, fontSize = 13.sp, fontWeight = FontWeight.Medium)
            Text(subtitle, color = OrbitalColors.TextMuted, fontSize = 11.sp)
        }
        Spacer(Modifier.width(8.dp))
        Switch(
            checked = checked,
            onCheckedChange = onCheckedChange,
            colors = SwitchDefaults.colors(checkedThumbColor = OrbitalColors.ObsidianBg, checkedTrackColor = OrbitalColors.CyanAccent)
        )
    }
}

@Composable
private fun InfoLine(label: String, value: String) {
    Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
        Text(label, color = OrbitalColors.TextMuted, fontSize = 11.sp)
        Text(value, color = OrbitalColors.TextPrimary, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
    }
}
