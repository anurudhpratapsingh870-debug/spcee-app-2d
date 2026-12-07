package com.orbital.sim.ui

import android.content.res.Configuration
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.unit.dp
import com.orbital.sim.data.SaveRepository
import com.orbital.sim.model.*
import com.orbital.sim.nativebridge.OrbitalEngineBridge
import com.orbital.sim.nativebridge.TelemetrySnapshot
import com.orbital.sim.ui.theme.OrbitalColors
import kotlinx.coroutines.delay

@Composable
fun OrbitalApp(engine: OrbitalEngineBridge, repository: SaveRepository) {
    var activeTab by remember { mutableStateOf(NavTab.Flight) }
    var settings by remember { mutableStateOf(repository.loadSettings()) }
    var career by remember { mutableStateOf(repository.loadCareer()) }
    var activeMissionId by remember { mutableIntStateOf(1) }
    var activeCraftParts by remember { mutableStateOf(OrbitalCatalog.presetBlueprints.first().partIds) }
    var telemetry by remember { mutableStateOf(TelemetrySnapshot()) }
    var isPaused by remember { mutableStateOf(false) }

    // Poll telemetry from C++20 engine at 15 Hz so Compose UI never stalls 60/120 FPS rendering
    LaunchedEffect(engine) {
        while (true) {
            telemetry = engine.readTelemetry()
            if (telemetry.missionStatus == 1 && !career.completedMissionIds.contains(activeMissionId) && activeMissionId > 0) {
                val m = OrbitalCatalog.missions.find { it.id == activeMissionId }
                if (m != null) {
                    val updated = career.copy(
                        funds = career.funds + m.rewardFunds,
                        unlockTier = maxOf(career.unlockTier, m.unlockTier),
                        completedMissionIds = career.completedMissionIds + activeMissionId
                    )
                    career = updated
                    repository.saveCareer(updated)
                }
            }
            delay(66L)
        }
    }

    val isLandscape = LocalConfiguration.current.orientation == Configuration.ORIENTATION_LANDSCAPE

    val navIcon = { tab: NavTab ->
        when (tab) {
            NavTab.Flight -> Icons.Default.RocketLaunch
            NavTab.Spacecraft -> Icons.Default.Build
            NavTab.Missions -> Icons.Default.Flag
            NavTab.Map -> Icons.Default.Public
            NavTab.Settings -> Icons.Default.Settings
        }
    }

    val renderContent: @Composable (Modifier) -> Unit = { mod ->
        Box(modifier = mod.background(OrbitalColors.ObsidianBg)) {
            when (activeTab) {
                NavTab.Flight -> FlightScreen(
                    engine = engine,
                    telemetry = telemetry,
                    settings = settings,
                    activeMissionId = activeMissionId,
                    isPaused = isPaused,
                    onTogglePause = {
                        isPaused = !isPaused
                        engine.setTimeWarp(telemetry.timeWarp, isPaused)
                    },
                    onChangeFlightMode = { mode ->
                        settings = settings.copy(flightMode = mode)
                        repository.saveSettings(settings)
                        engine.setFlightMode(mode.code, settings.nBodyGravity, settings.qualityLevel)
                    },
                    onRestartMission = {
                        isPaused = false
                        engine.loadMission(activeMissionId, activeCraftParts.joinToString(","))
                    }
                )
                NavTab.Spacecraft -> SpacecraftBuilderScreen(
                    repository = repository,
                    career = career,
                    initialParts = activeCraftParts,
                    onLaunchCraft = { partIds ->
                        activeCraftParts = partIds
                        isPaused = false
                        engine.loadMission(activeMissionId, partIds.joinToString(","))
                        activeTab = NavTab.Flight
                    }
                )
                NavTab.Missions -> MissionsScreen(
                    career = career,
                    activeMissionId = activeMissionId,
                    onToggleSandbox = { unrestricted ->
                        career = career.copy(sandboxUnrestricted = unrestricted)
                        repository.saveCareer(career)
                    },
                    onStartMission = { missionId ->
                        activeMissionId = missionId
                        isPaused = false
                        engine.loadMission(missionId, null)
                        activeTab = NavTab.Flight
                    }
                )
                NavTab.Map -> OrbitalMapScreen(
                    engine = engine,
                    telemetry = telemetry,
                    onReturnToFlight = { activeTab = NavTab.Flight }
                )
                NavTab.Settings -> SettingsScreen(
                    engine = engine,
                    repository = repository,
                    settings = settings,
                    telemetry = telemetry,
                    activeMissionId = activeMissionId,
                    onUpdateSettings = { updated ->
                        settings = updated
                        repository.saveSettings(updated)
                        engine.setFlightMode(updated.flightMode.code, updated.nBodyGravity, updated.qualityLevel)
                    },
                    onLoadedSave = {
                        isPaused = false
                        activeTab = NavTab.Flight
                    }
                )
            }
        }
    }

    if (isLandscape) {
        Row(modifier = Modifier.fillMaxSize().background(OrbitalColors.ObsidianBg).safeDrawingPadding()) {
            NavigationRail(containerColor = OrbitalColors.PanelSurface) {
                NavTab.entries.forEach { tab ->
                    NavigationRailItem(
                        selected = activeTab == tab,
                        onClick = { activeTab = tab },
                        icon = { Icon(navIcon(tab), contentDescription = tab.label) },
                        label = { Text(tab.label, style = MaterialTheme.typography.labelSmall) }
                    )
                }
            }
            renderContent(Modifier.weight(1f).fillMaxHeight())
        }
    } else {
        Scaffold(
            containerColor = OrbitalColors.ObsidianBg,
            bottomBar = {
                NavigationBar(containerColor = OrbitalColors.PanelSurface, tonalElevation = 0.dp) {
                    NavTab.entries.forEach { tab ->
                        NavigationBarItem(
                            selected = activeTab == tab,
                            onClick = { activeTab = tab },
                            icon = { Icon(navIcon(tab), contentDescription = tab.label) },
                            label = { Text(tab.label, maxLines = 1) }
                        )
                    }
                }
            }
        ) { padding ->
            renderContent(Modifier.fillMaxSize().padding(padding))
        }
    }
}
