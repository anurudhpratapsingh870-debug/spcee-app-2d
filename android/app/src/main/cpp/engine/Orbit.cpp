#include "Orbit.hpp"

#include <algorithm>
#include <cmath>

namespace orbital {

OrbitalElements computeOrbitalElements(
    const Vec2& relPos, const Vec2& relVel, double mu, double bodyRadiusM,
    BodyId bodyId, bool isLanded
) noexcept {
    OrbitalElements out{};
    out.bodyId = bodyId;

    const double r = relPos.length();
    const double safeR = std::max(1.0, r);
    const double v = relVel.length();
    const Vec2 rHat = relPos / safeR;
    const Vec2 tHat{-rHat.y, rHat.x};

    out.radiusM = r;
    out.altitudeM = std::max(0.0, r - bodyRadiusM);
    out.orbitalSpeedMs = v;
    out.verticalSpeedMs = relVel.dot(rHat);
    out.horizontalSpeedMs = relVel.dot(tHat);
    out.escapeVelocityMs = std::sqrt(2.0 * mu / safeR);
    out.circularVelocityMs = std::sqrt(mu / safeR);

    const double h = relPos.cross(relVel);
    const double energy = 0.5 * v * v - mu / safeR;
    out.specificAngularMomentum = h;
    out.specificEnergy = energy;
    out.inclinationDeg = (h >= 0.0) ? 0.0 : 180.0;

    // Eccentricity vector: eVec = (v x h)/mu - rHat = (h / mu) * {v.y, -v.x} - rHat
    const Vec2 eVec{(h * relVel.y) / mu - rHat.x, (-h * relVel.x) / mu - rHat.y};
    const double e = eVec.length();
    out.eccentricity = e;
    out.argPeriapsisRad = (e > 1e-7) ? std::atan2(eVec.y, eVec.x) : 0.0;

    double nu = 0.0;
    if (e > 1e-7) {
        const double cosNu = std::clamp(eVec.dot(rHat) / e, -1.0, 1.0);
        nu = std::acos(cosNu);
        if (relPos.dot(relVel) < 0.0) nu = kTwoPi - nu;
    } else {
        nu = std::fmod(std::atan2(relPos.y, relPos.x) + kTwoPi, kTwoPi);
    }
    out.trueAnomalyRad = nu;

    if (isLanded) {
        out.semiMajorAxisM = safeR * 0.5;
        out.apoapsisRadiusM = safeR;
        out.periapsisRadiusM = 0.0;
        out.periodS = 0.0;
        out.trajectoryType = TrajectoryType::Landed;
    } else if (std::abs(e - 1.0) < 1e-3 && std::abs(energy) < 1e-2) {
        const double p = (h * h) / mu;
        out.semiMajorAxisM = kInf;
        out.periapsisRadiusM = p * 0.5;
        out.apoapsisRadiusM = kInf;
        out.periodS = kInf;
        out.trajectoryType = TrajectoryType::Parabolic;
    } else if (energy >= 0.0 || e >= 1.0) {
        const double p = (h * h) / mu;
        out.semiMajorAxisM = -mu / (2.0 * std::max(1e-6, energy));
        out.periapsisRadiusM = p / (1.0 + e);
        out.apoapsisRadiusM = kInf;
        out.periodS = kInf;
        out.trajectoryType = TrajectoryType::Hyperbolic;
    } else {
        const double a = -mu / (2.0 * energy);
        out.semiMajorAxisM = a;
        out.apoapsisRadiusM = a * (1.0 + e);
        out.periapsisRadiusM = a * (1.0 - e);
        out.periodS = kTwoPi * std::sqrt((a * a * a) / mu);
        const auto& body = getBody(bodyId);
        const double atmLimit = body.atmosphere.present ? body.atmosphere.maxAltitudeM * 0.25 : 0.0;
        if (out.periapsisRadiusM < bodyRadiusM + atmLimit) out.trajectoryType = TrajectoryType::Suborbital;
        else if (e < 0.025) out.trajectoryType = TrajectoryType::Circular;
        else out.trajectoryType = TrajectoryType::Elliptical;
    }

    out.apoapsisAltM = std::isfinite(out.apoapsisRadiusM) ? (out.apoapsisRadiusM - bodyRadiusM) : kInf;
    out.periapsisAltM = out.periapsisRadiusM - bodyRadiusM;

    if (std::isfinite(out.periodS) && out.periodS > 0.0 && e < 1.0) {
        const double E = 2.0 * std::atan(std::sqrt((1.0 - e) / (1.0 + e)) * std::tan(nu * 0.5));
        double M = std::fmod(E - e * std::sin(E), kTwoPi);
        if (M < 0.0) M += kTwoPi;
        const double n = kTwoPi / out.periodS;
        out.timeToPeriapsisS = (kTwoPi - M) / n;
        out.timeToApoapsisS = std::fmod(kPi - M + kTwoPi, kTwoPi) / n;
    }
    return out;
}

HohmannResult computeHohmannTransfer(double r1, double r2, double mu) noexcept {
    const double v1 = std::sqrt(mu / r1), v2 = std::sqrt(mu / r2);
    const double aT = 0.5 * (r1 + r2);
    const double dv1 = std::sqrt(mu * (2.0 / r1 - 1.0 / aT)) - v1;
    const double dv2 = v2 - std::sqrt(mu * (2.0 / r2 - 1.0 / aT));
    const double tT = kPi * std::sqrt((aT * aT * aT) / mu);
    const double w2 = std::sqrt(mu / (r2 * r2 * r2));
    return {dv1, dv2, std::abs(dv1) + std::abs(dv2), tT, kPi - w2 * tT};
}

BiEllipticResult computeBiEllipticTransfer(double r1, double r2, double rb, double mu) noexcept {
    const double a1 = 0.5 * (r1 + rb), a2 = 0.5 * (r2 + rb);
    const double dv1 = std::sqrt(mu * (2.0 / r1 - 1.0 / a1)) - std::sqrt(mu / r1);
    const double dv2 = std::sqrt(mu * (2.0 / rb - 1.0 / a2)) - std::sqrt(mu * (2.0 / rb - 1.0 / a1));
    const double dv3 = std::sqrt(mu / r2) - std::sqrt(mu * (2.0 / r2 - 1.0 / a2));
    return {dv1, dv2, dv3, std::abs(dv1) + std::abs(dv2) + std::abs(dv3)};
}

std::vector<Vec2> sampleConicOrbitPoints(const OrbitalElements& el, int numPoints) {
    std::vector<Vec2> pts;
    if (el.trajectoryType == TrajectoryType::Landed || std::abs(el.specificAngularMomentum) < 1.0) return pts;
    const auto& body = getBody(el.bodyId);
    const double p = (el.specificAngularMomentum * el.specificAngularMomentum) / body.mu;
    const double e = el.eccentricity, omega = el.argPeriapsisRad;
    const double dir = (el.specificAngularMomentum >= 0.0) ? 1.0 : -1.0;
    pts.reserve(static_cast<std::size_t>(numPoints + 1));

    if (e < 0.995) {
        for (int i = 0; i <= numPoints; ++i) {
            const double nu = (static_cast<double>(i) / numPoints) * kTwoPi;
            const double denom = 1.0 + e * std::cos(nu);
            if (denom <= 1e-4) continue;
            const double r = p / denom;
            if (r > body.soiRadiusM * 1.1) continue;
            const double ang = omega + dir * nu;
            pts.push_back({r * std::cos(ang), r * std::sin(ang)});
        }
    } else {
        const double maxNu = std::acos(std::clamp(-1.0 / std::max(1.001, e) + 0.04, -0.99, 0.99));
        for (int i = 0; i <= numPoints; ++i) {
            const double nu = -maxNu + (static_cast<double>(i) / numPoints) * 2.0 * maxNu;
            const double denom = 1.0 + e * std::cos(nu);
            if (denom <= 1e-4) continue;
            const double r = p / denom;
            if (r > body.soiRadiusM * 1.05) continue;
            const double ang = omega + dir * nu;
            pts.push_back({r * std::cos(ang), r * std::sin(ang)});
        }
    }
    return pts;
}

Vec2 computeGravityAcceleration(const Vec2& worldPos, double t, bool nBody, BodyId dominantBodyId) noexcept {
    const auto ephems = getAllBodiesAtTime(t);
    if (!nBody) {
        const auto& body = getBody(dominantBodyId);
        const Vec2 d = ephems[static_cast<std::size_t>(dominantBodyId)].pos - worldPos;
        const double r2 = d.lengthSq(), r = std::sqrt(r2);
        Vec2 acc = (r > 1.0) ? (d * (body.mu / (r2 * r))) : Vec2{};
        int currIdx = static_cast<int>(dominantBodyId);
        while (currIdx >= 0 && kBodies[static_cast<std::size_t>(currIdx)].parentIndex >= 0) {
            const int parentIdx = kBodies[static_cast<std::size_t>(currIdx)].parentIndex;
            const Vec2 pd = ephems[static_cast<std::size_t>(parentIdx)].pos -
                            ephems[static_cast<std::size_t>(currIdx)].pos;
            const double pr2 = pd.lengthSq(), pr = std::sqrt(pr2);
            if (pr > 1.0) acc += pd * (kBodies[static_cast<std::size_t>(parentIdx)].mu / (pr2 * pr));
            currIdx = parentIdx;
        }
        return acc;
    }
    Vec2 acc{};
    for (std::size_t i = 0; i < kBodyCount; ++i) {
        const Vec2 d = ephems[i].pos - worldPos;
        const double r2 = d.lengthSq(), r = std::sqrt(r2);
        if (r > 1.0) acc += d * (kBodies[i].mu / (r2 * r));
    }
    return acc;
}

OrbitState integrateOrbitAdaptiveRKF45(
    const Vec2& startPos, const Vec2& startVel, double t0, double durationS,
    bool nBody, BodyId dominantBodyId, double absTolM
) noexcept {
    Vec2 pos = startPos;
    Vec2 vel = startVel;
    if (durationS <= 0.0) return {pos, vel};

    double t = t0;
    const double tEnd = t0 + durationS;
    double h = std::min(durationS, 8.0);
    const double hMin = 1e-4;
    const double hMax = std::max(8.0, durationS * 0.25);

    auto acc = [&](const Vec2& p, double time) noexcept -> Vec2 {
        return computeGravityAcceleration(p, time, nBody, dominantBodyId);
    };

    int guard = 0;
    while (t < tEnd - 1e-9 && guard < 4096) {
        ++guard;
        if (t + h > tEnd) h = tEnd - t;

        const Vec2 k1r = vel;
        const Vec2 k1v = acc(pos, t);

        const Vec2 p2 = pos + k1r * (h * 0.25);
        const Vec2 v2 = vel + k1v * (h * 0.25);
        const Vec2 k2r = v2;
        const Vec2 k2v = acc(p2, t + h * 0.25);

        const Vec2 p3 = pos + (k1r * (3.0 / 32.0) + k2r * (9.0 / 32.0)) * h;
        const Vec2 v3 = vel + (k1v * (3.0 / 32.0) + k2v * (9.0 / 32.0)) * h;
        const Vec2 k3r = v3;
        const Vec2 k3v = acc(p3, t + h * (3.0 / 8.0));

        const Vec2 p4 = pos + (k1r * (1932.0 / 2197.0) - k2r * (7200.0 / 2197.0) + k3r * (7296.0 / 2197.0)) * h;
        const Vec2 v4 = vel + (k1v * (1932.0 / 2197.0) - k2v * (7200.0 / 2197.0) + k3v * (7296.0 / 2197.0)) * h;
        const Vec2 k4r = v4;
        const Vec2 k4v = acc(p4, t + h * (12.0 / 13.0));

        const Vec2 p5 = pos + (k1r * (439.0 / 216.0) - k2r * 8.0 + k3r * (3680.0 / 513.0) - k4r * (845.0 / 4104.0)) * h;
        const Vec2 v5 = vel + (k1v * (439.0 / 216.0) - k2v * 8.0 + k3v * (3680.0 / 513.0) - k4v * (845.0 / 4104.0)) * h;
        const Vec2 k5r = v5;
        const Vec2 k5v = acc(p5, t + h);

        const Vec2 p6 = pos + (k1r * (-8.0 / 27.0) + k2r * 2.0 - k3r * (3544.0 / 2565.0) + k4r * (1859.0 / 4104.0) - k5r * (11.0 / 40.0)) * h;
        const Vec2 v6 = vel + (k1v * (-8.0 / 27.0) + k2v * 2.0 - k3v * (3544.0 / 2565.0) + k4v * (1859.0 / 4104.0) - k5v * (11.0 / 40.0)) * h;
        const Vec2 k6r = v6;
        const Vec2 k6v = acc(p6, t + h * 0.5);

        const Vec2 pos4 = pos + (k1r * (25.0 / 216.0) + k3r * (1408.0 / 2565.0) + k4r * (2197.0 / 4104.0) - k5r * 0.2) * h;
        const Vec2 vel4 = vel + (k1v * (25.0 / 216.0) + k3v * (1408.0 / 2565.0) + k4v * (2197.0 / 4104.0) - k5v * 0.2) * h;

        const Vec2 pos5 = pos + (k1r * (16.0 / 135.0) + k3r * (6656.0 / 12825.0) + k4r * (28561.0 / 56430.0) - k5r * (9.0 / 50.0) + k6r * (2.0 / 55.0)) * h;
        const Vec2 vel5 = vel + (k1v * (16.0 / 135.0) + k3v * (6656.0 / 12825.0) + k4v * (28561.0 / 56430.0) - k5v * (9.0 / 50.0) + k6v * (2.0 / 55.0)) * h;

        const double errP = (pos5 - pos4).length();
        const double errV = (vel5 - vel4).length();
        const double errNorm = std::max(errP / std::max(1e-6, absTolM), errV / std::max(1e-6, absTolM * 0.05));

        if (errNorm <= 1.0 || h <= hMin) {
            pos = pos5;
            vel = vel5;
            t += h;
            const double scale = (errNorm < 1e-12) ? 2.5 : std::clamp(0.84 * std::pow(errNorm, -0.2), 0.25, 2.5);
            h = std::clamp(h * scale, hMin, hMax);
        } else {
            const double scale = std::clamp(0.84 * std::pow(errNorm, -0.25), 0.1, 0.5);
            h = std::max(hMin, h * scale);
        }
    }
    return {pos, vel};
}

TrajectoryPrediction predictTrajectoryRK4(
    const Vec2& startPos, const Vec2& startVel, double startTimeS, double durationS,
    int steps, bool nBody, const ManeuverNode* maneuverNode,
    std::optional<BodyId> targetBodyId, bool targetStation
) {
    TrajectoryPrediction pred{};
    const int nSteps = std::clamp(steps, 16, 1200);
    const double dt = std::max(0.01, durationS / nSteps);
    pred.points.reserve(static_cast<std::size_t>(nSteps + 1));

    Vec2 pos = startPos;
    Vec2 vel = startVel;
    double t = startTimeS;
    bool nodeApplied = false;

    for (int i = 0; i <= nSteps; ++i) {
        const auto ephems = getAllBodiesAtTime(t);
        const BodyId dom = findDominantBody(pos, ephems);
        pred.points.push_back({pos, t, dom});

        if (targetStation) {
            const auto st = getStationStateAtTime(t);
            const double d = (pos - st.pos).length();
            if (!pred.closestTargetDistanceM.has_value() || d < pred.closestTargetDistanceM.value()) {
                pred.closestTargetDistanceM = d;
                pred.closestApproachTimeS = t;
            }
        } else if (targetBodyId.has_value()) {
            const double d = (pos - ephems[static_cast<std::size_t>(targetBodyId.value())].pos).length();
            if (!pred.closestTargetDistanceM.has_value() || d < pred.closestTargetDistanceM.value()) {
                pred.closestTargetDistanceM = d;
                pred.closestApproachTimeS = t;
            }
        }

        const auto& domBody = getBody(dom);
        if ((pos - ephems[static_cast<std::size_t>(dom)].pos).length() <= domBody.radiusM) {
            pred.impactBodyId = dom;
            break;
        }

        if (i == nSteps) break;

        if (maneuverNode && maneuverNode->active && !nodeApplied && t + dt >= maneuverNode->epochS) {
            const double preDt = std::max(0.0, maneuverNode->epochS - t);
            if (preDt > 1e-6) {
                const auto mid = integrateOrbitAdaptiveRKF45(pos, vel, t, preDt, nBody, dom, 1e-2);
                pos = mid.pos;
                vel = mid.vel;
                t += preDt;
            }
            const auto refEp = getBodyStateAtTime(maneuverNode->referenceBodyId, t);
            const Vec2 rv = vel - refEp.vel;
            const Vec2 rr = pos - refEp.pos;
            if (rv.length() > 1e-3 && rr.length() > 1e-3) {
                vel += rv.normalized() * maneuverNode->progradeMs + rr.normalized() * maneuverNode->radialMs;
            }
            nodeApplied = true;
            const double postDt = dt - preDt;
            if (postDt > 1e-6) {
                const auto next = integrateOrbitAdaptiveRKF45(pos, vel, t, postDt, nBody, dom, 1e-2);
                pos = next.pos;
                vel = next.vel;
                t += postDt;
            }
        } else {
            const auto next = integrateOrbitAdaptiveRKF45(pos, vel, t, dt, nBody, dom, 1e-2);
            pos = next.pos;
            vel = next.vel;
            t += dt;
        }
    }
    return pred;
}

}  // namespace orbital
