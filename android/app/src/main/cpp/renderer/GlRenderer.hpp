#pragma once

#include "../engine/PhysicsEngine.hpp"

#include <android/native_window.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include <array>
#include <cstdint>
#include <vector>

namespace orbital {

enum class TextureSlot : int {
    Terra = 0,
    Luna = 1,
    Ares = 2,
    Jove = 3,
    StationAlpha = 4,
    SpacecraftAtlas = 5,
    Count = 6
};

struct Vertex2D {
    float x, y;
    float r, g, b, a;
};

struct TexturedVertex2D {
    float x, y;
    float u, v;
};

struct PendingTexture {
    bool dirty{false};
    int width{0};
    int height{0};
    std::vector<std::uint8_t> rgba;
};

class GlRenderer {
public:
    GlRenderer() = default;
    ~GlRenderer();

    GlRenderer(const GlRenderer&) = delete;
    GlRenderer& operator=(const GlRenderer&) = delete;

    bool attachWindow(ANativeWindow* window);
    void detachWindow();
    void resize(int width, int height);
    void setCameraZoom(double metersPerPixel) noexcept;
    void setQualityLevel(int level) noexcept;
    void uploadTextureRGBA(int slot, int width, int height, const std::uint8_t* rgba, std::size_t byteLen);

    void renderFrame(const PhysicsWorld& world);

private:
    bool initEgl();
    void destroyEgl();
    bool initShaders();
    void flushPendingTextures();

    void flushVertices(GLenum mode);
    void addTriangle(Vec2 a, Vec2 b, Vec2 c, float r, float g, float bl, float al);
    void addQuad(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, float r, float g, float bl, float al);
    void addLine(Vec2 a, Vec2 b, float widthPx, float r, float g, float bl, float al);
    void addDisc(Vec2 center, double radiusM, int segments, float r, float g, float bl, float al);
    void addRing(Vec2 center, double innerR, double outerR, int segments, float r, float g, float bl, float al);

    Vec2 worldToNdc(const Vec2& worldPos) const noexcept;
    void drawTexturedPlanet(const CelestialBody& body, const BodyEphemeris& ephem, const Vec2& sunPos, int texSlot);
    void drawSpaceStation(const SpaceStationState& station, const Vec2& sunPos);
    void drawSpacecraft(const PhysicsWorld& world, const Vec2& craftPos, double craftAng, const Vec2& sunPos);
    void drawExhaustPlumeShader(const Vec2& nozzlePos, double craftAng, double throttle, double atmoRatio, int engineKind, double timeS);
    void drawReentryPlasmaShader(const Vec2& craftPos, double airVelAng, double heatIntensity, double timeS);

    ANativeWindow* window_{nullptr};
    EGLDisplay display_{EGL_NO_DISPLAY};
    EGLSurface surface_{EGL_NO_SURFACE};
    EGLContext context_{EGL_NO_CONTEXT};
    int width_{1080};
    int height_{1920};

    GLuint vectorProgram_{0};
    GLuint planetProgram_{0};
    GLuint spriteProgram_{0};
    GLuint fxProgram_{0};

    GLuint vaoVector_{0}, vboVector_{0};
    GLuint vaoQuad_{0}, vboQuad_{0};
    std::size_t vboCapacityBytes_{0};

    std::array<GLuint, static_cast<std::size_t>(TextureSlot::Count)> textures_{};
    std::array<bool, static_cast<std::size_t>(TextureSlot::Count)> textureReady_{};
    std::array<PendingTexture, static_cast<std::size_t>(TextureSlot::Count)> pendingTextures_{};

    std::vector<Vertex2D> batch_;
    Vec2 camCenter_{};
    double metersPerPixel_{2.2};
    int qualityLevel_{2};
};

}  // namespace orbital
