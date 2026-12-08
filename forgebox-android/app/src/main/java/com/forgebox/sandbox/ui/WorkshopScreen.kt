package com.forgebox.sandbox.ui

import android.view.MotionEvent
import android.view.SurfaceHolder
import android.view.SurfaceView
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.viewinterop.AndroidView
import com.forgebox.sandbox.data.BlueprintRepository
import com.forgebox.sandbox.model.*
import com.forgebox.sandbox.nativebridge.ForgeboxEngineBridge
import com.forgebox.sandbox.ui.theme.*
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive

@Composable
fun WorkshopScreen() {
    val context = LocalContext.current
    val repository = remember { BlueprintRepository(context) }

    var telemetry by remember { mutableStateOf(NativeTelemetrySnapshot()) }
    var selectedCategory by remember { mutableStateOf(PartCategory.Chassis) }
    var activeTool by remember { mutableStateOf(WorkshopToolMode.MoveSnap) }
    var activePartToSpawn by remember { mutableStateOf<String?>("beam_steel_long") }
    var showStressOverlay by remember { mutableStateOf(true) }
    var showStarterModal by remember { mutableStateOf(false) }

    // Live play-mode control states
    var driveAxis by remember { mutableStateOf(0.0) }
    var chAActive by remember { mutableStateOf(false) }
    var chBActive by remember { mutableStateOf(false) }
    var chCActive by remember { mutableStateOf(false) }
    var chDActive by remember { mutableStateOf(false) }

    // Drag & joint connection state on the native SurfaceView
    var draggedBodyId by remember { mutableStateOf(-1) }
    var jointAnchorBodyA by remember { mutableStateOf(-1) }
    var lastTouchX by remember { mutableStateOf(0f) }
    var lastTouchY by remember { mutableStateOf(0f) }

    // 60 FPS render & telemetry loop
    LaunchedEffect(Unit) {
        ForgeboxEngineBridge.nativeInitEngine()
        while (isActive) {
            ForgeboxEngineBridge.nativeSetControls(
                driveAxis = driveAxis,
                chA = chAActive,
                chB = chBActive,
                chC = chCActive,
                chD = chDActive
            )
            ForgeboxEngineBridge.nativeStepAndRender()
            telemetry = NativeTelemetrySnapshot.fromDoubleArray(
                ForgeboxEngineBridge.nativeGetTelemetry()
            )
            delay(16L)
        }
    }

    Box(modifier = Modifier.fillMaxSize().background(AnodizedSlateCanvas)) {
        // 1. Full-Bleed Native OpenGL ES 3.0 Workshop Canvas (>= 85% viewport area)
        AndroidView(
            modifier = Modifier.fillMaxSize(),
            factory = { ctx ->
                SurfaceView(ctx).apply {
                    holder.addCallback(object : SurfaceHolder.Callback {
                        override fun surfaceCreated(holder: SurfaceHolder) {
                            val frame = holder.surfaceFrame
                            ForgeboxEngineBridge.nativeAttachSurface(
                                holder.surface,
                                frame.width(),
                                frame.height()
                            )
                        }

                        override fun surfaceChanged(
                            holder: SurfaceHolder,
                            format: Int,
                            width: Int,
                            height: Int
                        ) {
                            ForgeboxEngineBridge.nativeResizeSurface(width, height)
                        }

                        override fun surfaceDestroyed(holder: SurfaceHolder) {
                            ForgeboxEngineBridge.nativeDetachSurface()
                        }
                    })

                    setOnTouchListener { _, event ->
                        val x = event.x
                        val y = event.y
                        when (event.actionMasked) {
                            MotionEvent.ACTION_DOWN -> {
                                lastTouchX = x
                                lastTouchY = y
                                val hitId = ForgeboxEngineBridge.nativeHitTestBodyAtScreen(x, y)
                                if (!telemetry.isPlaying) {
                                    if (activeTool == WorkshopToolMode.MoveSnap) {
                                        if (hitId > 0) {
                                            draggedBodyId = hitId
                                        } else if (activePartToSpawn != null) {
                                            draggedBodyId = ForgeboxEngineBridge.nativeSpawnPartAtScreen(
                                                activePartToSpawn!!,
                                                x,
                                                y
                                            )
                                        }
                                    } else {
                                        // Joint wiring tool: first tap selects Body A
                                        jointAnchorBodyA = hitId
                                    }
                                }
                            }

                            MotionEvent.ACTION_MOVE -> {
                                if (draggedBodyId > 0 && !telemetry.isPlaying) {
                                    ForgeboxEngineBridge.nativeDragBodyToScreen(draggedBodyId, x, y)
                                } else {
                                    val dx = x - lastTouchX
                                    val dy = y - lastTouchY
                                    ForgeboxEngineBridge.nativePanCamera(dx, dy)
                                }
                                lastTouchX = x
                                lastTouchY = y
                            }

                            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                                if (draggedBodyId > 0 && !telemetry.isPlaying) {
                                    ForgeboxEngineBridge.nativeFinishDragAndSnap(draggedBodyId, 0)
                                    draggedBodyId = -1
                                } else if (jointAnchorBodyA > 0 && activeTool.jointTypeCode != null && !telemetry.isPlaying) {
                                    ForgeboxEngineBridge.nativeConnectBodiesAtScreen(
                                        jointType = activeTool.jointTypeCode!!,
                                        bodyIdA = jointAnchorBodyA,
                                        screenBX = x,
                                        screenBY = y,
                                        channel = 0
                                    )
                                    jointAnchorBodyA = -1
                                }
                            }
                        }
                        true
                    }
                }
            }
        )

        // 2. Top Workshop Ribbon (3-Zone Contract: Simulation Transport | Telemetry | Undo/Stress/Presets)
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 12.dp, vertical = 8.dp)
                .background(BrushedSteelSurface, RoundedCornerShape(6.dp))
                .border(1.dp, MachinedBorder, RoundedCornerShape(6.dp))
                .padding(horizontal = 12.dp, vertical = 6.dp),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            // Left Zone: Freeze (0x) | Slow-Mo (0.25x) | Play (1x) | 1-Tap Snapshot Reset
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalAlignment = Alignment.CenterVertically) {
                Text(
                    text = "FORGEBOX",
                    color = SafetyAmberAccent,
                    fontSize = 13.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace,
                    modifier = Modifier.padding(end = 6.dp)
                )
                WorkshopActionButton(
                    label = "FREEZE 0×",
                    active = !telemetry.isPlaying,
                    accent = WeldCyanAccent
                ) {
                    ForgeboxEngineBridge.nativeSetPlayState(false, 0.0)
                }
                WorkshopActionButton(
                    label = "SLOW 0.25×",
                    active = telemetry.isPlaying && telemetry.timeScale < 0.5,
                    accent = SafetyAmberAccent
                ) {
                    ForgeboxEngineBridge.nativeSetPlayState(true, 0.25)
                }
                WorkshopActionButton(
                    label = "PLAY 1×",
                    active = telemetry.isPlaying && telemetry.timeScale >= 0.5,
                    accent = SafetyAmberAccent
                ) {
                    ForgeboxEngineBridge.nativeSetPlayState(true, 1.0)
                }
                WorkshopActionButton(
                    label = "RESET",
                    active = false,
                    accent = FractureCrimsonAccent
                ) {
                    driveAxis = 0.0
                    chAActive = false
                    chBActive = false
                    chCActive = false
                    chDActive = false
                    ForgeboxEngineBridge.nativeResetToPreTestSnapshot()
                }
            }

            // Center Zone: Compact Monospace Telemetry Readout (tabular-nums)
            Row(horizontalArrangement = Arrangement.spacedBy(14.dp), verticalAlignment = Alignment.CenterVertically) {
                TelemetryMetric("PARTS", "${telemetry.bodyCount}")
                TelemetryMetric("JOINTS", "${telemetry.jointCount}")
                TelemetryMetric("MASS", "${telemetry.totalMassKg.toInt()} kg")
                TelemetryMetric("PEAK STRESS", "${(telemetry.maxStressRatio * 100).toInt()}%")
                TelemetryMetric("FPS", "${telemetry.fps.toInt()}")
            }

            // Right Zone: Undo / Redo / Stress Heat Toggle / Starter Contraptions & Blueprints
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalAlignment = Alignment.CenterVertically) {
                WorkshopActionButton("UNDO", false, WeldCyanAccent) {
                    ForgeboxEngineBridge.nativeUndo()
                }
                WorkshopActionButton("REDO", false, WeldCyanAccent) {
                    ForgeboxEngineBridge.nativeRedo()
                }
                WorkshopActionButton(
                    label = if (showStressOverlay) "STRESS: ON" else "STRESS: OFF",
                    active = showStressOverlay,
                    accent = FractureCrimsonAccent
                ) {
                    showStressOverlay = !showStressOverlay
                    ForgeboxEngineBridge.nativeSetShowStressOverlay(showStressOverlay)
                }
                WorkshopActionButton("STARTERS & ARENAS", showStarterModal, SafetyAmberAccent) {
                    showStarterModal = !showStarterModal
                }
            }
        }

        // 3. Contextual Selected Part Inspector (Right Floating Popover in Build Mode)
        if (!telemetry.isPlaying && telemetry.selectedBodyId > 0) {
            Column(
                modifier = Modifier
                    .align(Alignment.CenterEnd)
                    .padding(end = 12.dp)
                    .width(210.dp)
                    .background(BrushedSteelSurface, RoundedCornerShape(6.dp))
                    .border(1.dp, MachinedBorder, RoundedCornerShape(6.dp))
                    .padding(10.dp),
                verticalArrangement = Arrangement.spacedBy(6.dp)
            ) {
                Text(
                    text = "INSPECTOR • PART #${telemetry.selectedBodyId}",
                    color = WeldCyanAccent,
                    fontSize = 11.sp,
                    fontFamily = FontFamily.Monospace,
                    fontWeight = FontWeight.Bold
                )
                Text(
                    text = "Mass: ${telemetry.selectedBodyMassKg.toInt()} kg  |  Angle: ${telemetry.selectedBodyAngleDeg.toInt()}°",
                    color = TechnicalSlateText,
                    fontSize = 11.sp,
                    fontFamily = FontFamily.Monospace
                )
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    WorkshopActionButton("ROT -15°", false, WeldCyanAccent) {
                        ForgeboxEngineBridge.nativeRotateSelectedBody(-Math.PI / 12.0)
                    }
                    WorkshopActionButton("ROT +15°", false, WeldCyanAccent) {
                        ForgeboxEngineBridge.nativeRotateSelectedBody(Math.PI / 12.0)
                    }
                    WorkshopActionButton("DEL", false, FractureCrimsonAccent) {
                        ForgeboxEngineBridge.nativeDeleteSelectedBody()
                    }
                }
                Text(
                    text = "ACTUATOR CHANNEL",
                    color = TechnicalSlateText,
                    fontSize = 10.sp,
                    fontFamily = FontFamily.Monospace
                )
                Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                    listOf(1 to "DRV", 2 to "A", 3 to "B", 4 to "C", 5 to "D").forEach { (chId, label) ->
                        WorkshopActionButton(
                            label = label,
                            active = telemetry.selectedBodyChannel == chId,
                            accent = SafetyAmberAccent
                        ) {
                            ForgeboxEngineBridge.nativeSetSelectedBodyChannel(chId)
                        }
                    }
                }
            }
        }

        // 4. Starter Contraptions, Arenas & Blueprint Save/Load Popover
        if (showStarterModal) {
            Column(
                modifier = Modifier
                    .align(Alignment.TopEnd)
                    .padding(top = 56.dp, end = 12.dp)
                    .width(340.dp)
                    .background(BrushedSteelSurface, RoundedCornerShape(6.dp))
                    .border(1.dp, MachinedBorder, RoundedCornerShape(6.dp))
                    .padding(12.dp),
                verticalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Text(
                    text = "STARTER CONTRAPTIONS",
                    color = SafetyAmberAccent,
                    fontSize = 12.sp,
                    fontFamily = FontFamily.Monospace,
                    fontWeight = FontWeight.Bold
                )
                StarterContraptionSpec.entries.forEach { preset ->
                    Row(
                        modifier = Modifier
                            .fillMaxWidth()
                            .background(Color(0xFF141B24), RoundedCornerShape(4.dp))
                            .border(1.dp, MachinedBorder, RoundedCornerShape(4.dp))
                            .clickable {
                                ForgeboxEngineBridge.nativeLoadStarterContraption(preset.index)
                                showStarterModal = false
                            }
                            .padding(8.dp),
                        horizontalArrangement = Arrangement.SpaceBetween,
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Column(modifier = Modifier.weight(1f)) {
                            Text(preset.title, color = TitaniumWhiteText, fontSize = 12.sp, fontWeight = FontWeight.SemiBold)
                            Text(preset.summary, color = TechnicalSlateText, fontSize = 10.sp)
                        }
                        Text("LOAD", color = SafetyAmberAccent, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
                    }
                }

                Text(
                    text = "EMPTY PROVING ARENAS",
                    color = WeldCyanAccent,
                    fontSize = 11.sp,
                    fontFamily = FontFamily.Monospace,
                    fontWeight = FontWeight.Bold
                )
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    ArenaSpec.entries.forEach { arena ->
                        WorkshopActionButton(
                            label = arena.title.substringBefore(" "),
                            active = telemetry.arenaId == arena.id,
                            accent = WeldCyanAccent
                        ) {
                            ForgeboxEngineBridge.nativeClearArena(arena.id)
                            showStarterModal = false
                        }
                    }
                }

                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    WorkshopActionButton("SAVE SLOT 1", false, SafetyAmberAccent) {
                        val bp = ForgeboxEngineBridge.nativeSerializeBlueprint()
                        repository.saveSlot("slot_1", bp)
                    }
                    WorkshopActionButton("LOAD SLOT 1", false, WeldCyanAccent) {
                        repository.loadSlot("slot_1")?.let { bp ->
                            ForgeboxEngineBridge.nativeDeserializeBlueprint(bp)
                            showStarterModal = false
                        }
                    }
                }
            }
        }

        // 5. Bottom Thumb Deck: Automatically switches between BUILD MODE TRAY and PLAY MODE ACTUATOR DECK
        if (!telemetry.isPlaying) {
            Column(
                modifier = Modifier
                    .align(Alignment.BottomCenter)
                    .fillMaxWidth()
                    .padding(horizontal = 12.dp, vertical = 8.dp)
                    .background(BrushedSteelSurface, RoundedCornerShape(6.dp))
                    .border(1.dp, MachinedBorder, RoundedCornerShape(6.dp))
                    .padding(horizontal = 10.dp, vertical = 8.dp),
                verticalArrangement = Arrangement.spacedBy(6.dp)
            ) {
                // Tool Selector + Category Tabs
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        WorkshopToolMode.entries.forEach { tool ->
                            WorkshopActionButton(
                                label = tool.label.uppercase(),
                                active = activeTool == tool,
                                accent = WeldCyanAccent
                            ) {
                                activeTool = tool
                            }
                        }
                    }
                    Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        PartCategory.entries.forEach { cat ->
                            WorkshopActionButton(
                                label = cat.name.uppercase(),
                                active = selectedCategory == cat,
                                accent = SafetyAmberAccent
                            ) {
                                selectedCategory = cat
                            }
                        }
                    }
                }

                // Parts Catalog Strip
                LazyRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    items(WorkshopCatalog.filter { it.category == selectedCategory }) { part ->
                        val isSelected = activePartToSpawn == part.id
                        Column(
                            modifier = Modifier
                                .width(155.dp)
                                .background(
                                    if (isSelected) Color(0xFF232F3E) else Color(0xFF141B24),
                                    RoundedCornerShape(4.dp)
                                )
                                .border(
                                    1.dp,
                                    if (isSelected) SafetyAmberAccent else MachinedBorder,
                                    RoundedCornerShape(4.dp)
                                )
                                .clickable {
                                    activePartToSpawn = part.id
                                    activeTool = WorkshopToolMode.MoveSnap
                                }
                                .padding(8.dp)
                        ) {
                            Row(
                                modifier = Modifier.fillMaxWidth(),
                                horizontalArrangement = Arrangement.SpaceBetween
                            ) {
                                Text(part.name, color = TitaniumWhiteText, fontSize = 11.sp, fontWeight = FontWeight.SemiBold)
                                Text(part.massHint, color = SafetyAmberAccent, fontSize = 10.sp, fontFamily = FontFamily.Monospace)
                            }
                            Text(part.subtitle, color = TechnicalSlateText, fontSize = 10.sp)
                        }
                    }
                }
            }
        } else {
            // PLAY MODE ACTUATOR DECK: Left Thumb Drive Rocker (-1 / 0 / +1) & Right Thumb Channels A–D
            Row(
                modifier = Modifier
                    .align(Alignment.BottomCenter)
                    .fillMaxWidth()
                    .padding(horizontal = 16.dp, vertical = 12.dp),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                // Left Thumb: Motorized Wheel Drive Rocker
                Row(
                    modifier = Modifier
                        .background(BrushedSteelSurface, RoundedCornerShape(6.dp))
                        .border(1.dp, MachinedBorder, RoundedCornerShape(6.dp))
                        .padding(8.dp),
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    WorkshopActionButton("◀ REVERSE", driveAxis < -0.1, SafetyAmberAccent) {
                        driveAxis = if (driveAxis < -0.1) 0.0 else -1.0
                    }
                    WorkshopActionButton("BRAKE", driveAxis == 0.0, WeldCyanAccent) {
                        driveAxis = 0.0
                    }
                    WorkshopActionButton("DRIVE ▶", driveAxis > 0.1, SafetyAmberAccent) {
                        driveAxis = if (driveAxis > 0.1) 0.0 else 1.0
                    }
                }

                // Right Thumb: 4-Channel Actuator Triggers (A: Boosters/Catapult, B: Piston/Magnet, C: Auto/Sensor, D: Detonate)
                Row(
                    modifier = Modifier
                        .background(BrushedSteelSurface, RoundedCornerShape(6.dp))
                        .border(1.dp, MachinedBorder, RoundedCornerShape(6.dp))
                        .padding(8.dp),
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    WorkshopActionButton("CH A • THRUST", chAActive, SafetyAmberAccent) {
                        chAActive = !chAActive
                    }
                    WorkshopActionButton("CH B • PISTON/MAG", chBActive, WeldCyanAccent) {
                        chBActive = !chBActive
                    }
                    WorkshopActionButton("CH C • AUX/SENSOR", chCActive, WeldCyanAccent) {
                        chCActive = !chCActive
                    }
                    WorkshopActionButton("CH D • DETONATE", chDActive, FractureCrimsonAccent) {
                        chDActive = !chDActive
                    }
                }
            }
        }
    }
}

@Composable
private fun WorkshopActionButton(
    label: String,
    active: Boolean,
    accent: Color,
    onClick: () -> Unit
) {
    Box(
        modifier = Modifier
            .background(
                if (active) accent.copy(alpha = 0.22f) else Color(0xFF141B24),
                RoundedCornerShape(4.dp)
            )
            .border(
                1.dp,
                if (active) accent else MachinedBorder,
                RoundedCornerShape(4.dp)
            )
            .clickable(onClick = onClick)
            .padding(horizontal = 9.dp, vertical = 5.dp),
        contentAlignment = Alignment.Center
    ) {
        Text(
            text = label,
            color = if (active) accent else TitaniumWhiteText,
            fontSize = 11.sp,
            fontFamily = FontFamily.Monospace,
            fontWeight = FontWeight.SemiBold
        )
    }
}

@Composable
private fun TelemetryMetric(label: String, value: String) {
    Column(horizontalAlignment = Alignment.Start) {
        Text(
            text = label,
            color = TechnicalSlateText,
            fontSize = 9.sp,
            fontFamily = FontFamily.Monospace
        )
        Text(
            text = value,
            color = TitaniumWhiteText,
            fontSize = 11.sp,
            fontFamily = FontFamily.Monospace,
            fontWeight = FontWeight.Bold
        )
    }
}
