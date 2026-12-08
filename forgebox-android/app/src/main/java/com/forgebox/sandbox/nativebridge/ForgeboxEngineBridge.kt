package com.forgebox.sandbox.nativebridge

import android.view.Surface

object ForgeboxEngineBridge {
    init {
        System.loadLibrary("forgebox_engine")
    }

    external fun nativeInitEngine()
    external fun nativeAttachSurface(surface: Surface, widthPx: Int, heightPx: Int): Boolean
    external fun nativeResizeSurface(widthPx: Int, heightPx: Int)
    external fun nativeDetachSurface()
    external fun nativeStepAndRender()

    external fun nativeSetPlayState(playing: Boolean, timeScale: Double)
    external fun nativeResetToPreTestSnapshot(): Boolean
    external fun nativeLoadStarterContraption(presetIndex: Int)
    external fun nativeClearArena(arenaId: Int)

    external fun nativeSpawnPartAtScreen(partId: String, screenXPx: Float, screenYPx: Float): Int
    external fun nativeDragBodyToScreen(bodyId: Int, screenXPx: Float, screenYPx: Float)
    external fun nativeFinishDragAndSnap(bodyId: Int, defaultJointType: Int): Boolean
    external fun nativeHitTestBodyAtScreen(screenXPx: Float, screenYPx: Float): Int
    external fun nativeConnectBodiesAtScreen(
        jointType: Int,
        bodyIdA: Int,
        screenBX: Float,
        screenBY: Float,
        channel: Int
    ): Int

    external fun nativeRotateSelectedBody(deltaAngleRad: Double)
    external fun nativeSetSelectedBodyChannel(channelId: Int)
    external fun nativeDeleteSelectedBody(): Boolean
    external fun nativeUndo(): Boolean
    external fun nativeRedo(): Boolean

    external fun nativeSetControls(
        driveAxis: Double,
        chA: Boolean,
        chB: Boolean,
        chC: Boolean,
        chD: Boolean
    )

    external fun nativePanCamera(dxPx: Float, dyPx: Float)
    external fun nativeZoomCamera(zoomFactor: Float)
    external fun nativeSetShowStressOverlay(enabled: Boolean)

    external fun nativeGetTelemetry(): DoubleArray
    external fun nativeSerializeBlueprint(): String
    external fun nativeDeserializeBlueprint(data: String): Boolean
}
