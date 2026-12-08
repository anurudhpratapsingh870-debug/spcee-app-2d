#include "engine/Materials.hpp"
#include "engine/PhysicsWorld.hpp"
#include "renderer/WorkshopRenderer.hpp"

#include <android/native_window_jni.h>
#include <jni.h>
#include <chrono>
#include <mutex>
#include <string>

namespace {

std::mutex gEngineMutex;
forgebox::SandboxWorld gWorld{};
forgebox::WorkshopRenderer gRenderer{};
double gLastFps{60.0};
double gLastPhysicsMs{0.35};
std::chrono::steady_clock::time_point gLastFrameTp = std::chrono::steady_clock::now();

}  // namespace

extern "C" {

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeInitEngine(
    JNIEnv* /*env*/, jobject /*thiz*/
) {
    std::scoped_lock lock(gEngineMutex);
    gWorld.loadStarterContraption(0);
    gLastFrameTp = std::chrono::steady_clock::now();
}

JNIEXPORT jboolean JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeAttachSurface(
    JNIEnv* env, jobject /*thiz*/, jobject surface, jint widthPx, jint heightPx
) {
    std::scoped_lock lock(gEngineMutex);
    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    if (!window) return JNI_FALSE;
    const bool ok = gRenderer.initSurface(window, widthPx, heightPx);
    return ok ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeResizeSurface(
    JNIEnv* /*env*/, jobject /*thiz*/, jint widthPx, jint heightPx
) {
    std::scoped_lock lock(gEngineMutex);
    gRenderer.resize(widthPx, heightPx);
}

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeDetachSurface(
    JNIEnv* /*env*/, jobject /*thiz*/
) {
    std::scoped_lock lock(gEngineMutex);
    gRenderer.destroySurface();
}

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeStepAndRender(
    JNIEnv* /*env*/, jobject /*thiz*/
) {
    std::scoped_lock lock(gEngineMutex);
    const auto now = std::chrono::steady_clock::now();
    const double frameDt = std::chrono::duration<double>(now - gLastFrameTp).count();
    gLastFrameTp = now;
    if (frameDt > 1e-4) {
        gLastFps = 0.90 * gLastFps + 0.10 * (1.0 / frameDt);
    }
    gLastPhysicsMs = gWorld.advanceFrame(frameDt);
    gRenderer.renderFrame(gWorld);
}

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeSetPlayState(
    JNIEnv* /*env*/, jobject /*thiz*/, jboolean playing, jdouble timeScale
) {
    std::scoped_lock lock(gEngineMutex);
    if (playing && !gWorld.isPlaying) {
        gWorld.capturePreTestSnapshot();
    }
    gWorld.isPlaying = (playing == JNI_TRUE);
    gWorld.timeScale = static_cast<double>(timeScale);
}

JNIEXPORT jboolean JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeResetToPreTestSnapshot(
    JNIEnv* /*env*/, jobject /*thiz*/
) {
    std::scoped_lock lock(gEngineMutex);
    return gWorld.restorePreTestSnapshot() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeLoadStarterContraption(
    JNIEnv* /*env*/, jobject /*thiz*/, jint presetIndex
) {
    std::scoped_lock lock(gEngineMutex);
    gWorld.isPlaying = false;
    gWorld.timeScale = 0.0;
    gWorld.loadStarterContraption(static_cast<int>(presetIndex));
    gRenderer.resetCamera();
}

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeClearArena(
    JNIEnv* /*env*/, jobject /*thiz*/, jint arenaId
) {
    std::scoped_lock lock(gEngineMutex);
    gWorld.isPlaying = false;
    gWorld.timeScale = 0.0;
    gWorld.clearArena(static_cast<forgebox::ArenaId>(arenaId));
    gWorld.capturePreTestSnapshot();
}

JNIEXPORT jint JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeSpawnPartAtScreen(
    JNIEnv* env, jobject /*thiz*/, jstring partIdJstr, jfloat screenXPx, jfloat screenYPx
) {
    std::scoped_lock lock(gEngineMutex);
    const char* raw = env->GetStringUTFChars(partIdJstr, nullptr);
    const std::string partId(raw ? raw : "beam_steel_long");
    if (raw) env->ReleaseStringUTFChars(partIdJstr, raw);

    gWorld.pushUndoSnapshot();
    const forgebox::Vec2 worldPt = gRenderer.screenToWorld(screenXPx, screenYPx);
    const int id = gWorld.spawnPart(partId, worldPt, 0.0, false);
    gWorld.activeSnapPreview = gWorld.findBestSocketSnap(id, 0.65);
    return static_cast<jint>(id);
}

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeDragBodyToScreen(
    JNIEnv* /*env*/, jobject /*thiz*/, jint bodyId, jfloat screenXPx, jfloat screenYPx
) {
    std::scoped_lock lock(gEngineMutex);
    auto* b = gWorld.findBody(static_cast<int>(bodyId));
    if (!b || b->isStatic) return;
    const forgebox::Vec2 worldPt = gRenderer.screenToWorld(screenXPx, screenYPx);
    b->pos = worldPt;
    b->prevPos = worldPt;
    b->vel = {0.0, 0.0};
    b->angularVelRadS = 0.0;
    gWorld.activeSnapPreview = gWorld.findBestSocketSnap(b->id, 0.65);
}

JNIEXPORT jboolean JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeFinishDragAndSnap(
    JNIEnv* /*env*/, jobject /*thiz*/, jint bodyId, jint defaultJointType
) {
    std::scoped_lock lock(gEngineMutex);
    const bool snapped = gWorld.snapAndJoinBody(
        static_cast<int>(bodyId),
        static_cast<forgebox::JointType>(defaultJointType)
    );
    gWorld.activeSnapPreview = {};
    if (!gWorld.isPlaying) {
        gWorld.capturePreTestSnapshot();
    }
    return snapped ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jint JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeHitTestBodyAtScreen(
    JNIEnv* /*env*/, jobject /*thiz*/, jfloat screenXPx, jfloat screenYPx
) {
    std::scoped_lock lock(gEngineMutex);
    const forgebox::Vec2 worldPt = gRenderer.screenToWorld(screenXPx, screenYPx);
    const int hitId = gWorld.hitTestBody(worldPt);
    if (hitId > 0) {
        gWorld.selectedBodyId = hitId;
    }
    return static_cast<jint>(hitId);
}

JNIEXPORT jint JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeConnectBodiesAtScreen(
    JNIEnv* /*env*/, jobject /*thiz*/, jint jointType, jint bodyIdA, jfloat screenBX, jfloat screenBY, jint channel
) {
    std::scoped_lock lock(gEngineMutex);
    const forgebox::Vec2 worldB = gRenderer.screenToWorld(screenBX, screenBY);
    const int bodyIdB = gWorld.hitTestBody(worldB);
    if (bodyIdA <= 0 || bodyIdB <= 0 || bodyIdA == bodyIdB) return -1;

    const auto* a = gWorld.findBody(bodyIdA);
    const auto* b = gWorld.findBody(bodyIdB);
    if (!a || !b) return -1;

    gWorld.pushUndoSnapshot();
    const forgebox::Vec2 localB = b->worldToLocal(worldB);
    const forgebox::Vec2 localA = a->worldToLocal(worldB);
    return static_cast<jint>(gWorld.createJoint(
        static_cast<forgebox::JointType>(jointType),
        bodyIdA, bodyIdB, localA, localB,
        static_cast<forgebox::SignalChannel>(channel)
    ));
}

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeRotateSelectedBody(
    JNIEnv* /*env*/, jobject /*thiz*/, jdouble deltaAngleRad
) {
    std::scoped_lock lock(gEngineMutex);
    if (auto* b = gWorld.findBody(gWorld.selectedBodyId)) {
        if (!b->isStatic) {
            gWorld.pushUndoSnapshot();
            b->angleRad = forgebox::normalizeAngle(b->angleRad + deltaAngleRad);
            b->prevAngleRad = b->angleRad;
        }
    }
}

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeSetSelectedBodyChannel(
    JNIEnv* /*env*/, jobject /*thiz*/, jint channelId
) {
    std::scoped_lock lock(gEngineMutex);
    if (auto* b = gWorld.findBody(gWorld.selectedBodyId)) {
        b->channel = static_cast<forgebox::SignalChannel>(channelId);
    }
}

JNIEXPORT jboolean JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeDeleteSelectedBody(
    JNIEnv* /*env*/, jobject /*thiz*/
) {
    std::scoped_lock lock(gEngineMutex);
    if (gWorld.selectedBodyId <= 0) return JNI_FALSE;
    gWorld.pushUndoSnapshot();
    return gWorld.deleteBody(gWorld.selectedBodyId) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeUndo(
    JNIEnv* /*env*/, jobject /*thiz*/
) {
    std::scoped_lock lock(gEngineMutex);
    return gWorld.undo() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeRedo(
    JNIEnv* /*env*/, jobject /*thiz*/
) {
    std::scoped_lock lock(gEngineMutex);
    return gWorld.redo() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeSetControls(
    JNIEnv* /*env*/, jobject /*thiz*/, jdouble driveAxis,
    jboolean chA, jboolean chB, jboolean chC, jboolean chD
) {
    std::scoped_lock lock(gEngineMutex);
    gWorld.controls.driveAxis = static_cast<double>(driveAxis);
    gWorld.controls.channelA = (chA == JNI_TRUE);
    gWorld.controls.channelB = (chB == JNI_TRUE);
    gWorld.controls.channelC = (chC == JNI_TRUE);
    gWorld.controls.channelD = (chD == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativePanCamera(
    JNIEnv* /*env*/, jobject /*thiz*/, jfloat dxPx, jfloat dyPx
) {
    std::scoped_lock lock(gEngineMutex);
    gRenderer.panCameraPx(dxPx, dyPx);
}

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeZoomCamera(
    JNIEnv* /*env*/, jobject /*thiz*/, jfloat zoomFactor
) {
    std::scoped_lock lock(gEngineMutex);
    gRenderer.zoomCamera(zoomFactor);
}

JNIEXPORT void JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeSetShowStressOverlay(
    JNIEnv* /*env*/, jobject /*thiz*/, jboolean enabled
) {
    std::scoped_lock lock(gEngineMutex);
    gRenderer.setShowStressOverlay(enabled == JNI_TRUE);
}

JNIEXPORT jdoubleArray JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeGetTelemetry(
    JNIEnv* env, jobject /*thiz*/
) {
    std::scoped_lock lock(gEngineMutex);
    const auto t = gWorld.buildTelemetry(gLastFps, gLastPhysicsMs);
    double selectedMass = 0.0;
    double selectedAngleDeg = 0.0;
    double selectedChannel = 0.0;
    if (const auto* sb = gWorld.findBody(t.selectedBodyId)) {
        selectedMass = sb->massKg;
        selectedAngleDeg = sb->angleRad * (180.0 / forgebox::kPi);
        selectedChannel = static_cast<double>(sb->channel);
    }

    const double buf[15] = {
        t.simTimeS,
        t.timeScale,
        t.isPlaying ? 1.0 : 0.0,
        static_cast<double>(t.arenaId),
        static_cast<double>(t.bodyCount),
        static_cast<double>(t.jointCount),
        static_cast<double>(t.brokenJointsCount),
        t.totalContraptionMassKg,
        t.maxBodySpeedMs,
        t.maxJointStressRatio,
        static_cast<double>(t.selectedBodyId),
        selectedMass,
        selectedAngleDeg,
        selectedChannel,
        t.fps
    };
    jdoubleArray arr = env->NewDoubleArray(15);
    if (arr) {
        env->SetDoubleArrayRegion(arr, 0, 15, buf);
    }
    return arr;
}

JNIEXPORT jstring JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeSerializeBlueprint(
    JNIEnv* env, jobject /*thiz*/
) {
    std::scoped_lock lock(gEngineMutex);
    const std::string data = gWorld.serializeBlueprint();
    return env->NewStringUTF(data.c_str());
}

JNIEXPORT jboolean JNICALL
Java_com_forgebox_sandbox_nativebridge_ForgeboxEngineBridge_nativeDeserializeBlueprint(
    JNIEnv* env, jobject /*thiz*/, jstring dataJstr
) {
    std::scoped_lock lock(gEngineMutex);
    const char* raw = env->GetStringUTFChars(dataJstr, nullptr);
    const std::string data(raw ? raw : "");
    if (raw) env->ReleaseStringUTFChars(dataJstr, raw);
    const bool ok = gWorld.deserializeBlueprint(data);
    if (ok) {
        gWorld.capturePreTestSnapshot();
    }
    return ok ? JNI_TRUE : JNI_FALSE;
}

}  // extern "C"
