#include "GlRenderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace orbital {

namespace {

constexpr const char* kVectorVertSrc = R"(#version 300 es
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aColor;
out vec4 vColor;
void main() {
    gl_Position = vec4(aPos, 0.0, 1.0);
    vColor = aColor;
}
)";

constexpr const char* kVectorFragSrc = R"(#version 300 es
precision mediump float;
in vec4 vColor;
out vec4 outColor;
void main() {
    outColor = vColor;
}
)";

constexpr const char* kQuadVertSrc = R"(#version 300 es
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
out vec2 vUv;
void main() {
    gl_Position = vec4(aPos, 0.0, 1.0);
    vUv = aUv;
}
)";

// Photorealistic Planet Shader:
// - Samples satellite planetary texture rotated to live body ephemeris
// - Real-time solar illumination & curved day/night terminator from Helios
// - Razor-sharp sapphire Rayleigh atmospheric limb scattering + sunset amber terminator
// - Subtle golden night-side city lights on Terra
constexpr const char* kPlanetFragSrc = R"(#version 300 es
precision highp float;
in vec2 vUv;
uniform sampler2D uTex;
uniform int uHasTex;
uniform vec2 uSunDir;
uniform float uRotRad;
uniform vec3 uBaseColor;
uniform vec3 uAtmoColor;
uniform float uHasAtmo;
uniform float uIsTerra;
uniform float uDiscRadiusFrac;
out vec4 outColor;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    vec2 p = (vUv * 2.0 - 1.0) / uDiscRadiusFrac;
    float r2 = dot(p, p);
    float r = sqrt(r2);

    // Outer Rayleigh atmospheric limb glow beyond planetary radius
    if (r > 1.0) {
        if (uHasAtmo < 0.5) discard;
        float h = (r - 1.0) / max(0.01, (1.0 / uDiscRadiusFrac) - 1.0);
        if (h >= 1.0) discard;
        vec2 n2 = p / max(r, 1e-4);
        float sunDot = dot(n2, uSunDir);
        float dayLit = smoothstep(-0.32, 0.35, sunDot);
        float limb = exp(-h * 5.8) * (1.0 - h);
        float sunsetBand = exp(-pow((sunDot + 0.06) / 0.24, 2.0));
        vec3 scatterCol = mix(uAtmoColor * 1.25, vec3(1.0, 0.48, 0.18), sunsetBand * 0.45 * uIsTerra);
        float alpha = limb * (0.08 + 0.92 * dayLit);
        outColor = vec4(scatterCol * alpha * 1.35, clamp(alpha, 0.0, 0.95));
        return;
    }

    // Spherical normal for physically plausible day/night shading
    float z = sqrt(max(0.0, 1.0 - r2));
    vec3 N = vec3(p.x, p.y, z);
    vec3 L = normalize(vec3(uSunDir.x, uSunDir.y, 0.28));
    float ndl = dot(N, L);

    // Rotate texture coordinates smoothly by planetary rotation
    float c = cos(-uRotRad), s = sin(-uRotRad);
    vec2 pr = vec2(p.x * c - p.y * s, p.x * s + p.y * c);
    // Generated planet globes occupy ~88% of texture frame
    vec2 texUv = pr * 0.435 + vec2(0.5);

    vec3 albedo = uBaseColor;
    if (uHasTex > 0) {
        albedo = texture(uTex, clamp(texUv, 0.01, 0.99)).rgb;
    } else {
        float band = 0.85 + 0.15 * sin(pr.y * 12.0);
        albedo = uBaseColor * band;
    }

    // Crisp NASA-grade solar illumination + smooth terminator
    float diffuse = smoothstep(-0.14, 0.18, ndl) * (0.32 + 0.78 * max(0.0, ndl));
    float ambient = 0.032;
    vec3 color = albedo * (ambient + diffuse);

    // Atmospheric Fresnel horizon scattering over the planet disc
    if (uHasAtmo > 0.5) {
        float fresnel = pow(1.0 - z, 3.2);
        float daySide = smoothstep(-0.22, 0.28, ndl);
        float sunset = exp(-pow((ndl + 0.04) / 0.22, 2.0));
        vec3 rimCol = mix(uAtmoColor * 1.2, vec3(1.0, 0.46, 0.18), sunset * 0.5 * uIsTerra);
        color += rimCol * fresnel * (0.10 + 0.82 * daySide);
    }

    // Subtle night-side city lights on Terra's landmasses
    if (uIsTerra > 0.5 && ndl < 0.02) {
        float nightMask = smoothstep(0.04, -0.25, ndl);
        float landHint = smoothstep(0.06, 0.22, albedo.g - albedo.b * 0.55);
        vec2 grid = floor(pr * 72.0);
        float city = step(0.91, hash21(grid)) * hash21(grid + 7.13);
        color += vec3(1.0, 0.78, 0.42) * city * landHint * nightMask * 0.65;
    }

    // Anti-aliased limb edge
    float edgeAlpha = smoothstep(1.0, 0.992, r);
    outColor = vec4(color, edgeAlpha);
}
)";

// Photorealistic Spacecraft & Station Sprite Shader:
// - Clean black-key alpha feathering over pitch-black studio captures
// - Real-time solar directional metallic lighting & specular rim from Helios
// - Dynamic warm engine-plume bounce light on lower hull when firing
constexpr const char* kSpriteFragSrc = R"(#version 300 es
precision highp float;
in vec2 vUv;
uniform sampler2D uTex;
uniform vec2 uSunLocalDir;
uniform float uPlumeGlow;
uniform float uHeatGlow;
out vec4 outColor;

void main() {
    vec3 tex = texture(uTex, vUv).rgb;
    float lum = max(tex.r, max(tex.g, tex.b));
    // Seamless studio black-key removal with crisp hardware edges
    float alpha = smoothstep(0.022, 0.088, lum);
    if (alpha < 0.01) discard;

    // Pseudo-cylindrical surface normal across vehicle width (u) for metallic shading
    float nx = clamp((vUv.x - 0.5) * 2.2, -1.0, 1.0);
    float nz = sqrt(max(0.05, 1.0 - nx * nx));
    vec3 N = normalize(vec3(nx, 0.0, nz));
    vec3 L = normalize(vec3(uSunLocalDir.x, uSunLocalDir.y, 0.55));
    float ndl = max(0.0, dot(N, L));
    float spec = pow(max(0.0, dot(reflect(-L, N), vec3(0.0, 0.0, 1.0))), 18.0);

    vec3 lit = tex * (0.42 + 0.72 * ndl) + vec3(0.95, 0.98, 1.0) * spec * 0.24 * lum;

    // Dynamic engine plume bounce light illuminating lower aft skirt & nozzle
    if (uPlumeGlow > 0.01) {
        float aftMask = smoothstep(0.55, 0.96, vUv.y);
        lit += vec3(0.55, 0.78, 1.0) * aftMask * uPlumeGlow * 0.55;
    }
    // Incandescent thermal glow during atmospheric re-entry
    if (uHeatGlow > 0.01) {
        float shieldMask = smoothstep(0.45, 0.92, vUv.y);
        lit += vec3(1.0, 0.42, 0.12) * shieldMask * uHeatGlow * 0.75;
    }

    outColor = vec4(lit, alpha);
}
)";

// Physics-Driven Rocket Exhaust & Re-entry Bow-Shock Plasma Shader
// uMode == 0: Altitude-pressure-aware Rocket Exhaust (Mach shock diamonds at SL -> luminous vacuum expansion bell)
// uMode == 1: Sutton-Graves Re-entry Bow-Shock Plasma sheath
constexpr const char* kFxFragSrc = R"(#version 300 es
precision highp float;
in vec2 vUv;
uniform int uMode;
uniform float uIntensity;
uniform float uAtmoRatio;
uniform float uTimeS;
uniform int uEngineKind;
out vec4 outColor;

void main() {
    if (uMode == 0) {
        // vUv.x in [0,1] across plume width; vUv.y = 0 at nozzle exit -> 1 at plume tail
        float y = vUv.y;
        float x = (vUv.x - 0.5) * 2.0;

        // Vacuum expands plume wider; sea level compresses into sharp Mach shock diamonds
        float spread = mix(0.22 + y * 0.76, 0.16 + y * 0.28, uAtmoRatio);
        float radial = abs(x) / max(0.05, spread);
        float coreMask = exp(-radial * radial * 2.8) * exp(-y * mix(2.2, 2.8, uAtmoRatio));
        float outerMask = exp(-radial * radial * 0.95) * exp(-y * 1.45) * (1.0 - y);

        // Mach shock diamond standing wave modulation (strong at sea level, soft in vacuum)
        float diamonds = 1.0 + uAtmoRatio * 0.48 * pow(max(0.0, cos(y * 26.0 - uTimeS * 14.0)), 3.0) * exp(-y * 2.2);
        float flicker = 0.92 + 0.08 * sin(uTimeS * 65.0 + y * 18.0);

        vec3 coreCol = vec3(0.96, 0.98, 1.0);
        vec3 sheathCol = mix(vec3(0.32, 0.64, 1.0), vec3(1.0, 0.68, 0.24), uAtmoRatio * 0.82);
        if (uEngineKind == 2) {  // SRB: brilliant white-amber
            coreCol = vec3(1.0, 0.96, 0.84);
            sheathCol = vec3(1.0, 0.52, 0.14);
        } else if (uEngineKind == 3) {  // Hall-X Ion: crisp cyan-violet xenon beam
            coreCol = vec3(0.75, 0.97, 1.0);
            sheathCol = vec3(0.18, 0.62, 1.0);
        }

        vec3 col = (coreCol * coreMask * diamonds + sheathCol * outerMask * 0.95) * flicker * uIntensity;
        float alpha = clamp((coreMask * 1.15 + outerMask * 0.72) * uIntensity, 0.0, 1.0);
        if (alpha < 0.008) discard;
        outColor = vec4(col, alpha);
    } else {
        // Re-entry bow-shock plasma arc (vUv.y = 0 leading edge -> 1 trailing wake)
        float x = (vUv.x - 0.5) * 2.0;
        float y = vUv.y;
        float curveY = y - 0.34 * x * x;
        float shockBand = exp(-pow(curveY / 0.14, 2.0)) * exp(-x * x * 1.15);
        float wake = smoothstep(0.0, 0.18, curveY) * exp(-curveY * 3.1) * exp(-x * x * 0.75);
        float shimmer = 0.86 + 0.14 * sin(uTimeS * 48.0 + x * 12.0 - y * 24.0);
        vec3 col = (vec3(1.0, 0.94, 0.76) * shockBand * 1.4 + vec3(1.0, 0.38, 0.08) * wake) * shimmer * uIntensity;
        float alpha = clamp((shockBand * 1.1 + wake * 0.65) * uIntensity, 0.0, 0.96);
        if (alpha < 0.01) discard;
        outColor = vec4(col, alpha);
    }
}
)";

GLuint compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint linkProgram(const char* vSrc, const char* fSrc) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fSrc);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return 0;
    }
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

}  // namespace

GlRenderer::~GlRenderer() { detachWindow(); }

bool GlRenderer::attachWindow(ANativeWindow* window) {
    detachWindow();
    window_ = window;
    if (!window_) return false;
    width_ = std::max(1, ANativeWindow_getWidth(window_));
    height_ = std::max(1, ANativeWindow_getHeight(window_));
    if (!initEgl()) {
        detachWindow();
        return false;
    }
    if (!initShaders()) {
        detachWindow();
        return false;
    }
    // Re-mark any previously uploaded CPU textures dirty so they upload into the fresh GL context
    for (auto& pt : pendingTextures_) {
        if (!pt.rgba.empty()) pt.dirty = true;
    }
    flushPendingTextures();
    return true;
}

void GlRenderer::detachWindow() {
    destroyEgl();
    if (window_) {
        ANativeWindow_release(window_);
        window_ = nullptr;
    }
}

void GlRenderer::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    if (display_ != EGL_NO_DISPLAY && context_ != EGL_NO_CONTEXT) {
        eglMakeCurrent(display_, surface_, surface_, context_);
        glViewport(0, 0, width_, height_);
    }
}

void GlRenderer::setCameraZoom(double metersPerPixel) noexcept {
    metersPerPixel_ = std::clamp(metersPerPixel, 0.08, 25'000.0);
}

void GlRenderer::setQualityLevel(int level) noexcept {
    qualityLevel_ = std::clamp(level, 0, 2);
}

void GlRenderer::uploadTextureRGBA(int slot, int width, int height, const std::uint8_t* rgba, std::size_t byteLen) {
    if (slot < 0 || slot >= static_cast<int>(TextureSlot::Count) || !rgba || width <= 0 || height <= 0) return;
    const std::size_t expected = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u;
    if (byteLen < expected) return;
    auto& pt = pendingTextures_[static_cast<std::size_t>(slot)];
    pt.width = width;
    pt.height = height;
    pt.rgba.assign(rgba, rgba + expected);
    pt.dirty = true;
}

bool GlRenderer::initEgl() {
    display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display_ == EGL_NO_DISPLAY) return false;
    if (!eglInitialize(display_, nullptr, nullptr)) return false;

    const EGLint attribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig cfg{};
    EGLint numCfg = 0;
    if (!eglChooseConfig(display_, attribs, &cfg, 1, &numCfg) || numCfg < 1) return false;

    surface_ = eglCreateWindowSurface(display_, cfg, window_, nullptr);
    if (surface_ == EGL_NO_SURFACE) return false;

    const EGLint ctxAttribs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context_ = eglCreateContext(display_, cfg, EGL_NO_CONTEXT, ctxAttribs);
    if (context_ == EGL_NO_CONTEXT) return false;

    if (!eglMakeCurrent(display_, surface_, surface_, context_)) return false;
    eglSwapInterval(display_, 1);
    glViewport(0, 0, width_, height_);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    return true;
}

void GlRenderer::destroyEgl() {
    if (display_ != EGL_NO_DISPLAY && context_ != EGL_NO_CONTEXT) {
        eglMakeCurrent(display_, surface_, surface_, context_);
        for (auto& t : textures_) {
            if (t) { glDeleteTextures(1, &t); t = 0; }
        }
        textureReady_.fill(false);
        if (vboVector_) { glDeleteBuffers(1, &vboVector_); vboVector_ = 0; }
        if (vaoVector_) { glDeleteVertexArrays(1, &vaoVector_); vaoVector_ = 0; }
        if (vboQuad_) { glDeleteBuffers(1, &vboQuad_); vboQuad_ = 0; }
        if (vaoQuad_) { glDeleteVertexArrays(1, &vaoQuad_); vaoQuad_ = 0; }
        if (vectorProgram_) { glDeleteProgram(vectorProgram_); vectorProgram_ = 0; }
        if (planetProgram_) { glDeleteProgram(planetProgram_); planetProgram_ = 0; }
        if (spriteProgram_) { glDeleteProgram(spriteProgram_); spriteProgram_ = 0; }
        if (fxProgram_) { glDeleteProgram(fxProgram_); fxProgram_ = 0; }
        vboCapacityBytes_ = 0;
    }
    if (display_ != EGL_NO_DISPLAY) {
        eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (context_ != EGL_NO_CONTEXT) { eglDestroyContext(display_, context_); context_ = EGL_NO_CONTEXT; }
        if (surface_ != EGL_NO_SURFACE) { eglDestroySurface(display_, surface_); surface_ = EGL_NO_SURFACE; }
        eglTerminate(display_);
        display_ = EGL_NO_DISPLAY;
    }
}

bool GlRenderer::initShaders() {
    vectorProgram_ = linkProgram(kVectorVertSrc, kVectorFragSrc);
    planetProgram_ = linkProgram(kQuadVertSrc, kPlanetFragSrc);
    spriteProgram_ = linkProgram(kQuadVertSrc, kSpriteFragSrc);
    fxProgram_ = linkProgram(kQuadVertSrc, kFxFragSrc);
    if (!vectorProgram_ || !planetProgram_ || !spriteProgram_ || !fxProgram_) return false;

    glGenVertexArrays(1, &vaoVector_);
    glGenBuffers(1, &vboVector_);
    glBindVertexArray(vaoVector_);
    glBindBuffer(GL_ARRAY_BUFFER, vboVector_);
    vboCapacityBytes_ = 65536 * sizeof(Vertex2D);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vboCapacityBytes_), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2D), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex2D), reinterpret_cast<void*>(2 * sizeof(float)));

    glGenVertexArrays(1, &vaoQuad_);
    glGenBuffers(1, &vboQuad_);
    glBindVertexArray(vaoQuad_);
    glBindBuffer(GL_ARRAY_BUFFER, vboQuad_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(6 * sizeof(TexturedVertex2D)), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(TexturedVertex2D), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(TexturedVertex2D), reinterpret_cast<void*>(2 * sizeof(float)));
    glBindVertexArray(0);
    return true;
}

void GlRenderer::flushPendingTextures() {
    for (std::size_t i = 0; i < pendingTextures_.size(); ++i) {
        auto& pt = pendingTextures_[i];
        if (!pt.dirty || pt.rgba.empty()) continue;
        if (!textures_[i]) glGenTextures(1, &textures_[i]);
        glBindTexture(GL_TEXTURE_2D, textures_[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, pt.width, pt.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pt.rgba.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        textureReady_[i] = true;
        pt.dirty = false;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

Vec2 GlRenderer::worldToNdc(const Vec2& worldPos) const noexcept {
    const double halfW = (width_ * 0.5) * metersPerPixel_;
    const double halfH = (height_ * 0.5) * metersPerPixel_;
    return {(worldPos.x - camCenter_.x) / halfW, (worldPos.y - camCenter_.y) / halfH};
}

void GlRenderer::flushVertices(GLenum mode) {
    if (batch_.empty()) return;
    glUseProgram(vectorProgram_);
    glBindVertexArray(vaoVector_);
    glBindBuffer(GL_ARRAY_BUFFER, vboVector_);
    const std::size_t bytes = batch_.size() * sizeof(Vertex2D);
    if (bytes > vboCapacityBytes_) {
        vboCapacityBytes_ = bytes * 2u;
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vboCapacityBytes_), nullptr, GL_DYNAMIC_DRAW);
    }
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(bytes), batch_.data());
    glDrawArrays(mode, 0, static_cast<GLsizei>(batch_.size()));
    batch_.clear();
}

void GlRenderer::addTriangle(Vec2 a, Vec2 b, Vec2 c, float r, float g, float bl, float al) {
    const Vec2 na = worldToNdc(a), nb = worldToNdc(b), nc = worldToNdc(c);
    batch_.push_back({static_cast<float>(na.x), static_cast<float>(na.y), r, g, bl, al});
    batch_.push_back({static_cast<float>(nb.x), static_cast<float>(nb.y), r, g, bl, al});
    batch_.push_back({static_cast<float>(nc.x), static_cast<float>(nc.y), r, g, bl, al});
}

void GlRenderer::addQuad(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, float r, float g, float bl, float al) {
    addTriangle(p0, p1, p2, r, g, bl, al);
    addTriangle(p0, p2, p3, r, g, bl, al);
}

void GlRenderer::addLine(Vec2 a, Vec2 b, float widthPx, float r, float g, float bl, float al) {
    const Vec2 d = b - a;
    const double len = d.length();
    if (len < 1e-6) return;
    const Vec2 perp = Vec2{-d.y / len, d.x / len} * (0.5 * widthPx * metersPerPixel_);
    addQuad(a - perp, b - perp, b + perp, a + perp, r, g, bl, al);
}

void GlRenderer::addDisc(Vec2 center, double radiusM, int segments, float r, float g, float bl, float al) {
    for (int i = 0; i < segments; ++i) {
        const double a0 = (static_cast<double>(i) / segments) * kTwoPi;
        const double a1 = (static_cast<double>(i + 1) / segments) * kTwoPi;
        addTriangle(center,
                    center + Vec2{std::cos(a0) * radiusM, std::sin(a0) * radiusM},
                    center + Vec2{std::cos(a1) * radiusM, std::sin(a1) * radiusM}, r, g, bl, al);
    }
}

void GlRenderer::addRing(Vec2 center, double innerR, double outerR, int segments, float r, float g, float bl, float al) {
    for (int i = 0; i < segments; ++i) {
        const double a0 = (static_cast<double>(i) / segments) * kTwoPi;
        const double a1 = (static_cast<double>(i + 1) / segments) * kTwoPi;
        const Vec2 c0{std::cos(a0), std::sin(a0)}, c1{std::cos(a1), std::sin(a1)};
        addQuad(center + c0 * innerR, center + c0 * outerR, center + c1 * outerR, center + c1 * innerR, r, g, bl, al);
    }
}

void GlRenderer::drawTexturedPlanet(const CelestialBody& body, const BodyEphemeris& ephem, const Vec2& sunPos, int texSlot) {
    const double padScale = body.atmosphere.present ? 1.18 : 1.03;
    const double quadR = body.radiusM * padScale;
    const double discFrac = 1.0 / padScale;

    const Vec2 p0 = worldToNdc(ephem.pos + Vec2{-quadR, -quadR});
    const Vec2 p1 = worldToNdc(ephem.pos + Vec2{quadR, -quadR});
    const Vec2 p2 = worldToNdc(ephem.pos + Vec2{quadR, quadR});
    const Vec2 p3 = worldToNdc(ephem.pos + Vec2{-quadR, quadR});

    // Quick frustum cull
    if (p1.x < -1.2 || p0.x > 1.2 || p2.y < -1.2 || p0.y > 1.2) return;

    const TexturedVertex2D verts[6] = {
        {static_cast<float>(p0.x), static_cast<float>(p0.y), 0.0f, 1.0f},
        {static_cast<float>(p1.x), static_cast<float>(p1.y), 1.0f, 1.0f},
        {static_cast<float>(p2.x), static_cast<float>(p2.y), 1.0f, 0.0f},
        {static_cast<float>(p0.x), static_cast<float>(p0.y), 0.0f, 1.0f},
        {static_cast<float>(p2.x), static_cast<float>(p2.y), 1.0f, 0.0f},
        {static_cast<float>(p3.x), static_cast<float>(p3.y), 0.0f, 0.0f}
    };

    const Vec2 sunDir = (body.id == BodyId::Helios) ? Vec2{0.0, 1.0} : (sunPos - ephem.pos).normalized();
    const bool hasTex = (texSlot >= 0 && texSlot < static_cast<int>(TextureSlot::Count) && textureReady_[static_cast<std::size_t>(texSlot)]);

    glUseProgram(planetProgram_);
    glBindVertexArray(vaoQuad_);
    glBindBuffer(GL_ARRAY_BUFFER, vboQuad_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, hasTex ? textures_[static_cast<std::size_t>(texSlot)] : 0);
    glUniform1i(glGetUniformLocation(planetProgram_, "uTex"), 0);
    glUniform1i(glGetUniformLocation(planetProgram_, "uHasTex"), hasTex ? 1 : 0);
    glUniform2f(glGetUniformLocation(planetProgram_, "uSunDir"), static_cast<float>(sunDir.x), static_cast<float>(sunDir.y));
    glUniform1f(glGetUniformLocation(planetProgram_, "uRotRad"), static_cast<float>(ephem.rotationRad));
    glUniform3f(glGetUniformLocation(planetProgram_, "uBaseColor"), body.colorR, body.colorG, body.colorB);
    glUniform3f(glGetUniformLocation(planetProgram_, "uAtmoColor"), body.atmoR, body.atmoG, body.atmoB);
    glUniform1f(glGetUniformLocation(planetProgram_, "uHasAtmo"), body.atmosphere.present ? 1.0f : 0.0f);
    glUniform1f(glGetUniformLocation(planetProgram_, "uIsTerra"), body.id == BodyId::Terra ? 1.0f : 0.0f);
    glUniform1f(glGetUniformLocation(planetProgram_, "uDiscRadiusFrac"), static_cast<float>(discFrac));

    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void GlRenderer::drawSpaceStation(const SpaceStationState& station, const Vec2& sunPos) {
    const double dist = (station.pos - camCenter_).length();
    if (dist > std::max(width_, height_) * metersPerPixel_ * 2.5) return;

    const Vec2 dir{std::cos(station.angleRad), std::sin(station.angleRad)};
    const Vec2 lat{-dir.y, dir.x};
    const double halfL = 34.0;
    const double halfH = 19.0;

    if (textureReady_[static_cast<std::size_t>(TextureSlot::StationAlpha)]) {
        const Vec2 p0 = worldToNdc(station.pos - dir * halfL - lat * halfH);
        const Vec2 p1 = worldToNdc(station.pos + dir * halfL - lat * halfH);
        const Vec2 p2 = worldToNdc(station.pos + dir * halfL + lat * halfH);
        const Vec2 p3 = worldToNdc(station.pos - dir * halfL + lat * halfH);

        const TexturedVertex2D verts[6] = {
            {static_cast<float>(p0.x), static_cast<float>(p0.y), 0.0f, 1.0f},
            {static_cast<float>(p1.x), static_cast<float>(p1.y), 1.0f, 1.0f},
            {static_cast<float>(p2.x), static_cast<float>(p2.y), 1.0f, 0.0f},
            {static_cast<float>(p0.x), static_cast<float>(p0.y), 0.0f, 1.0f},
            {static_cast<float>(p2.x), static_cast<float>(p2.y), 1.0f, 0.0f},
            {static_cast<float>(p3.x), static_cast<float>(p3.y), 0.0f, 0.0f}
        };

        const Vec2 sunDir = (sunPos - station.pos).normalized();
        const Vec2 sunLocal{sunDir.dot(dir), sunDir.dot(lat)};

        glUseProgram(spriteProgram_);
        glBindVertexArray(vaoQuad_);
        glBindBuffer(GL_ARRAY_BUFFER, vboQuad_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textures_[static_cast<std::size_t>(TextureSlot::StationAlpha)]);
        glUniform1i(glGetUniformLocation(spriteProgram_, "uTex"), 0);
        glUniform2f(glGetUniformLocation(spriteProgram_, "uSunLocalDir"), static_cast<float>(sunLocal.x), static_cast<float>(sunLocal.y));
        glUniform1f(glGetUniformLocation(spriteProgram_, "uPlumeGlow"), 0.0f);
        glUniform1f(glGetUniformLocation(spriteProgram_, "uHeatGlow"), 0.0f);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindTexture(GL_TEXTURE_2D, 0);
    } else {
        addQuad(station.pos - dir * 24.0 - lat * 3.0, station.pos + dir * 24.0 - lat * 3.0,
                station.pos + dir * 24.0 + lat * 3.0, station.pos - dir * 24.0 + lat * 3.0, 0.82f, 0.86f, 0.92f, 1.0f);
        flushVertices(GL_TRIANGLES);
    }

    // Subtle illuminated docking beacon ring at the forward port
    const Vec2 portPos = station.pos + dir * station.dockingPortOffsetM;
    addRing(portPos, 1.8, 2.8, 24, 0.22f, 0.96f, 0.82f, 0.85f);
    flushVertices(GL_TRIANGLES);
}

void GlRenderer::drawExhaustPlumeShader(
    const Vec2& nozzlePos, double craftAng, double throttle, double atmoRatio, int engineKind, double timeS
) {
    if (throttle <= 0.01) return;
    const Vec2 fwd{std::cos(craftAng), std::sin(craftAng)};
    const Vec2 lat{-fwd.y, fwd.x};

    const double plumeLen = (14.0 + 28.0 * throttle) * (1.0 + 0.45 * (1.0 - atmoRatio));
    const double plumeHalfW = (3.8 + 4.5 * throttle) * (1.0 + 0.85 * (1.0 - atmoRatio));
    const Vec2 tail = nozzlePos - fwd * plumeLen;

    const Vec2 p0 = worldToNdc(nozzlePos - lat * plumeHalfW);
    const Vec2 p1 = worldToNdc(nozzlePos + lat * plumeHalfW);
    const Vec2 p2 = worldToNdc(tail + lat * plumeHalfW);
    const Vec2 p3 = worldToNdc(tail - lat * plumeHalfW);

    const TexturedVertex2D verts[6] = {
        {static_cast<float>(p0.x), static_cast<float>(p0.y), 0.0f, 0.0f},
        {static_cast<float>(p1.x), static_cast<float>(p1.y), 1.0f, 0.0f},
        {static_cast<float>(p2.x), static_cast<float>(p2.y), 1.0f, 1.0f},
        {static_cast<float>(p0.x), static_cast<float>(p0.y), 0.0f, 0.0f},
        {static_cast<float>(p2.x), static_cast<float>(p2.y), 1.0f, 1.0f},
        {static_cast<float>(p3.x), static_cast<float>(p3.y), 0.0f, 1.0f}
    };

    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glUseProgram(fxProgram_);
    glBindVertexArray(vaoQuad_);
    glBindBuffer(GL_ARRAY_BUFFER, vboQuad_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
    glUniform1i(glGetUniformLocation(fxProgram_, "uMode"), 0);
    glUniform1f(glGetUniformLocation(fxProgram_, "uIntensity"), static_cast<float>(std::clamp(throttle * 1.25, 0.15, 1.25)));
    glUniform1f(glGetUniformLocation(fxProgram_, "uAtmoRatio"), static_cast<float>(std::clamp(atmoRatio, 0.0, 1.0)));
    glUniform1f(glGetUniformLocation(fxProgram_, "uTimeS"), static_cast<float>(timeS));
    glUniform1i(glGetUniformLocation(fxProgram_, "uEngineKind"), engineKind);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void GlRenderer::drawReentryPlasmaShader(const Vec2& craftPos, double airVelAng, double heatIntensity, double timeS) {
    if (heatIntensity <= 0.02) return;
    const Vec2 vDir{std::cos(airVelAng), std::sin(airVelAng)};
    const Vec2 lat{-vDir.y, vDir.x};
    const Vec2 lead = craftPos + vDir * 7.5;
    const Vec2 trail = craftPos - vDir * 16.0;
    const double halfW = 10.5;

    const Vec2 p0 = worldToNdc(lead - lat * halfW);
    const Vec2 p1 = worldToNdc(lead + lat * halfW);
    const Vec2 p2 = worldToNdc(trail + lat * halfW);
    const Vec2 p3 = worldToNdc(trail - lat * halfW);

    const TexturedVertex2D verts[6] = {
        {static_cast<float>(p0.x), static_cast<float>(p0.y), 0.0f, 0.0f},
        {static_cast<float>(p1.x), static_cast<float>(p1.y), 1.0f, 0.0f},
        {static_cast<float>(p2.x), static_cast<float>(p2.y), 1.0f, 1.0f},
        {static_cast<float>(p0.x), static_cast<float>(p0.y), 0.0f, 0.0f},
        {static_cast<float>(p2.x), static_cast<float>(p2.y), 1.0f, 1.0f},
        {static_cast<float>(p3.x), static_cast<float>(p3.y), 0.0f, 1.0f}
    };

    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glUseProgram(fxProgram_);
    glBindVertexArray(vaoQuad_);
    glBindBuffer(GL_ARRAY_BUFFER, vboQuad_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
    glUniform1i(glGetUniformLocation(fxProgram_, "uMode"), 1);
    glUniform1f(glGetUniformLocation(fxProgram_, "uIntensity"), static_cast<float>(std::clamp(heatIntensity, 0.0, 1.2)));
    glUniform1f(glGetUniformLocation(fxProgram_, "uAtmoRatio"), 1.0f);
    glUniform1f(glGetUniformLocation(fxProgram_, "uTimeS"), static_cast<float>(timeS));
    glUniform1i(glGetUniformLocation(fxProgram_, "uEngineKind"), 0);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void GlRenderer::drawSpacecraft(const PhysicsWorld& world, const Vec2& craftPos, double craftAng, const Vec2& sunPos) {
    const auto& craft = world.craft;
    const Vec2 fwd{std::cos(craftAng), std::sin(craftAng)};
    const Vec2 lat{-fwd.y, fwd.x};

    double totalH = 0.0;
    int engineKind = 1;
    bool hasBooster = false, hasUpper = false;
    for (const auto& p : craft.parts) {
        const auto* d = findPartDef(p.partId);
        if (!d) continue;
        totalH += d->heightM;
        if (p.stage >= 1) hasBooster = true;
        if (d->fuelMassKg > 0.0 || d->thrustVacN > 0.0) hasUpper = true;
        if (p.stage == craft.currentStage && d->thrustVacN > 0.0) {
            if (d->fuelType == PropellantType::Solid) engineKind = 2;
            else if (d->fuelType == PropellantType::Electric) engineKind = 3;
        }
    }
    totalH = std::max(4.0, totalH);
    const double halfH = totalH * 0.5;

    // 1. Deployable solar arrays & hydraulic landing legs behind vehicle hull
    if (craft.solarPanelsDeployed) {
        const double span = 8.8;
        const Vec2 wingCenter = craftPos + fwd * (halfH * 0.25);
        addQuad(wingCenter + lat * 1.4 - fwd * 0.9, wingCenter + lat * span - fwd * 0.9,
                wingCenter + lat * span + fwd * 0.9, wingCenter + lat * 1.4 + fwd * 0.9, 0.65f, 0.44f, 0.16f, 0.95f);
        addQuad(wingCenter - lat * span - fwd * 0.9, wingCenter - lat * 1.4 - fwd * 0.9,
                wingCenter - lat * 1.4 + fwd * 0.9, wingCenter - lat * span + fwd * 0.9, 0.65f, 0.44f, 0.16f, 0.95f);
    }
    if (craft.landingLegsDeployed) {
        const Vec2 base = craftPos - fwd * (halfH - 0.6);
        addLine(base + lat * 1.1, base + lat * 3.4 - fwd * 2.6, 3.0f, 0.72f, 0.76f, 0.82f, 1.0f);
        addLine(base - lat * 1.1, base - lat * 3.4 - fwd * 2.6, 3.0f, 0.72f, 0.76f, 0.82f, 1.0f);
    }
    if (craft.parachuteState == ParachuteState::Drogue || craft.parachuteState == ParachuteState::Deployed) {
        const double infl = std::clamp(craft.parachuteDeployFrac, 0.1, 1.0);
        const double canopyW = ((craft.parachuteState == ParachuteState::Deployed) ? 10.5 : 4.2) * infl;
        const double riserL = ((craft.parachuteState == ParachuteState::Deployed) ? 16.0 : 9.5) * infl;
        const Vec2 nose = craftPos + fwd * halfH;
        const Vec2 canopyCenter = nose + fwd * riserL;
        addLine(nose, canopyCenter - lat * canopyW, 1.4f, 0.86f, 0.88f, 0.92f, 0.8f);
        addLine(nose, canopyCenter + lat * canopyW, 1.4f, 0.86f, 0.88f, 0.92f, 0.8f);
        addTriangle(canopyCenter + fwd * (canopyW * 0.65), canopyCenter - lat * canopyW, canopyCenter + lat * canopyW,
                    0.95f, 0.42f, 0.14f, 0.92f);
    }
    flushVertices(GL_TRIANGLES);

    // 2. Altitude-aware GLSL rocket exhaust plume behind nozzle
    const auto& domBody = getBody(world.dominantBodyId);
    const auto domEp = getBodyStateAtTime(world.dominantBodyId, world.simTimeS);
    const double altM = std::max(0.0, (craftPos - domEp.pos).length() - domBody.radiusM);
    const double atmoRatio = domBody.atmosphere.present
        ? std::clamp(computeAtmosphereState(domBody, altM, 0.0).pressurePa / 101'325.0, 0.0, 1.0)
        : 0.0;

    if (craft.thrustN > 10.0) {
        const Vec2 nozzlePos = craftPos - fwd * (halfH - 0.4);
        drawExhaustPlumeShader(nozzlePos, craftAng, std::max(0.25, craft.throttle), atmoRatio, engineKind, world.simTimeS);
    }

    // 3. Photorealistic textured spacecraft hull with solar metallic lighting + plume bounce light
    if (textureReady_[static_cast<std::size_t>(TextureSlot::SpacecraftAtlas)]) {
        // Dynamically crop vertical UV slice based on active staging configuration!
        float vTop = 0.045f;
        float vBot = hasBooster ? 0.945f : (hasUpper ? 0.375f : 0.185f);
        const double spriteHalfW = std::max(2.6, totalH * (hasBooster ? 0.36 : 0.56));
        const Vec2 tail = craftPos - fwd * halfH;
        const Vec2 nose = craftPos + fwd * halfH;

        const Vec2 p0 = worldToNdc(tail - lat * spriteHalfW);
        const Vec2 p1 = worldToNdc(tail + lat * spriteHalfW);
        const Vec2 p2 = worldToNdc(nose + lat * spriteHalfW);
        const Vec2 p3 = worldToNdc(nose - lat * spriteHalfW);

        const TexturedVertex2D verts[6] = {
            {static_cast<float>(p0.x), static_cast<float>(p0.y), 0.34f, vBot},
            {static_cast<float>(p1.x), static_cast<float>(p1.y), 0.66f, vBot},
            {static_cast<float>(p2.x), static_cast<float>(p2.y), 0.66f, vTop},
            {static_cast<float>(p0.x), static_cast<float>(p0.y), 0.34f, vBot},
            {static_cast<float>(p2.x), static_cast<float>(p2.y), 0.66f, vTop},
            {static_cast<float>(p3.x), static_cast<float>(p3.y), 0.34f, vTop}
        };

        const Vec2 sunDir = (sunPos - craftPos).normalized();
        const Vec2 sunLocal{sunDir.dot(lat), sunDir.dot(fwd)};
        const float plumeGlow = (craft.thrustN > 10.0) ? static_cast<float>(std::clamp(craft.throttle, 0.2, 1.0)) : 0.0f;
        const float heatGlow = static_cast<float>(std::clamp((craft.temperatureK - 420.0) / 1400.0, 0.0, 1.0));

        glUseProgram(spriteProgram_);
        glBindVertexArray(vaoQuad_);
        glBindBuffer(GL_ARRAY_BUFFER, vboQuad_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textures_[static_cast<std::size_t>(TextureSlot::SpacecraftAtlas)]);
        glUniform1i(glGetUniformLocation(spriteProgram_, "uTex"), 0);
        glUniform2f(glGetUniformLocation(spriteProgram_, "uSunLocalDir"), static_cast<float>(sunLocal.x), static_cast<float>(sunLocal.y));
        glUniform1f(glGetUniformLocation(spriteProgram_, "uPlumeGlow"), plumeGlow);
        glUniform1f(glGetUniformLocation(spriteProgram_, "uHeatGlow"), heatGlow);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindTexture(GL_TEXTURE_2D, 0);
    } else {
        // Fallback crisp procedural hull if textures are still uploading
        addQuad(craftPos - fwd * halfH - lat * 1.4, craftPos - fwd * halfH + lat * 1.4,
                craftPos + fwd * (halfH - 2.0) + lat * 1.4, craftPos + fwd * (halfH - 2.0) - lat * 1.4,
                0.88f, 0.90f, 0.94f, 1.0f);
        addTriangle(craftPos + fwd * halfH, craftPos + fwd * (halfH - 2.0) - lat * 1.4,
                    craftPos + fwd * (halfH - 2.0) + lat * 1.4, 0.95f, 0.97f, 1.0f, 1.0f);
        flushVertices(GL_TRIANGLES);
    }

    // 4. Cold-gas nitrogen RCS micro-plumes
    if (std::abs(craft.rcsRotateVisual) > 0.05 || std::abs(craft.rcsLateralVisual) > 0.05 || std::abs(craft.rcsForwardVisual) > 0.05) {
        const Vec2 nosePos = craftPos + fwd * (halfH * 0.72);
        if (craft.rcsRotateVisual > 0.05 || craft.rcsLateralVisual < -0.05) {
            addTriangle(nosePos - lat * 1.3, nosePos - lat * 4.2 + fwd * 0.5, nosePos - lat * 4.2 - fwd * 0.5, 0.85f, 0.94f, 1.0f, 0.65f);
        }
        if (craft.rcsRotateVisual < -0.05 || craft.rcsLateralVisual > 0.05) {
            addTriangle(nosePos + lat * 1.3, nosePos + lat * 4.2 + fwd * 0.5, nosePos + lat * 4.2 - fwd * 0.5, 0.85f, 0.94f, 1.0f, 0.65f);
        }
        flushVertices(GL_TRIANGLES);
    }

    // 5. Sutton-Graves re-entry bow-shock plasma shader
    if (craft.heatFluxWM2 > 30'000.0) {
        const Vec2 relVel = (craft.vel - domEp.vel) - computeSurfaceVelocity(domBody, craftPos - domEp.pos);
        if (relVel.length() > 150.0) {
            const double heatIntensity = std::clamp(craft.heatFluxWM2 / 420'000.0, 0.0, 1.2);
            drawReentryPlasmaShader(craftPos, std::atan2(relVel.y, relVel.x), heatIntensity, world.simTimeS);
        }
    }
}

void GlRenderer::renderFrame(const PhysicsWorld& world) {
    if (display_ == EGL_NO_DISPLAY || surface_ == EGL_NO_SURFACE || context_ == EGL_NO_CONTEXT) return;
    eglMakeCurrent(display_, surface_, surface_, context_);
    flushPendingTextures();

    const double alpha = std::clamp(world.interpolationAlpha, 0.0, 1.0);
    const Vec2 craftPos = world.craft.prevPos * (1.0 - alpha) + world.craft.pos * alpha;
    const double craftAng = normalizeAngle(world.craft.prevAngleRad + normalizeAngle(world.craft.angleRad - world.craft.prevAngleRad) * alpha);
    camCenter_ = craftPos;

    const auto ephems = getAllBodiesAtTime(world.simTimeS);
    const auto& domBody = getBody(world.dominantBodyId);
    const auto& domEphem = ephems[static_cast<std::size_t>(world.dominantBodyId)];
    const Vec2 sunPos = ephems[static_cast<std::size_t>(BodyId::Helios)].pos;

    // Realistic sky scattering blend when deep inside Terra's sunlit lower atmosphere
    const double altM = std::max(0.0, (craftPos - domEphem.pos).length() - domBody.radiusM);
    float skyR = 0.01f, skyG = 0.015f, skyB = 0.028f;
    if (domBody.atmosphere.present && altM < domBody.atmosphere.maxAltitudeM) {
        const double skyFrac = std::exp(-altM / (domBody.atmosphere.scaleHeightM * 1.6));
        const Vec2 upDir = (craftPos - domEphem.pos).normalized();
        const double dayFactor = std::clamp((upDir.dot((sunPos - domEphem.pos).normalized()) + 0.25) / 0.85, 0.05, 1.0);
        skyR += static_cast<float>(domBody.atmoR * 0.42 * skyFrac * dayFactor);
        skyG += static_cast<float>(domBody.atmoG * 0.52 * skyFrac * dayFactor);
        skyB += static_cast<float>(domBody.atmoB * 0.68 * skyFrac * dayFactor);
    }

    glClearColor(skyR, skyG, skyB, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // 1. Camera-exposure-modulated procedural deep-space starfield
    const float starExposure = (domBody.atmosphere.present && altM < domBody.atmosphere.maxAltitudeM * 0.65)
        ? static_cast<float>(std::clamp(altM / (domBody.atmosphere.maxAltitudeM * 0.65), 0.0, 1.0))
        : 0.72f;
    if (starExposure > 0.05f) {
        const int starCount = (qualityLevel_ == 0) ? 70 : (qualityLevel_ == 1 ? 140 : 220);
        for (int i = 0; i < starCount; ++i) {
            const float sx = std::fmod(std::sin(static_cast<float>(i) * 12.9898f) * 43758.5453f, 1.0f) * 2.0f - 1.0f;
            const float sy = std::fmod(std::sin(static_cast<float>(i) * 78.233f) * 24634.6345f, 1.0f) * 2.0f - 1.0f;
            const float br = (0.35f + 0.65f * std::abs(std::sin(static_cast<float>(i) * 3.17f))) * starExposure;
            const float sz = (i % 7 == 0) ? 0.0032f : 0.0018f;
            batch_.push_back({sx - sz, sy - sz, br, br, std::min(1.0f, br * 1.08f), br});
            batch_.push_back({sx + sz, sy - sz, br, br, std::min(1.0f, br * 1.08f), br});
            batch_.push_back({sx, sy + sz, br, br, std::min(1.0f, br * 1.08f), br});
        }
        flushVertices(GL_TRIANGLES);
    }

    // 2. Photorealistic textured celestial bodies with real-time solar terminators & Rayleigh atmosphere
    for (std::size_t i = 0; i < kBodyCount; ++i) {
        const auto& body = kBodies[i];
        int slot = -1;
        if (body.id == BodyId::Terra) slot = static_cast<int>(TextureSlot::Terra);
        else if (body.id == BodyId::Luna) slot = static_cast<int>(TextureSlot::Luna);
        else if (body.id == BodyId::Ares) slot = static_cast<int>(TextureSlot::Ares);
        else if (body.id == BodyId::Jove) slot = static_cast<int>(TextureSlot::Jove);

        if (body.id == BodyId::Jove) {
            // Translucent Jovian icy ring system
            addRing(ephems[i].pos, body.radiusM * 1.24, body.radiusM * 1.56, 72, 0.85f, 0.78f, 0.65f, 0.22f);
            flushVertices(GL_TRIANGLES);
        }
        drawTexturedPlanet(body, ephems[i], sunPos, slot);
    }

    // 3. Thin luminous cyan Keplerian orbital trajectory arc (calculated directly from live physical state)
    const auto orb = computeOrbitalElements(
        craftPos - domEphem.pos, world.craft.vel - domEphem.vel,
        domBody.mu, domBody.radiusM, world.dominantBodyId, world.craft.landedBodyId.has_value());
    const auto conicPts = sampleConicOrbitPoints(orb, qualityLevel_ == 0 ? 96 : 180);
    if (conicPts.size() >= 2) {
        for (std::size_t i = 1; i < conicPts.size(); ++i) {
            addLine(domEphem.pos + conicPts[i - 1], domEphem.pos + conicPts[i], 1.6f, 0.22f, 0.86f, 0.96f, 0.48f);
        }
        flushVertices(GL_TRIANGLES);
    }

    // 4. Staged ballistic tumbling debris
    for (const auto& d : world.debris) {
        const Vec2 df{std::cos(d.angleRad), std::sin(d.angleRad)};
        const Vec2 dl{-df.y, df.x};
        addQuad(d.pos - df * (d.heightM * 0.5) - dl * (d.widthM * 0.5),
                d.pos - df * (d.heightM * 0.5) + dl * (d.widthM * 0.5),
                d.pos + df * (d.heightM * 0.5) + dl * (d.widthM * 0.5),
                d.pos + df * (d.heightM * 0.5) - dl * (d.widthM * 0.5),
                0.76f, 0.78f, 0.82f, 0.9f);
    }
    flushVertices(GL_TRIANGLES);

    // 5. Photorealistic Orbital Station Alpha
    drawSpaceStation(world.station, sunPos);

    // 6. Photorealistic Spacecraft + Physics Plume + Re-entry Plasma
    if (!world.craft.destroyed) {
        drawSpacecraft(world, craftPos, craftAng, sunPos);
    } else {
        // Post-destruction debris flash halo
        addDisc(craftPos, 9.0, 24, 1.0f, 0.45f, 0.12f, 0.65f);
        flushVertices(GL_TRIANGLES);
    }

    eglSwapBuffers(display_, surface_);
}

}  // namespace orbital
