#include "../engine/Missions.hpp"
#include "../engine/Orbit.hpp"
#include "../engine/Parts.hpp"
#include "../engine/PhysicsEngine.hpp"
#include "../renderer/GlRenderer.hpp"
#include "../renderer/VulkanBackend.hpp"

#include <android/native_window_jni.h>
#include <jni.h>

#include <algorithm>
#include <chrono>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct NativeEngineInstance {
    std::mutex mutex;
    orbital::PhysicsWorld world{};
    orbital::MissionRuntime mission{};
    orbital::ControlInput input{};
    orbital::GlRenderer renderer{};
    orbital::VulkanCapabilities vulkanCaps{};
    double smoothedFps{60.0};
    double lastPhysicsMs{0.0};
    std::chrono::steady_clock::time_point lastFrame{std::chrono::steady_clock::now()};

    NativeEngineInstance() {
        vulkanCaps = orbital::probeVulkanCapabilities();
        orbital::initializeMissionWorld(world, mission, orbital::MissionId::BasicSpaceflight);
    }
};

NativeEngineInstance* fromHandle(jlong h) { return reinterpret_cast<NativeEngineInstance*>(h); }

std::vector<std::string> splitCsv(const std::string& csv) {
    std::vector<std::string> out;
    std::stringstream ss(csv);
    std::string item;
    while (std::getline(ss, item, ',')) if (!item.empty()) out.push_back(item);
    return out;
}

}  // namespace

extern "C" {

JNIEXPORT jlong JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeCreate(JNIEnv*, jobject) {
    return reinterpret_cast<jlong>(new NativeEngineInstance());
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeDestroy(JNIEnv*, jobject, jlong h) {
    auto* inst = fromHandle(h);
    if (!inst) return;
    { std::lock_guard<std::mutex> lock(inst->mutex); inst->renderer.detachWindow(); }
    delete inst;
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeSetSurface(JNIEnv* env, jobject, jlong h, jobject surf) {
    auto* inst = fromHandle(h); if (!inst) return;
    std::lock_guard<std::mutex> lock(inst->mutex);
    if (!surf) { inst->renderer.detachWindow(); return; }
    inst->renderer.attachWindow(ANativeWindow_fromSurface(env, surf));
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeResizeSurface(JNIEnv*, jobject, jlong h, jint w, jint ht) {
    auto* inst = fromHandle(h); if (!inst) return;
    std::lock_guard<std::mutex> lock(inst->mutex);
    inst->renderer.resize(w, ht);
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeStepAndRender(JNIEnv*, jobject, jlong h) {
    auto* inst = fromHandle(h); if (!inst) return;
    std::lock_guard<std::mutex> lock(inst->mutex);
    const auto now = std::chrono::steady_clock::now();
    const double dt = std::chrono::duration<double>(now - inst->lastFrame).count();
    inst->lastFrame = now;
    if (dt > 0.0005 && dt < 0.5) inst->smoothedFps = inst->smoothedFps * 0.9 + (1.0 / dt) * 0.1;
    inst->lastPhysicsMs = inst->world.advanceFrame(dt, inst->input);
    orbital::evaluateMission(inst->world, inst->mission);
    inst->renderer.renderFrame(inst->world);
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeSetControls(
    JNIEnv*, jobject, jlong h, jboolean rL, jboolean rR, jboolean tU, jboolean tD,
    jboolean rcsF, jboolean rcsB, jboolean rcsL, jboolean rcsR
) {
    auto* inst = fromHandle(h); if (!inst) return;
    std::lock_guard<std::mutex> lock(inst->mutex);
    inst->input = {static_cast<bool>(rL), static_cast<bool>(rR), static_cast<bool>(tU), static_cast<bool>(tD),
                   static_cast<bool>(rcsF), static_cast<bool>(rcsB), static_cast<bool>(rcsL), static_cast<bool>(rcsR)};
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeSetThrottle(JNIEnv*, jobject, jlong h, jdouble thr, jboolean act) {
    auto* inst = fromHandle(h); if (!inst) return;
    std::lock_guard<std::mutex> lock(inst->mutex);
    inst->world.craft.throttle = std::clamp(thr, 0.0, 1.0);
    inst->world.craft.engineActive = act && inst->world.craft.throttle > 0.001;
}

JNIEXPORT jboolean JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeStage(JNIEnv*, jobject, jlong h) {
    auto* inst = fromHandle(h); if (!inst) return JNI_FALSE;
    std::lock_guard<std::mutex> lock(inst->mutex);
    return inst->world.triggerStageSeparation() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeSetAutopilot(JNIEnv*, jobject, jlong h, jint mode) {
    auto* inst = fromHandle(h); if (!inst) return;
    std::lock_guard<std::mutex> lock(inst->mutex);
    inst->world.autopilot = static_cast<orbital::AutopilotMode>(mode);
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeSetTimeWarp(JNIEnv*, jobject, jlong h, jdouble w, jboolean p) {
    auto* inst = fromHandle(h); if (!inst) return;
    std::lock_guard<std::mutex> lock(inst->mutex);
    inst->world.timeWarp = std::clamp(w, 1.0, 1000.0);
    inst->world.paused = p;
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeSetFlightMode(JNIEnv*, jobject, jlong h, jint fm, jboolean nb, jint q) {
    auto* inst = fromHandle(h); if (!inst) return;
    std::lock_guard<std::mutex> lock(inst->mutex);
    inst->world.settings.flightMode = static_cast<orbital::FlightMode>(fm);
    inst->world.settings.nBodyGravity = nb;
    inst->world.settings.qualityLevel = q;
    inst->renderer.setQualityLevel(q);
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeSetCameraZoom(JNIEnv*, jobject, jlong h, jdouble mpp) {
    auto* inst = fromHandle(h); if (!inst) return;
    std::lock_guard<std::mutex> lock(inst->mutex);
    inst->renderer.setCameraZoom(mpp);
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeTriggerAction(JNIEnv*, jobject, jlong h, jint code) {
    auto* inst = fromHandle(h); if (!inst) return;
    std::lock_guard<std::mutex> lock(inst->mutex);
    if (code == 1) inst->world.deployParachute();
    else if (code == 2) inst->world.toggleLandingLegs();
    else if (code == 3) inst->world.toggleSolarPanels();
    else if (code == 4) inst->world.craft.rcsActive = !inst->world.craft.rcsActive;
    else if (code == 5) inst->world.undockFromStation();
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeLoadMission(JNIEnv* env, jobject, jlong h, jint mid, jstring csv) {
    auto* inst = fromHandle(h); if (!inst) return;
    std::vector<std::string> parts;
    if (csv) {
        const char* c = env->GetStringUTFChars(csv, nullptr);
        if (c) { parts = splitCsv(c); env->ReleaseStringUTFChars(csv, c); }
    }
    std::lock_guard<std::mutex> lock(inst->mutex);
    orbital::initializeMissionWorld(inst->world, inst->mission, static_cast<orbital::MissionId>(mid), parts.empty() ? nullptr : &parts);
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeSetManeuverNode(JNIEnv*, jobject, jlong h, jboolean act, jdouble leadS, jdouble pro, jdouble rad) {
    auto* inst = fromHandle(h); if (!inst) return;
    std::lock_guard<std::mutex> lock(inst->mutex);
    inst->world.maneuverNode = {
        static_cast<bool>(act), inst->world.simTimeS + std::max(5.0, leadS),
        pro, rad, inst->world.dominantBodyId, false, {}
    };
}

JNIEXPORT jstring JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeSaveState(JNIEnv* env, jobject, jlong h) {
    auto* inst = fromHandle(h); if (!inst) return env->NewStringUTF("");
    std::lock_guard<std::mutex> lock(inst->mutex);
    return env->NewStringUTF(orbital::serializeWorldState(inst->world, inst->mission).c_str());
}

JNIEXPORT jboolean JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeLoadState(JNIEnv* env, jobject, jlong h, jstring s) {
    auto* inst = fromHandle(h); if (!inst || !s) return JNI_FALSE;
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string str(c ? c : "");
    if (c) env->ReleaseStringUTFChars(s, c);
    std::lock_guard<std::mutex> lock(inst->mutex);
    return orbital::deserializeWorldState(str, inst->world, inst->mission) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jdoubleArray JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeGetTelemetryArray(JNIEnv* env, jobject, jlong h) {
    constexpr int kN = 34;
    jdoubleArray arr = env->NewDoubleArray(kN);
    auto* inst = fromHandle(h); if (!inst || !arr) return arr;
    orbital::TelemetrySnapshot s{}; int comp = 0, tot = 0, st = 0;
    {
        std::lock_guard<std::mutex> lock(inst->mutex);
        s = inst->world.buildTelemetry(inst->smoothedFps, inst->lastPhysicsMs);
        comp = orbital::countCompletedObjectives(inst->mission);
        tot = inst->mission.objectiveCount; st = inst->mission.status;
    }
    jdouble b[kN] = {
        s.metS, s.timeWarp, static_cast<double>(s.dominantBodyId),
        s.orbit.altitudeM, s.orbit.orbitalSpeedMs, s.orbit.verticalSpeedMs, s.orbit.horizontalSpeedMs,
        s.orbit.apoapsisAltM, s.orbit.periapsisAltM, s.orbit.periodS, s.orbit.eccentricity, s.orbit.inclinationDeg,
        s.massKg, s.fuelKg, s.maxFuelKg, s.fuelFlowKgS, s.throttle, s.thrustN, s.deltaVRemainingMs,
        static_cast<double>(s.currentStage), static_cast<double>(s.totalStages),
        s.gForce, s.atmosphere.pressurePa, s.atmosphere.dynamicPressurePa, s.atmosphere.machNumber,
        s.temperatureK, s.batteryPercent,
        s.docking.valid ? s.docking.distanceM : -1.0, s.docking.valid ? s.docking.relSpeedMs : 0.0,
        s.docking.valid ? s.docking.alignmentErrorDeg : 0.0,
        static_cast<double>(s.warningFlags), static_cast<double>(st * 100 + comp * 10 + tot),
        s.fps, s.physicsStepMs
    };
    env->SetDoubleArrayRegion(arr, 0, kN, b);
    return arr;
}

JNIEXPORT jdoubleArray JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativePredictTrajectory(JNIEnv* env, jobject, jlong h, jdouble durS, jint steps) {
    auto* inst = fromHandle(h); if (!inst) return env->NewDoubleArray(0);
    orbital::TrajectoryPrediction pred{}; orbital::Vec2 cPos{};
    {
        std::lock_guard<std::mutex> lock(inst->mutex);
        cPos = orbital::getBodyStateAtTime(inst->world.dominantBodyId, inst->world.simTimeS).pos;
        pred = orbital::predictTrajectoryRK4(inst->world.craft.pos, inst->world.craft.vel, inst->world.simTimeS, durS, steps,
            inst->world.settings.nBodyGravity, inst->world.maneuverNode.active ? &inst->world.maneuverNode : nullptr,
            inst->world.targetBodyId, inst->world.targetStation);
    }
    const jsize n = static_cast<jsize>(pred.points.size() * 2);
    jdoubleArray arr = env->NewDoubleArray(n);
    std::vector<jdouble> flat; flat.reserve(static_cast<std::size_t>(n));
    for (const auto& pt : pred.points) { flat.push_back(pt.worldPos.x - cPos.x); flat.push_back(pt.worldPos.y - cPos.y); }
    if (!flat.empty()) env->SetDoubleArrayRegion(arr, 0, n, flat.data());
    return arr;
}

JNIEXPORT void JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeUploadTexture(
    JNIEnv* env, jobject, jlong h, jint slot, jint width, jint height, jbyteArray rgbaBytes
) {
    auto* inst = fromHandle(h);
    if (!inst || !rgbaBytes || width <= 0 || height <= 0) return;
    const jsize len = env->GetArrayLength(rgbaBytes);
    if (len <= 0) return;
    jbyte* ptr = env->GetByteArrayElements(rgbaBytes, nullptr);
    if (!ptr) return;
    {
        std::lock_guard<std::mutex> lock(inst->mutex);
        inst->renderer.uploadTextureRGBA(slot, width, height, reinterpret_cast<const std::uint8_t*>(ptr), static_cast<std::size_t>(len));
    }
    env->ReleaseByteArrayElements(rgbaBytes, ptr, JNI_ABORT);
}

JNIEXPORT jstring JNICALL Java_com_orbital_sim_nativebridge_OrbitalEngineBridge_nativeGetRendererInfo(JNIEnv* env, jobject, jlong h) {
    auto* inst = fromHandle(h);
    if (!inst) return env->NewStringUTF("OpenGL ES 3.0");
    const std::string info = inst->vulkanCaps.supported
        ? ("Vulkan " + std::to_string(inst->vulkanCaps.apiMajor) + "." + std::to_string(inst->vulkanCaps.apiMinor) + " (" + inst->vulkanCaps.deviceName + ") + GLES 3.0 PBR Textures")
        : "OpenGL ES 3.0 Native Surface + PBR Textures";
    return env->NewStringUTF(info.c_str());
}

}  // extern "C"
