package com.orbital.sim.nativebridge

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.view.Surface
import java.nio.ByteBuffer

data class TelemetrySnapshot(
    val metS: Double = 0.0,
    val timeWarp: Double = 1.0,
    val dominantBodyId: Int = 1,
    val altitudeM: Double = 0.0,
    val orbitalSpeedMs: Double = 0.0,
    val verticalSpeedMs: Double = 0.0,
    val horizontalSpeedMs: Double = 0.0,
    val apoapsisAltM: Double = 0.0,
    val periapsisAltM: Double = 0.0,
    val periodS: Double = 0.0,
    val eccentricity: Double = 0.0,
    val inclinationDeg: Double = 0.0,
    val massKg: Double = 0.0,
    val fuelKg: Double = 0.0,
    val maxFuelKg: Double = 1.0,
    val fuelFlowKgS: Double = 0.0,
    val throttle: Double = 0.0,
    val thrustN: Double = 0.0,
    val deltaVRemainingMs: Double = 0.0,
    val currentStage: Int = 0,
    val totalStages: Int = 1,
    val gForce: Double = 0.0,
    val pressurePa: Double = 0.0,
    val dynamicPressurePa: Double = 0.0,
    val machNumber: Double = 0.0,
    val temperatureK: Double = 288.0,
    val batteryPercent: Double = 100.0,
    val dockingDistanceM: Double = -1.0,
    val dockingRelSpeedMs: Double = 0.0,
    val dockingAlignErrDeg: Double = 0.0,
    val warningFlags: Int = 0,
    val missionStatus: Int = 0,
    val objectivesCompleted: Int = 0,
    val objectivesTotal: Int = 3,
    val fps: Double = 60.0,
    val physicsStepMs: Double = 0.0
) {
    val bodyName: String
        get() = when (dominantBodyId) {
            0 -> "Helios"; 1 -> "Terra"; 2 -> "Luna"; 3 -> "Ares"; 4 -> "Vesta"; 5 -> "Jove"; else -> "Terra"
        }
    val fuelPercent: Double get() = if (maxFuelKg > 0.0) (fuelKg / maxFuelKg) * 100.0 else 0.0
}

class OrbitalEngineBridge : AutoCloseable {
    companion object {
        init { System.loadLibrary("orbital_native") }
        const val ACTION_DEPLOY_PARACHUTE = 1
        const val ACTION_TOGGLE_LEGS = 2
        const val ACTION_TOGGLE_SOLAR = 3
        const val ACTION_TOGGLE_RCS = 4
        const val ACTION_UNDOCK = 5
    }

    private var nativeHandle: Long = nativeCreate()

    fun setSurface(surface: Surface?) { if (nativeHandle != 0L) nativeSetSurface(nativeHandle, surface) }
    fun resizeSurface(width: Int, height: Int) { if (nativeHandle != 0L) nativeResizeSurface(nativeHandle, width, height) }
    fun stepAndRender() { if (nativeHandle != 0L) nativeStepAndRender(nativeHandle) }

    fun loadTexturesFromAssets(context: Context) {
        if (nativeHandle == 0L) return
        val slots = listOf(
            0 to "textures/planet_terra.jpg",
            1 to "textures/planet_luna.jpg",
            2 to "textures/planet_ares.jpg",
            3 to "textures/planet_jove.jpg",
            4 to "textures/station_alpha.jpg",
            5 to "textures/spacecraft_atlas.jpg"
        )
        val opts = BitmapFactory.Options().apply { inPreferredConfig = Bitmap.Config.ARGB_8888 }
        for ((slot, assetPath) in slots) {
            runCatching {
                context.assets.open(assetPath).use { stream ->
                    val bmp = BitmapFactory.decodeStream(stream, null, opts) ?: return@use
                    val rgbaBmp = if (bmp.config != Bitmap.Config.ARGB_8888) {
                        bmp.copy(Bitmap.Config.ARGB_8888, false).also { bmp.recycle() }
                    } else bmp
                    val buf = ByteBuffer.allocate(rgbaBmp.byteCount)
                    rgbaBmp.copyPixelsToBuffer(buf)
                    nativeUploadTexture(nativeHandle, slot, rgbaBmp.width, rgbaBmp.height, buf.array())
                    rgbaBmp.recycle()
                }
            }
        }
    }
    fun setControls(
        rotLeft: Boolean = false, rotRight: Boolean = false, thrUp: Boolean = false, thrDown: Boolean = false,
        rcsFwd: Boolean = false, rcsBack: Boolean = false, rcsLeft: Boolean = false, rcsRight: Boolean = false
    ) {
        if (nativeHandle != 0L) nativeSetControls(nativeHandle, rotLeft, rotRight, thrUp, thrDown, rcsFwd, rcsBack, rcsLeft, rcsRight)
    }
    fun setThrottle(throttle: Double, active: Boolean) { if (nativeHandle != 0L) nativeSetThrottle(nativeHandle, throttle, active) }
    fun triggerStage(): Boolean = if (nativeHandle != 0L) nativeStage(nativeHandle) else false
    fun setAutopilot(modeCode: Int) { if (nativeHandle != 0L) nativeSetAutopilot(nativeHandle, modeCode) }
    fun setTimeWarp(warp: Double, paused: Boolean) { if (nativeHandle != 0L) nativeSetTimeWarp(nativeHandle, warp, paused) }
    fun setFlightMode(flightModeCode: Int, nBody: Boolean, qualityLevel: Int) {
        if (nativeHandle != 0L) nativeSetFlightMode(nativeHandle, flightModeCode, nBody, qualityLevel)
    }
    fun setCameraZoom(metersPerPixel: Double) { if (nativeHandle != 0L) nativeSetCameraZoom(nativeHandle, metersPerPixel) }
    fun triggerAction(actionCode: Int) { if (nativeHandle != 0L) nativeTriggerAction(nativeHandle, actionCode) }
    fun loadMission(missionId: Int, customPartsCsv: String? = null) {
        if (nativeHandle != 0L) nativeLoadMission(nativeHandle, missionId, customPartsCsv)
    }
    fun setManeuverNode(active: Boolean, leadTimeS: Double, progradeMs: Double, radialMs: Double) {
        if (nativeHandle != 0L) nativeSetManeuverNode(nativeHandle, active, leadTimeS, progradeMs, radialMs)
    }
    fun saveState(): String = if (nativeHandle != 0L) nativeSaveState(nativeHandle) else ""
    fun loadState(serialized: String): Boolean = if (nativeHandle != 0L) nativeLoadState(nativeHandle, serialized) else false
    fun predictTrajectory(durationS: Double, steps: Int): DoubleArray =
        if (nativeHandle != 0L) nativePredictTrajectory(nativeHandle, durationS, steps) else DoubleArray(0)
    fun getRendererInfo(): String = if (nativeHandle != 0L) nativeGetRendererInfo(nativeHandle) else "OpenGL ES 3.0"

    fun readTelemetry(): TelemetrySnapshot {
        if (nativeHandle == 0L) return TelemetrySnapshot()
        val a = nativeGetTelemetryArray(nativeHandle)
        if (a.size < 34) return TelemetrySnapshot()
        val m = a[31].toInt()
        return TelemetrySnapshot(
            metS = a[0], timeWarp = a[1], dominantBodyId = a[2].toInt(),
            altitudeM = a[3], orbitalSpeedMs = a[4], verticalSpeedMs = a[5], horizontalSpeedMs = a[6],
            apoapsisAltM = a[7], periapsisAltM = a[8], periodS = a[9], eccentricity = a[10], inclinationDeg = a[11],
            massKg = a[12], fuelKg = a[13], maxFuelKg = a[14], fuelFlowKgS = a[15],
            throttle = a[16], thrustN = a[17], deltaVRemainingMs = a[18],
            currentStage = a[19].toInt(), totalStages = a[20].toInt(), gForce = a[21],
            pressurePa = a[22], dynamicPressurePa = a[23], machNumber = a[24],
            temperatureK = a[25], batteryPercent = a[26],
            dockingDistanceM = a[27], dockingRelSpeedMs = a[28], dockingAlignErrDeg = a[29],
            warningFlags = a[30].toInt(), missionStatus = m / 100, objectivesCompleted = (m % 100) / 10,
            objectivesTotal = m % 10, fps = a[32], physicsStepMs = a[33]
        )
    }

    override fun close() {
        if (nativeHandle != 0L) { nativeDestroy(nativeHandle); nativeHandle = 0L }
    }

    private external fun nativeCreate(): Long
    private external fun nativeDestroy(handle: Long)
    private external fun nativeSetSurface(handle: Long, surface: Surface?)
    private external fun nativeResizeSurface(handle: Long, width: Int, height: Int)
    private external fun nativeStepAndRender(handle: Long)
    private external fun nativeSetControls(
        handle: Long, rotL: Boolean, rotR: Boolean, thrUp: Boolean, thrDown: Boolean,
        rcsFwd: Boolean, rcsBack: Boolean, rcsL: Boolean, rcsR: Boolean
    )
    private external fun nativeSetThrottle(handle: Long, throttle: Double, active: Boolean)
    private external fun nativeStage(handle: Long): Boolean
    private external fun nativeSetAutopilot(handle: Long, mode: Int)
    private external fun nativeSetTimeWarp(handle: Long, warp: Double, paused: Boolean)
    private external fun nativeSetFlightMode(handle: Long, flightMode: Int, nBody: Boolean, quality: Int)
    private external fun nativeSetCameraZoom(handle: Long, metersPerPixel: Double)
    private external fun nativeTriggerAction(handle: Long, actionCode: Int)
    private external fun nativeLoadMission(handle: Long, missionId: Int, customPartsCsv: String?)
    private external fun nativeSetManeuverNode(handle: Long, active: Boolean, leadTimeS: Double, progradeMs: Double, radialMs: Double)
    private external fun nativeSaveState(handle: Long): String
    private external fun nativeLoadState(handle: Long, serialized: String): Boolean
    private external fun nativeGetTelemetryArray(handle: Long): DoubleArray
    private external fun nativePredictTrajectory(handle: Long, durationS: Double, steps: Int): DoubleArray
    private external fun nativeUploadTexture(handle: Long, slot: Int, width: Int, height: Int, rgba: ByteArray)
    private external fun nativeGetRendererInfo(handle: Long): String
}
