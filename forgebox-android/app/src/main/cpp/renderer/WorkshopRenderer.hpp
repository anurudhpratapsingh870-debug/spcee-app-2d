#pragma once

#include "engine/PhysicsWorld.hpp"
#include "engine/Vec2.hpp"

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <vector>

namespace forgebox {

class WorkshopRenderer {
public:
    WorkshopRenderer() = default;
    ~WorkshopRenderer();

    WorkshopRenderer(const WorkshopRenderer&) = delete;
    WorkshopRenderer& operator=(const WorkshopRenderer&) = delete;

    bool initSurface(EGLNativeWindowType window, int widthPx, int heightPx);
    void resize(int widthPx, int heightPx);
    void destroySurface();

    void panCameraPx(double dxPx, double dyPx);
    void zoomCamera(double factor);
    void resetCamera();

    [[nodiscard]] Vec2 screenToWorld(double screenXPx, double screenYPx) const noexcept;
    [[nodiscard]] Vec2 worldToScreen(Vec2 worldM) const noexcept;

    void setShowStressOverlay(bool enabled) noexcept { showStressOverlay_ = enabled; }
    [[nodiscard]] bool showStressOverlay() const noexcept { return showStressOverlay_; }

    void renderFrame(const SandboxWorld& world);

private:
    struct ColorVertex {
        float x;
        float y;
        float r;
        float g;
        float b;
        float a;
    };

    bool compileShaders();
    void pushLine(Vec2 a, Vec2 b, float r, float g, float bCol, float alpha = 1.0f);
    void pushThickLine(Vec2 a, Vec2 b, double thicknessM, float r, float g, float bCol, float alpha = 1.0f);
    void pushQuad(Vec2 center, double widthM, double heightM, double angleRad,
                  float r, float g, float bCol, float alpha = 1.0f);
    void pushCircle(Vec2 center, double radiusM, double angleRad,
                    float r, float g, float bCol, float alpha = 1.0f, int segments = 24);
    void pushRing(Vec2 center, double radiusM, double thicknessM,
                  float r, float g, float bCol, float alpha = 1.0f, int segments = 24);
    void flushTriangles();
    void flushLines();

    EGLDisplay display_{EGL_NO_DISPLAY};
    EGLContext context_{EGL_NO_CONTEXT};
    EGLSurface surface_{EGL_NO_SURFACE};

    int widthPx_{1920};
    int heightPx_{1080};

    // Camera state in meters
    Vec2 camCenterM_{-2.0, 2.6};
    double metersPerHeight_{11.5};
    bool showStressOverlay_{true};

    GLuint shaderProg_{0};
    GLint uCamCenterLoc_{-1};
    GLint uHalfSpanLoc_{-1};
    GLuint vao_{0};
    GLuint vbo_{0};

    std::vector<ColorVertex> triBatch_;
    std::vector<ColorVertex> lineBatch_;
};

}  // namespace forgebox
