#pragma once

#include "Vec2.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace orbital {

inline constexpr double kG = 6.67430e-11;
inline constexpr double kStandardGravity = 9.80665;
inline constexpr double kStefanBoltzmann = 5.670374419e-8;

enum class BodyId : std::uint8_t {
    Helios = 0,
    Terra = 1,
    Luna = 2,
    Ares = 3,
    Vesta = 4,
    Jove = 5
};

enum class BodyType : std::uint8_t {
    Star = 0,
    Terrestrial = 1,
    Moon = 2,
    Asteroid = 3,
    GasGiant = 4
};

struct AtmosphereModel {
    bool present{false};
    double surfaceDensityKgM3{0.0};
    double surfacePressurePa{0.0};
    double scaleHeightM{8500.0};
    double maxAltitudeM{0.0};
    double surfaceTempK{288.0};
    double gamma{1.4};
    double gasConstant{287.05};
    double suttonGravesK{1.7415e-4};
};

struct CelestialBody {
    BodyId id{BodyId::Terra};
    const char* name{"Terra"};
    BodyType type{BodyType::Terrestrial};
    int parentIndex{-1};
    double radiusM{637'100.0};
    double mu{3.980482e12};
    double surfaceGravity{9.80665};
    double orbitRadiusM{0.0};
    double initialOrbitAngleRad{0.0};
    double soiRadiusM{1e12};
    double rotationPeriodS{21'600.0};
    float colorR{0.2f}, colorG{0.5f}, colorB{0.9f};
    float atmoR{0.35f}, atmoG{0.68f}, atmoB{1.0f};
    AtmosphereModel atmosphere{};
};

inline constexpr std::size_t kBodyCount = 6;

inline constexpr std::array<CelestialBody, kBodyCount> kBodies{{
    {
        BodyId::Helios, "Helios", BodyType::Star, -1,
        28'000'000.0, 1.3271244e18, 1692.76,
        0.0, 0.0, 1.0e13, 180'000.0,
        1.00f, 0.78f, 0.25f, 1.00f, 0.60f, 0.15f,
        {false, 0.0, 0.0, 1.0, 0.0, 5778.0, 1.66, 3500.0, 0.0}
    },
    {
        BodyId::Terra, "Terra", BodyType::Terrestrial, 0,
        637'100.0, 3.980482465e12, 9.80665,
        1.496e9, 0.0, 2.6e7, 21'600.0,
        0.14f, 0.42f, 0.85f, 0.28f, 0.66f, 1.00f,
        {true, 1.225, 101'325.0, 8'500.0, 80'000.0, 288.15, 1.4, 287.05, 1.7415e-4}
    },
    {
        BodyId::Luna, "Luna", BodyType::Moon, 1,
        173'700.0, 4.88780998e10, 1.62,
        1.60e7, 0.72, 2.6e6, 86'400.0,
        0.64f, 0.66f, 0.70f, 0.0f, 0.0f, 0.0f,
        {false, 0.0, 0.0, 1.0, 0.0, 220.0, 1.4, 287.05, 0.0}
    },
    {
        BodyId::Ares, "Ares", BodyType::Terrestrial, 0,
        339'000.0, 4.27621041e11, 3.721,
        2.279e9, 0.88, 1.8e7, 22'200.0,
        0.78f, 0.34f, 0.18f, 0.92f, 0.54f, 0.35f,
        {true, 0.020, 610.0, 11'100.0, 55'000.0, 215.0, 1.3, 188.9, 1.898e-4}
    },
    {
        BodyId::Vesta, "Vesta", BodyType::Asteroid, 0,
        42'000.0, 4.41e8, 0.25,
        3.53e9, 2.05, 4.5e5, 9'600.0,
        0.52f, 0.50f, 0.48f, 0.0f, 0.0f, 0.0f,
        {false, 0.0, 0.0, 1.0, 0.0, 170.0, 1.4, 287.05, 0.0}
    },
    {
        BodyId::Jove, "Jove", BodyType::GasGiant, 0,
        2'200'000.0, 1.199836e14, 24.79,
        5.20e9, -0.55, 1.8e8, 14'400.0,
        0.82f, 0.62f, 0.42f, 0.90f, 0.74f, 0.52f,
        {true, 1.60, 240'000.0, 27'000.0, 220'000.0, 165.0, 1.4, 3700.0, 1.35e-4}
    }
}};

inline const CelestialBody& getBody(BodyId id) noexcept {
    return kBodies[static_cast<std::size_t>(id)];
}

struct BodyEphemeris {
    Vec2 pos{};
    Vec2 vel{};
    double rotationRad{0.0};
};

struct SpaceStationState {
    Vec2 pos{};
    Vec2 vel{};
    double angleRad{0.0};
    double orbitRadiusM{787'100.0};
    double orbitInitialAngleRad{kPi * 0.5};
    double dockingPortOffsetM{28.0};
};

inline double bodyAngularVelocityRadS(const CelestialBody& body) noexcept {
    return (std::abs(body.rotationPeriodS) > 1.0) ? (kTwoPi / body.rotationPeriodS) : 0.0;
}

inline Vec2 computeSurfaceVelocity(const CelestialBody& body, const Vec2& relPos) noexcept {
    const double omega = bodyAngularVelocityRadS(body);
    return {-omega * relPos.y, omega * relPos.x};
}

inline double solarIrradianceFactor(const Vec2& worldPos) noexcept {
    const double rTerra = kBodies[static_cast<std::size_t>(BodyId::Terra)].orbitRadiusM;
    const double r = std::max(kBodies[0].radiusM * 1.5, worldPos.length());
    return (rTerra * rTerra) / (r * r);
}

inline BodyEphemeris getBodyStateAtTime(BodyId id, double t) noexcept {
    const auto idx = static_cast<std::size_t>(id);
    const auto& b = kBodies[idx];
    BodyEphemeris ep{};
    ep.rotationRad = normalizeAngle(bodyAngularVelocityRadS(b) * t);
    if (b.parentIndex < 0 || b.orbitRadiusM <= 0.0) return ep;

    const auto parentId = static_cast<BodyId>(b.parentIndex);
    const auto& parent = kBodies[static_cast<std::size_t>(parentId)];
    const auto parentEp = getBodyStateAtTime(parentId, t);

    const double omega = std::sqrt(parent.mu / (b.orbitRadiusM * b.orbitRadiusM * b.orbitRadiusM));
    const double theta = b.initialOrbitAngleRad + omega * t;
    const double vOrb = omega * b.orbitRadiusM;

    ep.pos = parentEp.pos + Vec2{b.orbitRadiusM * std::cos(theta), b.orbitRadiusM * std::sin(theta)};
    ep.vel = parentEp.vel + Vec2{-vOrb * std::sin(theta), vOrb * std::cos(theta)};
    return ep;
}

inline std::array<BodyEphemeris, kBodyCount> getAllBodiesAtTime(double t) noexcept {
    std::array<BodyEphemeris, kBodyCount> out{};
    for (std::size_t i = 0; i < kBodyCount; ++i) {
        out[i] = getBodyStateAtTime(static_cast<BodyId>(i), t);
    }
    return out;
}

inline BodyId findDominantBody(const Vec2& worldPos, const std::array<BodyEphemeris, kBodyCount>& ephems) noexcept {
    // Check moons first, then planets/asteroids, defaulting to Helios
    BodyId best = BodyId::Helios;
    double bestSoi = kBodies[0].soiRadiusM;
    for (std::size_t i = 1; i < kBodyCount; ++i) {
        const double dist = (worldPos - ephems[i].pos).length();
        if (dist <= kBodies[i].soiRadiusM && kBodies[i].soiRadiusM < bestSoi) {
            bestSoi = kBodies[i].soiRadiusM;
            best = static_cast<BodyId>(i);
        }
    }
    return best;
}

inline SpaceStationState getStationStateAtTime(double t, double initialAngleRad = kPi * 0.5) noexcept {
    SpaceStationState st{};
    const auto& terra = getBody(BodyId::Terra);
    const auto terraEp = getBodyStateAtTime(BodyId::Terra, t);
    st.orbitRadiusM = terra.radiusM + 150'000.0;
    st.orbitInitialAngleRad = initialAngleRad;
    st.dockingPortOffsetM = 28.0;
    const double omega = std::sqrt(terra.mu / (st.orbitRadiusM * st.orbitRadiusM * st.orbitRadiusM));
    const double theta = initialAngleRad + omega * t;
    const double vOrb = omega * st.orbitRadiusM;
    st.pos = terraEp.pos + Vec2{st.orbitRadiusM * std::cos(theta), st.orbitRadiusM * std::sin(theta)};
    st.vel = terraEp.vel + Vec2{-vOrb * std::sin(theta), vOrb * std::cos(theta)};
    st.angleRad = normalizeAngle(theta + kPi * 0.5);  // Port faces prograde
    return st;
}

}  // namespace orbital
