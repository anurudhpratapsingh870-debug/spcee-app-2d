#include "WorkshopRenderer.hpp"

#include "engine/Materials.hpp"

#include <algorithm>
#include <cmath>

namespace forgebox {

namespace {

constexpr const char* kVertexShaderSrc = R"(#version 300 es
precision highp float;
layout(location = 0) in vec2 aPosWorld;
layout(location = 1) in vec4 aColor;
uniform vec2 uCamCenter;
uniform vec2 uHalfSpan;
out vec4 vColor;
void main() {
    vec2 ndc = (aPosWorld - uCamCenter) / uHalfSpan;
    gl_Position = vec4(ndc, 0.0, 1.0);
    vColor = aColor;
}
)";

constexpr const char* kFragmentShaderSrc = R"(#version 300 es
precision mediump float;
in vec4 vColor;
out vec4 fragColor;
void main() {
    fragColor = vColor;
}
)";

GLuint compileStage(GLenum type, const char* src) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

}  // namespace

WorkshopRenderer::~WorkshopRenderer() {
    destroySurface();
}

bool WorkshopRenderer::initSurface(EGLNativeWindowType window, int widthPx, int heightPx) {
    destroySurface();
    widthPx_ = std::max(1, widthPx);
    heightPx_ = std::max(1, heightPx);

    display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display_ == EGL_NO_DISPLAY) return false;
    if (!eglInitialize(display_, nullptr, nullptr)) return false;

    const EGLint configAttribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig config = nullptr;
    EGLint numConfigs = 0;
    if (!eglChooseConfig(display_, configAttribs, &config, 1, &numConfigs) || numConfigs < 1) {
        return false;
    }

    const EGLint ctxAttribs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context_ = eglCreateContext(display_, config, EGL_NO_CONTEXT, ctxAttribs);
    surface_ = eglCreateWindowSurface(display_, config, window, nullptr);
    if (context_ == EGL_NO_CONTEXT || surface_ == EGL_NO_SURFACE) {
        destroySurface();
        return false;
    }

    if (!eglMakeCurrent(display_, surface_, surface_, context_)) {
        destroySurface();
        return false;
    }

    if (!compileShaders()) {
        destroySurface();
        return false;
    }

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(ColorVertex), reinterpret_cast<const void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(ColorVertex), reinterpret_cast<const void*>(2 * sizeof(float)));
    glBindVertexArray(0);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glViewport(0, 0, widthPx_, heightPx_);
    return true;
}

void WorkshopRenderer::resize(int widthPx, int heightPx) {
    widthPx_ = std::max(1, widthPx);
    heightPx_ = std::max(1, heightPx);
    if (display_ != EGL_NO_DISPLAY) {
        glViewport(0, 0, widthPx_, heightPx_);
    }
}

void WorkshopRenderer::destroySurface() {
    if (display_ != EGL_NO_DISPLAY) {
        eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (shaderProg_ != 0) {
            glDeleteProgram(shaderProg_);
            shaderProg_ = 0;
        }
        if (vbo_ != 0) {
            glDeleteBuffers(1, &vbo_);
            vbo_ = 0;
        }
        if (vao_ != 0) {
            glDeleteVertexArrays(1, &vao_);
            vao_ = 0;
        }
        if (surface_ != EGL_NO_SURFACE) {
            eglDestroySurface(display_, surface_);
            surface_ = EGL_NO_SURFACE;
        }
        if (context_ != EGL_NO_CONTEXT) {
            eglDestroyContext(display_, context_);
            context_ = EGL_NO_CONTEXT;
        }
        eglTerminate(display_);
        display_ = EGL_NO_DISPLAY;
    }
}

bool WorkshopRenderer::compileShaders() {
    const GLuint vs = compileStage(GL_VERTEX_SHADER, kVertexShaderSrc);
    const GLuint fs = compileStage(GL_FRAGMENT_SHADER, kFragmentShaderSrc);
    if (!vs || !fs) return false;

    shaderProg_ = glCreateProgram();
    glAttachShader(shaderProg_, vs);
    glAttachShader(shaderProg_, fs);
    glLinkProgram(shaderProg_);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint linked = 0;
    glGetProgramiv(shaderProg_, GL_LINK_STATUS, &linked);
    if (!linked) {
        glDeleteProgram(shaderProg_);
        shaderProg_ = 0;
        return false;
    }
    uCamCenterLoc_ = glGetUniformLocation(shaderProg_, "uCamCenter");
    uHalfSpanLoc_ = glGetUniformLocation(shaderProg_, "uHalfSpan");
    return true;
}

void WorkshopRenderer::panCameraPx(double dxPx, double dyPx) {
    const double metersPerPx = metersPerHeight_ / static_cast<double>(std::max(1, heightPx_));
    camCenterM_.x -= dxPx * metersPerPx;
    camCenterM_.y += dyPx * metersPerPx;
}

void WorkshopRenderer::zoomCamera(double factor) {
    metersPerHeight_ = std::clamp(metersPerHeight_ / std::max(0.1, factor), 4.0, 38.0);
}

void WorkshopRenderer::resetCamera() {
    camCenterM_ = {-2.0, 2.6};
    metersPerHeight_ = 11.5;
}

Vec2 WorkshopRenderer::screenToWorld(double screenXPx, double screenYPx) const noexcept {
    const double aspect = static_cast<double>(widthPx_) / static_cast<double>(std::max(1, heightPx_));
    const double halfH = 0.5 * metersPerHeight_;
    const double halfW = halfH * aspect;
    const double ndcX = (2.0 * screenXPx / static_cast<double>(std::max(1, widthPx_))) - 1.0;
    const double ndcY = 1.0 - (2.0 * screenYPx / static_cast<double>(std::max(1, heightPx_)));
    return {camCenterM_.x + ndcX * halfW, camCenterM_.y + ndcY * halfH};
}

Vec2 WorkshopRenderer::worldToScreen(Vec2 worldM) const noexcept {
    const double aspect = static_cast<double>(widthPx_) / static_cast<double>(std::max(1, heightPx_));
    const double halfH = 0.5 * metersPerHeight_;
    const double halfW = halfH * aspect;
    const double ndcX = (worldM.x - camCenterM_.x) / halfW;
    const double ndcY = (worldM.y - camCenterM_.y) / halfH;
    return {
        0.5 * (ndcX + 1.0) * static_cast<double>(widthPx_),
        0.5 * (1.0 - ndcY) * static_cast<double>(heightPx_)
    };
}

void WorkshopRenderer::pushLine(Vec2 a, Vec2 b, float r, float g, float bCol, float alpha) {
    lineBatch_.push_back({static_cast<float>(a.x), static_cast<float>(a.y), r, g, bCol, alpha});
    lineBatch_.push_back({static_cast<float>(b.x), static_cast<float>(b.y), r, g, bCol, alpha});
}

void WorkshopRenderer::pushThickLine(Vec2 a, Vec2 b, double thicknessM, float r, float g, float bCol, float alpha) {
    const Vec2 d = b - a;
    const double len = d.length();
    if (len < 1e-5) return;
    const Vec2 mid = (a + b) * 0.5;
    const double ang = std::atan2(d.y, d.x);
    pushQuad(mid, len, thicknessM, ang, r, g, bCol, alpha);
}

void WorkshopRenderer::pushQuad(Vec2 center, double widthM, double heightM, double angleRad,
                                float r, float g, float bCol, float alpha) {
    const double c = std::cos(angleRad);
    const double s = std::sin(angleRad);
    const Vec2 ux{c * 0.5 * widthM, s * 0.5 * widthM};
    const Vec2 uy{-s * 0.5 * heightM, c * 0.5 * heightM};

    const Vec2 p0 = center - ux - uy;
    const Vec2 p1 = center + ux - uy;
    const Vec2 p2 = center + ux + uy;
    const Vec2 p3 = center - ux + uy;

    const ColorVertex v0{static_cast<float>(p0.x), static_cast<float>(p0.y), r, g, bCol, alpha};
    const ColorVertex v1{static_cast<float>(p1.x), static_cast<float>(p1.y), r, g, bCol, alpha};
    const ColorVertex v2{static_cast<float>(p2.x), static_cast<float>(p2.y), r, g, bCol, alpha};
    const ColorVertex v3{static_cast<float>(p3.x), static_cast<float>(p3.y), r, g, bCol, alpha};

    triBatch_.push_back(v0);
    triBatch_.push_back(v1);
    triBatch_.push_back(v2);
    triBatch_.push_back(v0);
    triBatch_.push_back(v2);
    triBatch_.push_back(v3);
}

void WorkshopRenderer::pushCircle(Vec2 center, double radiusM, double angleRad,
                                  float r, float g, float bCol, float alpha, int segments) {
    const ColorVertex vc{static_cast<float>(center.x), static_cast<float>(center.y), r, g, bCol, alpha};
    for (int i = 0; i < segments; ++i) {
        const double a0 = angleRad + (static_cast<double>(i) / segments) * kTwoPi;
        const double a1 = angleRad + (static_cast<double>(i + 1) / segments) * kTwoPi;
        const Vec2 p0 = center + Vec2{std::cos(a0), std::sin(a0)} * radiusM;
        const Vec2 p1 = center + Vec2{std::cos(a1), std::sin(a1)} * radiusM;
        triBatch_.push_back(vc);
        triBatch_.push_back({static_cast<float>(p0.x), static_cast<float>(p0.y), r, g, bCol, alpha});
        triBatch_.push_back({static_cast<float>(p1.x), static_cast<float>(p1.y), r, g, bCol, alpha});
    }
}

void WorkshopRenderer::pushRing(Vec2 center, double radiusM, double thicknessM,
                                float r, float g, float bCol, float alpha, int segments) {
    const double rIn = std::max(0.0, radiusM - 0.5 * thicknessM);
    const double rOut = radiusM + 0.5 * thicknessM;
    for (int i = 0; i < segments; ++i) {
        const double a0 = (static_cast<double>(i) / segments) * kTwoPi;
        const double a1 = (static_cast<double>(i + 1) / segments) * kTwoPi;
        const Vec2 d0{std::cos(a0), std::sin(a0)};
        const Vec2 d1{std::cos(a1), std::sin(a1)};
        const Vec2 p0 = center + d0 * rIn;
        const Vec2 p1 = center + d0 * rOut;
        const Vec2 p2 = center + d1 * rOut;
        const Vec2 p3 = center + d1 * rIn;

        const ColorVertex v0{static_cast<float>(p0.x), static_cast<float>(p0.y), r, g, bCol, alpha};
        const ColorVertex v1{static_cast<float>(p1.x), static_cast<float>(p1.y), r, g, bCol, alpha};
        const ColorVertex v2{static_cast<float>(p2.x), static_cast<float>(p2.y), r, g, bCol, alpha};
        const ColorVertex v3{static_cast<float>(p3.x), static_cast<float>(p3.y), r, g, bCol, alpha};

        triBatch_.push_back(v0);
        triBatch_.push_back(v1);
        triBatch_.push_back(v2);
        triBatch_.push_back(v0);
        triBatch_.push_back(v2);
        triBatch_.push_back(v3);
    }
}

void WorkshopRenderer::flushTriangles() {
    if (triBatch_.empty()) return;
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(triBatch_.size() * sizeof(ColorVertex)),
                 triBatch_.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(triBatch_.size()));
    triBatch_.clear();
}

void WorkshopRenderer::flushLines() {
    if (lineBatch_.empty()) return;
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(lineBatch_.size() * sizeof(ColorVertex)),
                 lineBatch_.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(lineBatch_.size()));
    lineBatch_.clear();
}

void WorkshopRenderer::renderFrame(const SandboxWorld& world) {
    if (display_ == EGL_NO_DISPLAY || surface_ == EGL_NO_SURFACE || shaderProg_ == 0) return;

    // 60% Primary background: Deep Anodized Workshop Slate (#11161E)
    glClearColor(0.067f, 0.086f, 0.118f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    const double aspect = static_cast<double>(widthPx_) / static_cast<double>(std::max(1, heightPx_));
    const double halfH = 0.5 * metersPerHeight_;
    const double halfW = halfH * aspect;

    glUseProgram(shaderProg_);
    glUniform2f(uCamCenterLoc_, static_cast<float>(camCenterM_.x), static_cast<float>(camCenterM_.y));
    glUniform2f(uHalfSpanLoc_, static_cast<float>(halfW), static_cast<float>(halfH));

    triBatch_.clear();
    lineBatch_.clear();

    // 1. Engraved Drafting Gridlines (0.25m sub-grid + 1.0m major grid)
    const double xMin = std::floor(camCenterM_.x - halfW - 1.0);
    const double xMax = std::ceil(camCenterM_.x + halfW + 1.0);
    const double yMin = std::floor(camCenterM_.y - halfH - 1.0);
    const double yMax = std::ceil(camCenterM_.y + halfH + 1.0);

    if (metersPerHeight_ < 16.0) {
        for (double x = xMin; x <= xMax; x += 0.25) {
            pushLine({x, yMin}, {x, yMax}, 0.095f, 0.125f, 0.165f, 0.65f);
        }
        for (double y = yMin; y <= yMax; y += 0.25) {
            pushLine({xMin, y}, {xMax, y}, 0.095f, 0.125f, 0.165f, 0.65f);
        }
    }
    for (double x = xMin; x <= xMax; x += 1.0) {
        const bool isZero = std::abs(x) < 1e-4;
        pushLine({x, yMin}, {x, yMax},
                 isZero ? 0.18f : 0.12f,
                 isZero ? 0.24f : 0.16f,
                 isZero ? 0.31f : 0.21f, 0.90f);
    }
    for (double y = yMin; y <= yMax; y += 1.0) {
        const bool isZero = std::abs(y) < 1e-4;
        pushLine({xMin, y}, {xMax, y},
                 isZero ? 0.18f : 0.12f,
                 isZero ? 0.24f : 0.16f,
                 isZero ? 0.31f : 0.21f, 0.90f);
    }
    flushLines();

    // 2. Render Rigid Bodies (Machined Materials, Actuators, Wheel Spokes, Sensor Beams)
    const double alpha = world.interpolationAlpha;
    for (const auto& b : world.bodies) {
        if (b.destroyed) continue;
        const Vec2 renderPos = b.prevPos + (b.pos - b.prevPos) * alpha;
        const double renderAng = b.prevAngleRad + normalizeAngle(b.angleRad - b.prevAngleRad) * alpha;
        const auto& mat = getMaterial(b.material);

        if (b.shape == ShapeType::Circle) {
            // Outer tire / boulder fill
            pushCircle(renderPos, b.radiusM, renderAng, mat.colorR, mat.colorG, mat.colorB, 1.0f, 28);
            // Machined alloy hub & rotation spokes
            pushCircle(renderPos, b.radiusM * 0.56, renderAng, 0.38f, 0.44f, 0.52f, 1.0f, 20);
            for (int sp = 0; sp < 4; ++sp) {
                const double spAng = renderAng + sp * (0.5 * kPi);
                const Vec2 tip = renderPos + Vec2{std::cos(spAng), std::sin(spAng)} * (b.radiusM * 0.88);
                pushThickLine(renderPos, tip, 0.045, 0.72f, 0.78f, 0.86f, 0.95f);
            }
            if (b.id == world.selectedBodyId) {
                pushRing(renderPos, b.radiusM + 0.06, 0.045, 0.96f, 0.62f, 0.04f, 0.95f, 28);
            }
        } else {
            // Box border bevel + inner machined face
            pushQuad(renderPos, b.widthM, b.heightM, renderAng,
                     mat.colorR * 0.72f, mat.colorG * 0.72f, mat.colorB * 0.72f, 1.0f);
            pushQuad(renderPos, std::max(0.04, b.widthM - 0.06), std::max(0.04, b.heightM - 0.06), renderAng,
                     mat.colorR, mat.colorG, mat.colorB, 1.0f);

            // Actuator visual details
            if (b.actuator == ActuatorType::RocketThruster) {
                const Vec2 forward{std::cos(renderAng), std::sin(renderAng)};
                const Vec2 nozzlePos = renderPos - forward * (0.5 * b.widthM + 0.08);
                pushQuad(nozzlePos, 0.18, b.heightM * 0.72, renderAng, 0.25f, 0.29f, 0.35f, 1.0f);
                if (b.actuatorActive) {
                    const Vec2 flameCenter = renderPos - forward * (0.5 * b.widthM + 0.58);
                    pushQuad(flameCenter, 0.95, b.heightM * 0.82, renderAng, 0.98f, 0.52f, 0.08f, 0.88f);
                    pushQuad(renderPos - forward * (0.5 * b.widthM + 0.36), 0.52, b.heightM * 0.45, renderAng,
                             1.00f, 0.92f, 0.55f, 0.95f);
                }
            } else if (b.actuator == ActuatorType::Electromagnet && b.actuatorActive) {
                pushRing(renderPos, 0.95, 0.035, 0.22f, 0.74f, 0.97f, 0.70f, 24);
                pushRing(renderPos, 1.45, 0.025, 0.22f, 0.74f, 0.97f, 0.42f, 24);
            } else if (b.actuator == ActuatorType::ProximitySensor) {
                const Vec2 beamDir{std::cos(renderAng), std::sin(renderAng)};
                const Vec2 beamStart = renderPos + beamDir * (0.5 * b.widthM);
                const Vec2 beamEnd = beamStart + beamDir * std::max(1.0, b.actuatorPower);
                pushThickLine(beamStart, beamEnd, 0.03,
                              b.sensorTriggered ? 0.96f : 0.13f,
                              b.sensorTriggered ? 0.25f : 0.83f,
                              b.sensorTriggered ? 0.25f : 0.93f,
                              0.65f);
            } else if (b.actuator == ActuatorType::ExplosiveCharge) {
                // Safety Amber hazard band across explosive canister
                pushQuad(renderPos, b.widthM * 0.85, 0.14, renderAng, 0.96f, 0.62f, 0.04f, 0.95f);
            }

            if (b.id == world.selectedBodyId) {
                pushQuad(renderPos, b.widthM + 0.08, b.heightM + 0.08, renderAng, 0.96f, 0.62f, 0.04f, 0.35f);
            }
        }

        // In Build/Freeze mode, render attachment sockets on non-arena parts
        if (!world.isPlaying && b.partId != "arena_slab") {
            for (const auto& sock : b.localSockets) {
                const Vec2 sWorld = renderPos + sock.rotated(renderAng);
                pushCircle(sWorld, 0.065, 0.0, 0.22f, 0.74f, 0.97f, 0.85f, 12);
            }
        }
    }

    // 3. Render Joints & Live Stress Heat Overlay
    for (const auto& j : world.joints) {
        if (j.broken) continue;
        const auto* a = world.findBody(j.bodyIdA);
        const auto* b = world.findBody(j.bodyIdB);
        if (!a || !b || a->destroyed || b->destroyed) continue;

        const Vec2 posA = (a->prevPos + (a->pos - a->prevPos) * alpha) + j.localAnchorA.rotated(a->angleRad);
        const Vec2 posB = (b->prevPos + (b->pos - b->prevPos) * alpha) + j.localAnchorB.rotated(b->angleRad);

        // Compute stress heat color: Cool Cyan/Steel -> Safety Amber -> Fracture Crimson (#EF4444)
        float rCol = 0.22f, gCol = 0.74f, bCol = 0.97f;
        if (showStressOverlay_) {
            const float s = static_cast<float>(std::clamp(j.stressRatio, 0.0, 1.0));
            if (s < 0.5f) {
                const float t = s * 2.0f;
                rCol = 0.22f + t * (0.96f - 0.22f);
                gCol = 0.74f + t * (0.62f - 0.74f);
                bCol = 0.97f + t * (0.04f - 0.97f);
            } else {
                const float t = (s - 0.5f) * 2.0f;
                rCol = 0.96f + t * (0.94f - 0.96f);
                gCol = 0.62f + t * (0.27f - 0.62f);
                bCol = 0.04f + t * (0.27f - 0.04f);
            }
        }

        if (j.type == JointType::HydraulicPiston) {
            const Vec2 mid = (posA + posB) * 0.5;
            pushThickLine(posA, mid, 0.14, 0.35f, 0.42f, 0.50f, 1.0f);
            pushThickLine(mid, posB, 0.08, 0.82f, 0.87f, 0.93f, 1.0f);
            pushCircle(posA, 0.08, 0.0, rCol, gCol, bCol, 1.0f, 12);
            pushCircle(posB, 0.08, 0.0, rCol, gCol, bCol, 1.0f, 12);
        } else if (j.type == JointType::SuspensionSpring || j.type == JointType::DistanceRope) {
            pushThickLine(posA, posB, 0.06, rCol, gCol, bCol, 0.92f);
            pushCircle(posA, 0.07, 0.0, rCol, gCol, bCol, 1.0f, 10);
            pushCircle(posB, 0.07, 0.0, rCol, gCol, bCol, 1.0f, 10);
        } else if (j.type == JointType::MotorAxle) {
            pushCircle(posB, 0.14, 0.0, 0.96f, 0.62f, 0.04f, 1.0f, 16);
            pushCircle(posB, 0.07, 0.0, rCol, gCol, bCol, 1.0f, 12);
        } else if (j.type == JointType::Revolute) {
            pushCircle(posA, 0.11, 0.0, 0.85f, 0.90f, 0.96f, 1.0f, 14);
            pushCircle(posA, 0.055, 0.0, rCol, gCol, bCol, 1.0f, 10);
        } else {
            // Rigid Weld Bracket
            pushQuad(posA, 0.16, 0.16, a->angleRad, rCol, gCol, bCol, 0.95f);
        }
    }

    // 4. Magnetic Socket Snap Reticle (#38BDF8 Weld Cyan)
    if (world.activeSnapPreview.valid) {
        if (const auto* target = world.findBody(world.activeSnapPreview.targetBodyId)) {
            const Vec2 snapWorld = target->localToWorld(world.activeSnapPreview.targetLocalSocket);
            pushRing(snapWorld, 0.18, 0.045, 0.22f, 0.74f, 0.97f, 0.98f, 20);
            pushCircle(snapWorld, 0.07, 0.0, 0.96f, 0.62f, 0.04f, 1.0f, 12);
        }
    }

    // 5. Metallic Fracture Sparks & Blast Particles
    for (const auto& sp : world.sparks) {
        const float aCol = static_cast<float>(std::clamp(sp.ttlS * 2.0, 0.0, 1.0));
        pushQuad(sp.pos, 0.09, 0.09, 0.4, sp.r, sp.g, sp.b, aCol);
    }

    flushTriangles();
    eglSwapBuffers(display_, surface_);
}

}  // namespace forgebox
