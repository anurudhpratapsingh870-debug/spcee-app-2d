package com.orbital.sim.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.orbital.sim.data.SaveRepository
import com.orbital.sim.model.CareerState
import com.orbital.sim.model.CraftBlueprint
import com.orbital.sim.model.OrbitalCatalog
import com.orbital.sim.model.PartInfo
import com.orbital.sim.ui.theme.OrbitalColors
import java.util.Locale

@Composable
fun SpacecraftBuilderScreen(
    repository: SaveRepository,
    career: CareerState,
    initialParts: List<String>,
    onLaunchCraft: (List<String>) -> Unit
) {
    var stack by remember { mutableStateOf(initialParts.ifEmpty { OrbitalCatalog.presetBlueprints.first().partIds }) }
    var selectedCategory by remember { mutableStateOf("All") }
    var craftName by remember { mutableStateOf("Custom Launcher") }
    var savedBlueprints by remember { mutableStateOf(repository.loadCustomBlueprints()) }
    var saveStatus by remember { mutableStateOf<String?>(null) }

    val stats = remember(stack) { OrbitalCatalog.evaluateCraft(stack) }
    val partMap = remember { OrbitalCatalog.parts.associateBy { it.id } }
    val categories = remember { listOf("All", "Command", "Fuel", "Engine", "Recovery", "Control", "Structure", "Power", "Payload") }
    val filteredParts = remember(selectedCategory) {
        if (selectedCategory == "All") OrbitalCatalog.parts
        else OrbitalCatalog.parts.filter { it.category == selectedCategory }
    }

    val canAfford = career.sandboxUnrestricted || stats.totalCost <= career.funds
    val hasCommand = stack.any { it == "capsule_mk1" }
    val canLaunch = stack.isNotEmpty() && hasCommand && canAfford

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(OrbitalColors.ObsidianBg)
            .padding(14.dp),
        verticalArrangement = Arrangement.spacedBy(10.dp)
    ) {
        // Header & Launch Action
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Column {
                Text("SPACECRAFT ASSEMBLY", color = OrbitalColors.TextPrimary, fontWeight = FontWeight.Bold, fontSize = 18.sp)
                Text(
                    if (career.sandboxUnrestricted) "Sandbox Mode — All 18 Components Unlocked"
                    else "Career Tier ${career.unlockTier}  |  Budget: $${String.format(Locale.US, "%,d", career.funds)}",
                    color = OrbitalColors.TextMuted, fontSize = 12.sp
                )
            }
            Button(
                onClick = { onLaunchCraft(stack) },
                enabled = canLaunch,
                colors = ButtonDefaults.buttonColors(containerColor = OrbitalColors.CyanAccent, contentColor = OrbitalColors.ObsidianBg),
                shape = RoundedCornerShape(8.dp)
            ) {
                Icon(Icons.Default.RocketLaunch, contentDescription = null, modifier = Modifier.size(18.dp))
                Spacer(Modifier.width(6.dp))
                Text("LAUNCH", fontWeight = FontWeight.Bold)
            }
        }

        // Engineering Readout Bar
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .background(OrbitalColors.PanelSurface, RoundedCornerShape(8.dp))
                .border(1.dp, OrbitalColors.HairlineBorder, RoundedCornerShape(8.dp))
                .padding(horizontal = 12.dp, vertical = 10.dp),
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            MetricCell("TOTAL Δv", String.format(Locale.US, "%.0f m/s", stats.totalDeltaVMs),
                if (stats.totalDeltaVMs >= 3200.0) OrbitalColors.EmeraldNominal else OrbitalColors.AmberCaution)
            MetricCell("LAUNCH TWR", String.format(Locale.US, "%.2f", stats.launchTwr),
                if (stats.launchTwr >= 1.15) OrbitalColors.EmeraldNominal else OrbitalColors.CrimsonCritical)
            MetricCell("WET MASS", String.format(Locale.US, "%.1f t", stats.wetMassKg / 1000.0), OrbitalColors.TextPrimary)
            MetricCell("STAGES", "${stats.stageCount}", OrbitalColors.CyanAccent)
            MetricCell("CoM / H", String.format(Locale.US, "%.1f/%.1fm", stats.comFromBottomM, stats.heightM), OrbitalColors.TextMuted)
            MetricCell("COST", "$${String.format(Locale.US, "%,d", stats.totalCost)}",
                if (canAfford) OrbitalColors.TextPrimary else OrbitalColors.CrimsonCritical)
        }

        // Preset & Saved Blueprints Bar
        LazyRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
            items(OrbitalCatalog.presetBlueprints) { bp ->
                OutlinedButton(
                    onClick = { stack = bp.partIds; craftName = bp.name; saveStatus = null },
                    shape = RoundedCornerShape(6.dp),
                    contentPadding = PaddingValues(horizontal = 10.dp, vertical = 6.dp)
                ) {
                    Text(bp.name, fontSize = 11.sp, color = OrbitalColors.CyanAccent)
                }
            }
            items(savedBlueprints) { bp ->
                OutlinedButton(
                    onClick = { stack = bp.partIds; craftName = bp.name; saveStatus = null },
                    shape = RoundedCornerShape(6.dp),
                    contentPadding = PaddingValues(horizontal = 10.dp, vertical = 6.dp)
                ) {
                    Text("Saved: ${bp.name}", fontSize = 11.sp, color = OrbitalColors.EmeraldNominal)
                }
            }
        }

        // Main Split: Vehicle Stack Visualizer + Part Catalog
        Row(modifier = Modifier.weight(1f).fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            // Left: Live Vehicle Schematic + Vertical Stack List
            Column(
                modifier = Modifier
                    .weight(0.48f)
                    .fillMaxHeight()
                    .background(OrbitalColors.PanelSurface, RoundedCornerShape(8.dp))
                    .border(1.dp, OrbitalColors.HairlineBorder, RoundedCornerShape(8.dp))
                    .padding(10.dp),
                verticalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text("VEHICLE STACK (TOP → BOTTOM)", color = OrbitalColors.TextMuted, fontSize = 11.sp, fontWeight = FontWeight.SemiBold)
                    TextButton(
                        onClick = {
                            val id = "bp_${System.currentTimeMillis()}"
                            repository.saveCustomBlueprint(CraftBlueprint(id, craftName.ifBlank { "Custom" }, stack))
                            savedBlueprints = repository.loadCustomBlueprints()
                            saveStatus = "Saved '$craftName'"
                        },
                        contentPadding = PaddingValues(horizontal = 8.dp, vertical = 2.dp)
                    ) {
                        Text("Save Design", fontSize = 11.sp, color = OrbitalColors.CyanAccent)
                    }
                }

                if (saveStatus != null) {
                    Text(saveStatus!!, color = OrbitalColors.EmeraldNominal, fontSize = 11.sp)
                }

                // 2D Schematic Blueprint Preview with CoM Marker
                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(124.dp)
                        .background(OrbitalColors.ObsidianBg, RoundedCornerShape(6.dp))
                        .border(1.dp, OrbitalColors.HairlineBorder, RoundedCornerShape(6.dp))
                ) {
                    Canvas(modifier = Modifier.fillMaxSize().padding(8.dp)) {
                        val totalH = stats.heightM.coerceAtLeast(1.0)
                        val pxPerM = (size.height / totalH).toFloat().coerceAtMost(14f)
                        val cx = size.width * 0.5f
                        var curY = size.height - ((totalH * pxPerM).toFloat().coerceAtMost(size.height)) * 0.5f - (totalH * pxPerM).toFloat() * 0.5f
                        for (id in stack) {
                            val p = partMap[id] ?: continue
                            val h = (p.heightM * pxPerM).toFloat().coerceAtLeast(3f)
                            val w = when (p.category) {
                                "Engine" -> 26f
                                "Fuel" -> 34f
                                "Command" -> 24f
                                "Structure" -> 34f
                                else -> 22f
                            }
                            val fill = when (p.category) {
                                "Command" -> Color(0xFFE2E8F0)
                                "Fuel" -> Color(0xFF94A3B8)
                                "Engine" -> Color(0xFF475569)
                                "Structure" -> Color(0xFFF59E0B)
                                "Recovery" -> Color(0xFF38BDF8)
                                else -> Color(0xFF64748B)
                            }
                            drawRect(fill, Offset(cx - w * 0.5f, curY), Size(w, h - 1f))
                            curY += h
                        }
                        // Center of Mass crosshair
                        val bottomY = curY
                        val comY = bottomY - (stats.comFromBottomM * pxPerM).toFloat()
                        drawCircle(Color(0xFFF59E0B), radius = 4f, center = Offset(cx, comY))
                        drawLine(Color(0xFFF59E0B), Offset(cx - 12f, comY), Offset(cx + 12f, comY), strokeWidth = 1.5f)
                    }
                    if (!hasCommand) {
                        Text(
                            "Requires Mk-1 Command Capsule",
                            color = OrbitalColors.CrimsonCritical,
                            fontSize = 11.sp,
                            modifier = Modifier.align(Alignment.BottomCenter).padding(4.dp)
                        )
                    }
                }

                // Editable Stack Items
                LazyColumn(modifier = Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                    itemsIndexed(stack) { idx, partId ->
                        val p = partMap[partId] ?: return@itemsIndexed
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .background(OrbitalColors.PanelElevated, RoundedCornerShape(6.dp))
                                .padding(horizontal = 8.dp, vertical = 6.dp),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.SpaceBetween
                        ) {
                            Column(modifier = Modifier.weight(1f)) {
                                Text(p.name, color = OrbitalColors.TextPrimary, fontSize = 12.sp, fontWeight = FontWeight.Medium)
                                Text(
                                    "${p.category} • ${String.format(Locale.US, "%.0f", p.dryMassKg + p.fuelMassKg)} kg",
                                    color = OrbitalColors.TextMuted, fontSize = 10.sp
                                )
                            }
                            Row(horizontalArrangement = Arrangement.spacedBy(2.dp)) {
                                IconButton(
                                    onClick = {
                                        if (idx > 0) {
                                            val m = stack.toMutableList()
                                            val item = m.removeAt(idx)
                                            m.add(idx - 1, item)
                                            stack = m
                                        }
                                    },
                                    modifier = Modifier.size(28.dp)
                                ) { Icon(Icons.Default.KeyboardArrowUp, "Move up", tint = OrbitalColors.TextMuted) }
                                IconButton(
                                    onClick = {
                                        if (idx < stack.lastIndex) {
                                            val m = stack.toMutableList()
                                            val item = m.removeAt(idx)
                                            m.add(idx + 1, item)
                                            stack = m
                                        }
                                    },
                                    modifier = Modifier.size(28.dp)
                                ) { Icon(Icons.Default.KeyboardArrowDown, "Move down", tint = OrbitalColors.TextMuted) }
                                IconButton(
                                    onClick = { stack = stack.filterIndexed { i, _ -> i != idx } },
                                    modifier = Modifier.size(28.dp)
                                ) { Icon(Icons.Default.Close, "Remove", tint = OrbitalColors.CrimsonCritical) }
                            }
                        }
                    }
                }
            }

            // Right: Modular Component Catalog
            Column(
                modifier = Modifier
                    .weight(0.52f)
                    .fillMaxHeight()
                    .background(OrbitalColors.PanelSurface, RoundedCornerShape(8.dp))
                    .border(1.dp, OrbitalColors.HairlineBorder, RoundedCornerShape(8.dp))
                    .padding(10.dp),
                verticalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                LazyRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    items(categories) { cat ->
                        val active = cat == selectedCategory
                        Box(
                            modifier = Modifier
                                .background(
                                    if (active) OrbitalColors.CyanAccent else OrbitalColors.PanelElevated,
                                    RoundedCornerShape(6.dp)
                                )
                                .clickable { selectedCategory = cat }
                                .padding(horizontal = 10.dp, vertical = 5.dp)
                        ) {
                            Text(
                                cat,
                                color = if (active) OrbitalColors.ObsidianBg else OrbitalColors.TextPrimary,
                                fontSize = 11.sp,
                                fontWeight = FontWeight.SemiBold
                            )
                        }
                    }
                }

                LazyColumn(modifier = Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    items(filteredParts) { part ->
                        val unlocked = career.sandboxUnrestricted || part.unlockTier <= career.unlockTier
                        PartCatalogRow(
                            part = part,
                            unlocked = unlocked,
                            onAdd = { if (unlocked) stack = stack + part.id }
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun MetricCell(label: String, value: String, valueColor: Color) {
    Column(horizontalAlignment = Alignment.Start) {
        Text(label, color = OrbitalColors.TextMuted, fontSize = 10.sp, fontWeight = FontWeight.SemiBold)
        Text(value, color = valueColor, fontSize = 13.sp, fontFamily = FontFamily.Monospace, fontWeight = FontWeight.Bold)
    }
}

@Composable
private fun PartCatalogRow(part: PartInfo, unlocked: Boolean, onAdd: () -> Unit) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .background(OrbitalColors.PanelElevated, RoundedCornerShape(6.dp))
            .border(1.dp, OrbitalColors.HairlineBorder, RoundedCornerShape(6.dp))
            .clickable(enabled = unlocked, onClick = onAdd)
            .padding(10.dp),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically
    ) {
        Column(modifier = Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(2.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                Text(
                    part.name,
                    color = if (unlocked) OrbitalColors.TextPrimary else OrbitalColors.TextMuted,
                    fontSize = 13.sp,
                    fontWeight = FontWeight.SemiBold
                )
                if (!unlocked) {
                    Text("TIER ${part.unlockTier}", color = OrbitalColors.AmberCaution, fontSize = 10.sp, fontWeight = FontWeight.Bold)
                }
            }
            val spec = buildString {
                append("Dry ${String.format(Locale.US, "%.0f", part.dryMassKg)} kg")
                if (part.fuelMassKg > 0.0) append(" | Fuel ${String.format(Locale.US, "%.0f", part.fuelMassKg)} kg")
                if (part.thrustVacN > 0.0) append(" | ${String.format(Locale.US, "%.0f", part.thrustVacN / 1000.0)} kN | Isp ${part.ispVacS.toInt()}s")
            }
            Text(spec, color = OrbitalColors.TextMuted, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
        }
        Column(horizontalAlignment = Alignment.End) {
            Text("$${String.format(Locale.US, "%,d", part.cost)}", color = OrbitalColors.CyanAccent, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
            Icon(
                if (unlocked) Icons.Default.AddCircle else Icons.Default.Lock,
                contentDescription = if (unlocked) "Add part" else "Locked",
                tint = if (unlocked) OrbitalColors.EmeraldNominal else OrbitalColors.TextMuted,
                modifier = Modifier.size(20.dp)
            )
        }
    }
}
