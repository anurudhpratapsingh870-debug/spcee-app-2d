package com.orbital.sim.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Add
import androidx.compose.material.icons.filled.Remove
import androidx.compose.material.icons.filled.RocketLaunch
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.orbital.sim.model.AutopilotMode
import com.orbital.sim.nativebridge.OrbitalEngineBridge
import com.orbital.sim.nativebridge.TelemetrySnapshot
import com.orbital.sim.ui.theme.OrbitalColors
import kotlinx.coroutines.delay
import java.util.Locale
import kotlin.math.hypot
import kotlin.math.max

@Composable
fun OrbitalMapScreen(
    engine: OrbitalEngineBridge,
    telemetry: TelemetrySnapshot,
    onReturnToFlight: () -> Unit
) {
    var nodeEnabled by remember { mutableStateOf(false) }
    var leadTimeS by remember { mutableFloatStateOf(120f) }
    var progradeDv by remember { mutableFloatStateOf(180f) }
    var radialDv by remember { mutableFloatStateOf(0f) }
    var mapZoomScale by remember { mutableFloatStateOf(1.0f) }
    var trajectoryFlat by remember { mutableStateOf(DoubleArray(0)) }

    // Synchronize maneuver node with C++20 physics world & query RK4 predicted trajectory
    LaunchedEffect(nodeEnabled, leadTimeS, progradeDv, radialDv, telemetry.dominantBodyId) {
        engine.setManeuverNode(nodeEnabled, leadTimeS.toDouble(), progradeDv.toDouble(), radialDv.toDouble())
    }

    LaunchedEffect(engine, nodeEnabled, leadTimeS, progradeDv, radialDv) {
        while (true) {
            val horizon = (telemetry.periodS.takeIf { it in 300.0..40000.0 } ?: 3200.0) * 1.15
            trajectoryFlat = engine.predictTrajectory(horizon, 240)
            delay(250L)
        }
    }

    val bodyRadiusM = when (telemetry.dominantBodyId) {
        0 -> 28_000_000.0
        1 -> 637_100.0
        2 -> 173_700.0
        3 -> 339_000.0
        4 -> 42_000.0
        5 -> 2_200_000.0
        else -> 637_100.0
    }
    val bodyAtmoM = when (telemetry.dominantBodyId) {
        1 -> 80_000.0
        3 -> 55_000.0
        5 -> 220_000.0
        else -> 0.0
    }
    val bodyColor = when (telemetry.dominantBodyId) {
        0 -> Color(0xFFF59E0B)
        1 -> Color(0xFF1D4ED8)
        2 -> Color(0xFF94A3B8)
        3 -> Color(0xFFC2410C)
        4 -> Color(0xFF64748B)
        5 -> Color(0xFFD97706)
        else -> Color(0xFF1D4ED8)
    }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(OrbitalColors.ObsidianBg)
            .padding(14.dp),
        verticalArrangement = Arrangement.spacedBy(10.dp)
    ) {
        // Header with Orbital Parameters
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Column {
                Text("ORBITAL MAP & MANEUVER PLANNER", color = OrbitalColors.TextPrimary, fontWeight = FontWeight.Bold, fontSize = 17.sp)
                Text(
                    "SOI: ${telemetry.bodyName}  |  Ap ${formatKm(telemetry.apoapsisAltM)}  |  Pe ${formatKm(telemetry.periapsisAltM)}  |  e = ${String.format(Locale.US, "%.4f", telemetry.eccentricity)}",
                    color = OrbitalColors.TextMuted,
                    fontSize = 12.sp,
                    fontFamily = FontFamily.Monospace
                )
            }
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                IconButton(onClick = { mapZoomScale = (mapZoomScale * 1.35f).coerceAtMost(8f) }) {
                    Icon(Icons.Default.Add, contentDescription = "Zoom in", tint = OrbitalColors.TextPrimary)
                }
                IconButton(onClick = { mapZoomScale = (mapZoomScale / 1.35f).coerceAtLeast(0.25f) }) {
                    Icon(Icons.Default.Remove, contentDescription = "Zoom out", tint = OrbitalColors.TextPrimary)
                }
            }
        }

        // Real RK4 Trajectory Visualization Canvas
        Box(
            modifier = Modifier
                .weight(1f)
                .fillMaxWidth()
                .background(Color(0xFF04070E), RoundedCornerShape(10.dp))
                .border(1.dp, OrbitalColors.HairlineBorder, RoundedCornerShape(10.dp))
        ) {
            Canvas(modifier = Modifier.fillMaxSize()) {
                val cx = size.width * 0.5f
                val cy = size.height * 0.5f

                // Compute dynamic scale from dominant body + predicted trajectory points
                var maxR = bodyRadiusM * 2.4
                val count = trajectoryFlat.size / 2
                for (i in 0 until count) {
                    val r = hypot(trajectoryFlat[i * 2], trajectoryFlat[i * 2 + 1])
                    if (r > maxR && r < bodyRadiusM * 40.0) maxR = r
                }
                val baseScale = (minOf(size.width, size.height) * 0.43f) / max(1.0, maxR).toFloat()
                val scale = baseScale * mapZoomScale

                // Orbital reference grid rings
                for (mult in listOf(1.5f, 2.5f, 3.8f)) {
                    drawCircle(
                        color = Color(0xFF1E293B),
                        radius = (bodyRadiusM * mult).toFloat() * scale,
                        center = Offset(cx, cy),
                        style = Stroke(width = 1f)
                    )
                }

                // Atmosphere boundary
                if (bodyAtmoM > 0.0) {
                    drawCircle(
                        color = Color(0x3338BDF8),
                        radius = ((bodyRadiusM + bodyAtmoM).toFloat() * scale).coerceAtLeast(6f),
                        center = Offset(cx, cy)
                    )
                }

                // Dominant celestial body
                drawCircle(
                    color = bodyColor,
                    radius = (bodyRadiusM.toFloat() * scale).coerceAtLeast(5f),
                    center = Offset(cx, cy)
                )

                // Predicted RK4 Trajectory Path
                if (count >= 2) {
                    val path = Path()
                    var maxDistSq = -1.0
                    var minDistSq = Double.MAX_VALUE
                    var apPos = Offset(cx, cy)
                    var pePos = Offset(cx, cy)

                    for (i in 0 until count) {
                        val rx = trajectoryFlat[i * 2]
                        val ry = trajectoryFlat[i * 2 + 1]
                        val sx = cx + (rx * scale).toFloat()
                        val sy = cy - (ry * scale).toFloat()
                        if (i == 0) path.moveTo(sx, sy) else path.lineTo(sx, sy)

                        val d2 = rx * rx + ry * ry
                        if (d2 > maxDistSq) { maxDistSq = d2; apPos = Offset(sx, sy) }
                        if (d2 < minDistSq) { minDistSq = d2; pePos = Offset(sx, sy) }
                    }
                    drawPath(
                        path = path,
                        color = if (nodeEnabled) OrbitalColors.AmberCaution else OrbitalColors.CyanAccent,
                        style = Stroke(width = 2.4f)
                    )

                    // Spacecraft current position marker (start of trajectory)
                    val craftPt = Offset(
                        cx + (trajectoryFlat[0] * scale).toFloat(),
                        cy - (trajectoryFlat[1] * scale).toFloat()
                    )
                    drawCircle(OrbitalColors.EmeraldNominal, radius = 5.5f, center = craftPt)

                    // Apoapsis & Periapsis markers
                    drawCircle(OrbitalColors.CyanAccent, radius = 4f, center = apPos)
                    drawCircle(OrbitalColors.AmberCaution, radius = 4f, center = pePos)
                }
            }

            // Legend overlay
            Row(
                modifier = Modifier
                    .align(Alignment.TopStart)
                    .padding(10.dp)
                    .background(Color(0xCC0D1422), RoundedCornerShape(6.dp))
                    .padding(horizontal = 10.dp, vertical = 6.dp),
                horizontalArrangement = Arrangement.spacedBy(12.dp)
            ) {
                Text("● Craft", color = OrbitalColors.EmeraldNominal, fontSize = 11.sp)
                Text("● Apoapsis", color = OrbitalColors.CyanAccent, fontSize = 11.sp)
                Text("● Periapsis", color = OrbitalColors.AmberCaution, fontSize = 11.sp)
            }
        }

        // Maneuver Node Controls
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .background(OrbitalColors.PanelSurface, RoundedCornerShape(8.dp))
                .border(1.dp, OrbitalColors.HairlineBorder, RoundedCornerShape(8.dp))
                .padding(12.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text("MANEUVER NODE", color = OrbitalColors.TextPrimary, fontWeight = FontWeight.Bold, fontSize = 13.sp)
                    Switch(
                        checked = nodeEnabled,
                        onCheckedChange = { nodeEnabled = it },
                        colors = SwitchDefaults.colors(checkedThumbColor = OrbitalColors.ObsidianBg, checkedTrackColor = OrbitalColors.AmberCaution)
                    )
                }
                val totalNodeDv = hypot(progradeDv.toDouble(), radialDv.toDouble())
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                    Text(
                        "Burn Δv: ${String.format(Locale.US, "%.0f", totalNodeDv)} m/s  (Avail: ${String.format(Locale.US, "%.0f", telemetry.deltaVRemainingMs)} m/s)",
                        color = if (totalNodeDv <= telemetry.deltaVRemainingMs) OrbitalColors.EmeraldNominal else OrbitalColors.CrimsonCritical,
                        fontSize = 11.sp,
                        fontFamily = FontFamily.Monospace
                    )
                    Button(
                        onClick = {
                            nodeEnabled = true
                            engine.setManeuverNode(true, leadTimeS.toDouble(), progradeDv.toDouble(), radialDv.toDouble())
                            engine.setAutopilot(AutopilotMode.Maneuver.code)
                            onReturnToFlight()
                        },
                        enabled = nodeEnabled,
                        colors = ButtonDefaults.buttonColors(containerColor = OrbitalColors.AmberCaution, contentColor = OrbitalColors.ObsidianBg),
                        shape = RoundedCornerShape(6.dp),
                        contentPadding = PaddingValues(horizontal = 12.dp, vertical = 6.dp)
                    ) {
                        Icon(Icons.Default.RocketLaunch, contentDescription = null, modifier = Modifier.size(16.dp))
                        Spacer(Modifier.width(4.dp))
                        Text("EXECUTE NODE", fontWeight = FontWeight.Bold, fontSize = 11.sp)
                    }
                }
            }

            NodeSliderRow("Lead Time", "${leadTimeS.toInt()} s", leadTimeS, 15f..1800f) { leadTimeS = it }
            NodeSliderRow("Prograde / Retrograde Δv", "${progradeDv.toInt()} m/s", progradeDv, -1200f..1600f) { progradeDv = it }
            NodeSliderRow("Radial In / Out Δv", "${radialDv.toInt()} m/s", radialDv, -400f..400f) { radialDv = it }
        }
    }
}

@Composable
private fun NodeSliderRow(
    label: String,
    readout: String,
    value: Float,
    range: ClosedFloatingPointRange<Float>,
    onChange: (Float) -> Unit
) {
    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.fillMaxWidth()) {
        Text(label, color = OrbitalColors.TextMuted, fontSize = 11.sp, modifier = Modifier.width(155.dp))
        Slider(
            value = value,
            onValueChange = onChange,
            valueRange = range,
            modifier = Modifier.weight(1f),
            colors = SliderDefaults.colors(thumbColor = OrbitalColors.CyanAccent, activeTrackColor = OrbitalColors.CyanAccent)
        )
        Text(
            readout,
            color = OrbitalColors.TextPrimary,
            fontSize = 11.sp,
            fontFamily = FontFamily.Monospace,
            modifier = Modifier.width(72.dp)
        )
    }
}

private fun formatKm(meters: Double): String {
    if (!meters.isFinite()) return "ESC"
    return if (kotlin.math.abs(meters) >= 1_000_000.0) String.format(Locale.US, "%.1f Mm", meters / 1_000_000.0)
    else String.format(Locale.US, "%.1f km", meters / 1000.0)
}
