package com.orbital.sim

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import com.orbital.sim.data.SaveRepository
import com.orbital.sim.nativebridge.OrbitalEngineBridge
import com.orbital.sim.ui.OrbitalApp
import com.orbital.sim.ui.theme.OrbitalTheme

class MainActivity : ComponentActivity() {
    private lateinit var engine: OrbitalEngineBridge
    private lateinit var repo: SaveRepository

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        repo = SaveRepository(applicationContext)
        engine = OrbitalEngineBridge()

        val settings = repo.loadSettings()
        engine.setFlightMode(settings.flightMode.code, settings.nBodyGravity, settings.qualityLevel)
        repo.loadSlotPayload("autosave")?.let { engine.loadState(it) }

        setContent {
            OrbitalTheme {
                OrbitalApp(engine = engine, repository = repo)
            }
        }
    }

    override fun onPause() {
        super.onPause()
        val t = engine.readTelemetry()
        val payload = engine.saveState()
        if (payload.isNotEmpty()) {
            repo.saveSlot("autosave", "Auto-Save Checkpoint", 1, "Active Craft", t.metS, payload)
        }
        engine.setTimeWarp(t.timeWarp, paused = true)
    }

    override fun onDestroy() {
        super.onDestroy()
        engine.close()
    }
}
