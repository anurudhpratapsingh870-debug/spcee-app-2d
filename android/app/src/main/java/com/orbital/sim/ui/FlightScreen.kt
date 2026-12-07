package com.orbital.sim.ui

import android.view.Choreographer
import android.view.SurfaceHolder
import android.view.SurfaceView
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.viewinterop.AndroidView
import com.orbital.sim.model.*
import com.orbital.sim.nativebridge.OrbitalEngineBridge
import com.orbital.sim.nativebridge.TelemetrySnapshot
import com.orbital.sim.ui.theme.OrbitalColors
import kotlin.math.roundToInt

@Composable
fun FlightScreen(
    engine: OrbitalEngineBridge,
    telemetry: TelemetrySnapshot,
    settings: SimSettings,
    activeMissionId: Int,
    isPaused: Boolean,
    onTogglePause: () -> Unit,
    onChangeFlightMode: (FlightMode) -> Unit,
    onRestartMission: () -> Unit
) {
    var telemetryExpanded by remember { mutableStateOf(false) }
    var throttleSlider by remember { mutableFloatStateOf(0f) }
    var zoomMetersPerPx by remember { mutableDoubleStateOf(2.2) }
    var rotLeft by remember { mutableStateOf(false) }
    var rotRight by remember { mutableStateOf(false) }
    var rcsFwd by remember { mutableStateOf(false) }
    var rcsBack by remember { mutableStateOf(false) }
    var rcsLeft by remember { mutableStateOf(false) }
    var rcsRight by remember { mutableStateOf(false) }

    LaunchedEffect(rotLeft, rotRight, rcsFwd, rcsBack, rcsLeft, rcsRight) {
        engine.setControls(rotLeft, rotRight, false, false, rcsFwd, rcsBack, rcsLeft, rcsRight)
    }

    // Native Choreographer VSync loop driving C++20 physics + OpenGL ES 3.0 rendering at 60/90/120 FPS
    DisposableEffect(engine) {
        val choreographer = Choreographer.getInstance()
        var active = true
        val callback = object : Choreographer.FrameCallback {
            override fun doFrame(frameTimeNanos: Long) {
                if (!active) return
                engine.stepAndRender()
                choreographer.postFrameCallback(this)
            }
        }
        choreographer.postFrameCallback(callback)
        onDispose {
            active = false
            choreographer.removeFrameCallback(callback)
        }
    }

    val missionInfo = OrbitalCatalog.missions.find { it.id == activeMissionId }

    Box(modifier = Modifier.fillMaxSize()) {
        // 1. Native Android SurfaceView bound directly to C++ ANativeWindow
        AndroidView(
            modifier = Modifier.fillMaxSize(),
            factory = { ctx ->
                SurfaceView(ctx).apply {
                    holder.addCallback(object : SurfaceHolder.Callback {
                        override fun surfaceCreated(holder: SurfaceHolder) {
                            engine.setSurface(holder.surface)
                            engine.loadTexturesFromAssets(ctx)
                            engine.setCameraZoom(zoomMetersPerPx)
                        }
                        override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
                            engine.resizeSurface(width, height)
                        }
                        override fun surfaceDestroyed(holder: SurfaceHolder) {
                            engine.setSurface(null)
                        }
                    })
                }
            }
        )

        // 2. Top Perimeter Flight Ribbon (Compact, >= 85% viewport unobstructed)
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 12.dp, vertical = 8.dp)
                .align(Alignment.TopCenter),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.Top
        ) {
            // Left: Primary Altitude / Speed / Orbit Readout
            Column(
                modifier = Modifier
                    .background(Color(0xD80B101D), RoundedCornerShape(6.dp))
                    .border(1.dp, OrbitalColors.HairlineBorder, RoundedCornerShape(6.dp))
                    .padding(horizontal = 12.dp, vertical = 8.dp)
            ) {
                Text(
                    text = "${telemetry.bodyName}  ·  MET ${formatMet(telemetry.metS)}",
                    color = OrbitalColors.CyanAccent,
                    fontSize = 11.sp,
                    fontFamily = FontFamily.Monospace
                )
                Spacer(Modifier.height(4.dp))
                Row(horizontalArrangement = Arrangement.spacedBy(16.dp)) {
                    MetricBlock("ALT", formatDist(telemetry.altitudeM))
                    MetricBlock("VEL", "${telemetry.orbitalSpeedMs.roundToInt()} m/s")
                    MetricBlock("AP / PE", "${formatKm(telemetry.apoapsisAltM)} / ${formatKm(telemetry.periapsisAltM)}")
                    MetricBlock("Δv", "${telemetry.deltaVRemainingMs.roundToInt()} m/s")
                }
                if (settings.showPerfMonitor) {
                    Text(
                        text = "${telemetry.fps.roundToInt()} FPS · Phys ${"%.2f".format(telemetry.physicsStepMs)} ms · Fuel ${telemetry.fuelPercent.roundToInt()}%",
                        color = OrbitalColors.TextMuted,
                        fontSize = 10.sp,
                        fontFamily = FontFamily.Monospace
                    )
                }
            }

            // Right: Time Warp, Mode Switcher, Telemetry Drawer Toggle, Pause
            Column(horizontalAlignment = Alignment.End, verticalArrangement = Arrangement.spacedBy(6.dp)) {
                Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                    listOf(1.0, 2.0, 5.0, 10.0, 50.0, 100.0).forEach { w ->
                        val selected = telemetry.timeWarp.roundToInt() == w.toInt()
                        SmallActionChip(
                            label = "${w.toInt()}x",
                            active = selected,
                            onClick = { engine.setTimeWarp(w, isPaused) }
                        )
                    }
                    SmallActionChip(label = if (isPaused) "Resume" else "Pause", active = isPaused, onClick = onTogglePause)
                }
                Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                    FlightMode.entries.forEach { m ->
                        SmallActionChip(
                            label = m.label,
                            active = settings.flightMode == m,
                            onClick = { onChangeFlightMode(m) }
                        )
                    }
                    SmallActionChip(
                        label = if (telemetryExpanded) "Hide Data" else "Telemetry",
                        active = telemetryExpanded,
                        onClick = { telemetryExpanded = !telemetryExpanded }
                    )
                }
                Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                    SmallActionChip(label = "Zoom -", active = false, onClick = {
                        zoomMetersPerPx = (zoomMetersPerPx * 2.2).coerceAtMost(600_000.0)
                        engine.setCameraZoom(zoomMetersPerPx)
                    })
                    SmallActionChip(label = "Zoom +", active = false, onClick = {
                        zoomMetersPerPx = (zoomMetersPerPx / 2.2).coerceAtLeast(0.25)
                        engine.setCameraZoom(zoomMetersPerPx)
                    })
                }
            }
        }

        // 3. Warnings & Contextual Hint Banner (if active)
        Column(
            modifier = Modifier
                .align(Alignment.TopCenter)
                .padding(top = 86.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.spacedBy(4.dp)
        ) {
            if (telemetry.warningFlags != 0) {
                val warnText = buildList {
                    if ((telemetry.warningFlags and 1) != 0) add("HIGH MAX-Q")
                    if ((telemetry.warningFlags and 2) != 0) add("OVERHEATING (${telemetry.temperatureK.roundToInt()} K)")
                    if ((telemetry.warningFlags and 4) != 0) add("HIGH G-LOAD (${"%.1f".format(telemetry.gForce)} G)")
                    if ((telemetry.warningFlags and 8) != 0) add("UNSTABLE SPIN")
                }.joinToString(" · ")
                Text(
                    text = warnText,
                    color = OrbitalColors.AmberCaution,
                    fontSize = 11.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace,
                    modifier = Modifier
                        .background(Color(0xE02A1205), RoundedCornerShape(4.dp))
                        .border(1.dp, OrbitalColors.AmberCaution, RoundedCornerShape(4.dp))
                        .padding(horizontal = 10.dp, vertical = 4.dp)
                )
            }
            if (telemetry.dockingDistanceM >= 0.0) {
                Text(
                    text = "STATION ALPHA · DIST ${"%.1f".format(telemetry.dockingDistanceM)} m · REL ${"%.2f".format(telemetry.dockingRelSpeedMs)} m/s · ALIGN ${"%.1f".format(telemetry.dockingAlignErrDeg)}°",
                    color = OrbitalColors.CyanAccent,
                    fontSize = 11.sp,
                    fontFamily = FontFamily.Monospace,
                    modifier = Modifier
                        .background(Color(0xDD081826), RoundedCornerShape(4.dp))
                        .border(1.dp, OrbitalColors.CyanAccent, RoundedCornerShape(4.dp))
                        .padding(horizontal = 10.dp, vertical = 4.dp)
                )
            }
            if (settings.showHints && missionInfo != null && telemetry.metS < 35.0) {
                Text(
                    text = "M${missionInfo.number}: ${missionInfo.hint}",
                    color = OrbitalColors.TextPrimary,
                    fontSize = 11.sp,
                    modifier = Modifier
                        .background(Color(0xCC0B101D), RoundedCornerShape(4.dp))
                        .padding(horizontal = 10.dp, vertical = 4.dp)
                )
            }
        }

        // 4. Collapsible Scientific Instrument Panel (Section 10)
        if (telemetryExpanded) {
            Column(
                modifier = Modifier
                    .align(Alignment.CenterEnd)
                    .padding(end = 12.dp)
                    .width(240.dp)
                    .heightIn(max = 360.dp)
                    .background(Color(0xE80D1322), RoundedCornerShape(6.dp))
                    .border(1.dp, OrbitalColors.HairlineBorder, RoundedCornerShape(6.dp))
                    .padding(10.dp)
                    .verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(4.dp)
            ) {
                Text("FLIGHT INSTRUMENTS", color = OrbitalColors.CyanAccent, fontSize = 11.sp, fontWeight = FontWeight.Bold)
                TelemetryRow("Surface Alt", formatDist(telemetry.altitudeM))
                TelemetryRow("Orbital Vel", "${"%.1f".format(telemetry.orbitalSpeedMs)} m/s")
                TelemetryRow("Vert / Horiz", "${"%.1f".format(telemetry.verticalSpeedMs)} / ${"%.1f".format(telemetry.horizontalSpeedMs)} m/s")
                TelemetryRow("Accel / G", "${"%.2f".format(telemetry.gForce)} G")
                TelemetryRow("Total Mass", "${telemetry.massKg.roundToInt()} kg")
                TelemetryRow("Fuel Left", "${telemetry.fuelKg.roundToInt()} kg (${telemetry.fuelPercent.roundToInt()}%)")
                TelemetryRow("Fuel Flow", "${"%.2f".format(telemetry.fuelFlowKgS)} kg/s")
                TelemetryRow("Thrust", "${"%.1f".format(telemetry.thrustN / 1000.0)} kN")
                TelemetryRow("Delta-V Left", "${telemetry.deltaVRemainingMs.roundToInt()} m/s")
                TelemetryRow("Apoapsis", formatKm(telemetry.apoapsisAltM))
                TelemetryRow("Periapsis", formatKm(telemetry.periapsisAltM))
                TelemetryRow("Period", if (telemetry.periodS.isFinite() && telemetry.periodS > 0) formatMet(telemetry.periodS) else "Escape")
                TelemetryRow("Eccentricity", "${"%.4f".format(telemetry.eccentricity)}")
                TelemetryRow("Inclination", "${"%.1f".format(telemetry.inclinationDeg)}°")
                TelemetryRow("Atm Pressure", "${"%.2f".format(telemetry.pressurePa / 1000.0)} kPa")
                TelemetryRow("Dyn Press (q)", "${"%.2f".format(telemetry.dynamicPressurePa / 1000.0)} kPa")
                TelemetryRow("Mach Number", "M ${"%.2f".format(telemetry.machNumber)}")
                TelemetryRow("Hull Temp", "${telemetry.temperatureK.roundToInt()} K")
                TelemetryRow("Battery", "${telemetry.batteryPercent.roundToInt()}%")
            }
        }

        // 5. Bottom Touchscreen Controls adapted to Flight Mode (Beginner / Assisted / Realistic)
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .align(Alignment.BottomCenter)
                .padding(horizontal = 12.dp, vertical = 10.dp),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.Bottom
        ) {
            // Left: Attitude Rotation + Mode Guidance Chips
            Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    when (settings.flightMode) {
                        FlightMode.Beginner -> {
                            SmallActionChip("Stabilize", false) { engine.setAutopilot(AutopilotMode.Stabilize.code) }
                            SmallActionChip("Auto-Orbit", false) { engine.setAutopilot(AutopilotMode.AutoOrbit.code) }
                            SmallActionChip("Auto-Land", false) { engine.setAutopilot(AutopilotMode.AutoLand.code) }
                        }
                        FlightMode.Assisted -> {
                            SmallActionChip("Prograde", false) { engine.setAutopilot(AutopilotMode.Prograde.code) }
                            SmallActionChip("Retro", false) { engine.setAutopilot(AutopilotMode.Retrograde.code) }
                            SmallActionChip("Circ", false) { engine.setAutopilot(AutopilotMode.AutoCircularize.code) }
                            SmallActionChip("Node", false) { engine.setAutopilot(AutopilotMode.Maneuver.code) }
                            SmallActionChip("Auto-Dock", false) { engine.setAutopilot(AutopilotMode.AutoDock.code) }
                        }
                        FlightMode.Realistic -> {
                            SmallActionChip("RCS", false) { engine.triggerAction(OrbitalEngineBridge.ACTION_TOGGLE_RCS) }
                            SmallActionChip("SAS Off", false) { engine.setAutopilot(AutopilotMode.Off.code) }
                            SmallActionChip("SAS", false) { engine.setAutopilot(AutopilotMode.Stabilize.code) }
                        }
                    }
                }
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    HoldButton("ROT L", onHoldChanged = { rotLeft = it })
                    HoldButton("ROT R", onHoldChanged = { rotRight = it })
                    if (settings.flightMode != FlightMode.Beginner) {
                        HoldButton("RCS+", onHoldChanged = { rcsFwd = it })
                        HoldButton("RCS-", onHoldChanged = { rcsBack = it })
                    }
                }
            }

            // Right: Throttle Slider + Ignition / Stage / Chute / Legs
            Column(horizontalAlignment = Alignment.End, verticalArrangement = Arrangement.spacedBy(6.dp)) {
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    SmallActionChip("Stage (${telemetry.currentStage})", false) { engine.triggerStage() }
                    SmallActionChip("Chute", false) { engine.triggerAction(OrbitalEngineBridge.ACTION_DEPLOY_PARACHUTE) }
                    SmallActionChip("Legs", false) { engine.triggerAction(OrbitalEngineBridge.ACTION_TOGGLE_LEGS) }
                    SmallActionChip("Cut", false) {
                        throttleSlider = 0f
                        engine.setThrottle(0.0, false)
                    }
                    SmallActionChip("Max", false) {
                        throttleSlider = 1f
                        engine.setThrottle(1.0, true)
                    }
                }
                Row(
                    verticalAlignment = Alignment.CenterVertically,
                    modifier = Modifier
                        .background(Color(0xD80B101D), RoundedCornerShape(6.dp))
                        .border(1.dp, OrbitalColors.HairlineBorder, RoundedCornerShape(6.dp))
                        .padding(horizontal = 10.dp, vertical = 4.dp)
                ) {
                    Text(
                        "THR ${(throttleSlider * 100).roundToInt()}%",
                        color = OrbitalColors.CyanAccent,
                        fontSize = 11.sp,
                        fontFamily = FontFamily.Monospace
                    )
                    Spacer(Modifier.width(8.dp))
                    Slider(
                        value = throttleSlider,
                        onValueChange = {
                            throttleSlider = it
                            engine.setThrottle(it.toDouble(), it > 0.01f)
                        },
                        modifier = Modifier.width(150.dp)
                    )
                }
            }
        }

        // 6. Mission Outcome Modal (Victory or Failure)
        if (telemetry.missionStatus == 1 || telemetry.missionStatus == 2) {
            AlertDialog(
                onDismissRequest = {},
                containerColor = OrbitalColors.PanelSurface,
                title = {
                    Text(
                        text = if (telemetry.missionStatus == 1) "Mission Accomplished" else "Spacecraft Lost",
                        color = if (telemetry.missionStatus == 1) OrbitalColors.EmeraldNominal else OrbitalColors.CrimsonCritical
                    )
                },
                text = {
                    Text(
                        text = if (telemetry.missionStatus == 1)
                            "All physical flight objectives completed in ${formatMet(telemetry.metS)}."
                        else
                            "Structural or thermal flight limits were exceeded. Adjust trajectory, shielding, or descent rate and retry.",
                        color = OrbitalColors.TextPrimary
                    )
                },
                confirmButton = {
                    Button(onClick = onRestartMission) { Text("Relaunch Mission") }
                }
            )
        }
    }
}

@Composable
private fun MetricBlock(label: String, value: String) {
    Column {
        Text(label, color = OrbitalColors.TextMuted, fontSize = 9.sp, fontFamily = FontFamily.Monospace)
        Text(value, color = OrbitalColors.TextPrimary, fontSize = 13.sp, fontWeight = FontWeight.SemiBold, fontFamily = FontFamily.Monospace)
    }
}

@Composable
private fun TelemetryRow(label: String, value: String) {
    Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
        Text(label, color = OrbitalColors.TextMuted, fontSize = 11.sp)
        Text(value, color = OrbitalColors.TextPrimary, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
    }
}

@Composable
private fun SmallActionChip(label: String, active: Boolean, onClick: () -> Unit) {
    Button(
        onClick = onClick,
        contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp),
        shape = RoundedCornerShape(4.dp),
        colors = ButtonDefaults.buttonColors(
            containerColor = if (active) OrbitalColors.CyanAccent else Color(0xD8121B2D),
            contentColor = if (active) OrbitalColors.ObsidianBg else OrbitalColors.TextPrimary
        ),
        modifier = Modifier.height(32.dp)
    ) {
        Text(label, fontSize = 11.sp, maxLines = 1)
    }
}

@Composable
private fun HoldButton(label: String, onHoldChanged: (Boolean) -> Unit) {
    Box(
        contentAlignment = Alignment.Center,
        modifier = Modifier
            .height(44.dp)
            .widthIn(min = 64.dp)
            .background(Color(0xDD131D30), RoundedCornerShape(6.dp))
            .border(1.dp, OrbitalColors.HairlineBorder, RoundedCornerShape(6.dp))
            .pointerInput(Unit) {
                detectTapGestures(
                    onPress = {
                        onHoldChanged(true)
                        tryAwaitRelease()
                        onHoldChanged(false)
                    }
                )
            }
            .padding(horizontal = 12.dp)
    ) {
        Text(label, color = OrbitalColors.TextPrimary, fontSize = 12.sp, fontWeight = FontWeight.SemiBold, fontFamily = FontFamily.Monospace)
    }
}

private fun formatDist(m: Double): String =
    if (m >= 1000.0) "${"%.1f".format(m / 1000.0)} km" else "${m.roundToInt()} m"

private fun formatKm(m: Double): String =
    if (!m.isFinite()) "ESC" else "${"%.1f".format(m / 1000.0)} km"

private fun formatMet(s: Double): String {
    val total = s.toLong().coerceAtLeast(0L)
    val h = total / 3600
    val m = (total % 3600) / 60
    val sec = total % 60
    return "%02d:%02d:%02d".format(h, m, sec)
}
