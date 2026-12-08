#include "PhysicsWorld.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <sstream>

namespace forgebox {

namespace {

struct ContactConstraint {
    int idxA{0};
    int idxB{0};
    Vec2 contactPt{};
    Vec2 normal{};  // From A to B
    double penetration{0.0};
    double friction{0.5};
    double restitution{0.15};
    double biasVel{0.0};
    double normalImpulseAcc{0.0};
    double tangentImpulseAcc{0.0};
};

bool collideCircleCircle(const RigidBody& a, const RigidBody& b, ContactConstraint& out) noexcept {
    const Vec2 d = b.pos - a.pos;
    const double rSum = a.radiusM + b.radiusM;
    const double distSq = d.lengthSq();
    if (distSq >= rSum * rSum) return false;
    const double dist = std::sqrt(distSq);
    out.normal = (dist > 1e-8) ? (d / dist) : Vec2{0.0, 1.0};
    out.penetration = rSum - dist;
    out.contactPt = a.pos + out.normal * (a.radiusM - 0.5 * out.penetration);
    return true;
}

// Circle (B) vs Oriented Box (A)
bool collideBoxCircle(const RigidBody& box, const RigidBody& circle, ContactConstraint& out) noexcept {
    const Vec2 localC = (circle.pos - box.pos).rotated(-box.angleRad);
    const double hx = 0.5 * box.widthM;
    const double hy = 0.5 * box.heightM;

    const double cx = std::clamp(localC.x, -hx, hx);
    const double cy = std::clamp(localC.y, -hy, hy);
    const Vec2 closest{cx, cy};
    const Vec2 diff = localC - closest;
    const double distSq = diff.lengthSq();
    if (distSq >= circle.radiusM * circle.radiusM) return false;

    Vec2 localNormal{};
    double pen = 0.0;
    if (distSq > 1e-10) {
        const double dist = std::sqrt(distSq);
        localNormal = diff / dist;
        pen = circle.radiusM - dist;
    } else {
        const double dx = hx - std::abs(localC.x);
        const double dy = hy - std::abs(localC.y);
        if (dx < dy) {
            localNormal = {localC.x >= 0.0 ? 1.0 : -1.0, 0.0};
            pen = circle.radiusM + dx;
        } else {
            localNormal = {0.0, localC.y >= 0.0 ? 1.0 : -1.0};
            pen = circle.radiusM + dy;
        }
    }

    out.normal = localNormal.rotated(box.angleRad);
    out.penetration = pen;
    out.contactPt = circle.pos - out.normal * circle.radiusM;
    return true;
}

// Oriented Box (A) vs Oriented Box (B) via 4-axis SAT emitting up to 2 manifold points
int collideBoxBoxManifold(const RigidBody& a, const RigidBody& b, ContactConstraint outManifold[2],
                          const ContactConstraint& baseTemplate) noexcept {
    const Vec2 ax{std::cos(a.angleRad), std::sin(a.angleRad)};
    const Vec2 ay{-ax.y, ax.x};
    const Vec2 bx{std::cos(b.angleRad), std::sin(b.angleRad)};
    const Vec2 by{-bx.y, bx.x};

    const double ahx = 0.5 * a.widthM, ahy = 0.5 * a.heightM;
    const double bhx = 0.5 * b.widthM, bhy = 0.5 * b.heightM;
    const Vec2 d = b.pos - a.pos;

    const Vec2 axes[4] = {ax, ay, bx, by};
    double minOverlap = 1e18;
    Vec2 bestAxis{};

    for (const auto& axis : axes) {
        const double projA = ahx * std::abs(axis.dot(ax)) + ahy * std::abs(axis.dot(ay));
        const double projB = bhx * std::abs(axis.dot(bx)) + bhy * std::abs(axis.dot(by));
        const double dist = std::abs(d.dot(axis));
        const double overlap = (projA + projB) - dist;
        if (overlap <= 0.0) return 0;
        if (overlap < minOverlap) {
            minOverlap = overlap;
            bestAxis = (d.dot(axis) >= 0.0) ? axis : -axis;
        }
    }

    const Vec2 bCorners[4] = {
        b.pos - bx * bhx - by * bhy,
        b.pos + bx * bhx - by * bhy,
        b.pos + bx * bhx + by * bhy,
        b.pos - bx * bhx + by * bhy
    };
    const Vec2 aCorners[4] = {
        a.pos - ax * ahx - ay * ahy,
        a.pos + ax * ahx - ay * ahy,
        a.pos + ax * ahx + ay * ahy,
        a.pos - ax * ahx + ay * ahy
    };

    Vec2 candidates[8]{};
    int candCount = 0;
    constexpr double kEps = 0.015;

    for (const auto& c : bCorners) {
        const Vec2 local = (c - a.pos).rotated(-a.angleRad);
        if (std::abs(local.x) <= ahx + kEps && std::abs(local.y) <= ahy + kEps) {
            candidates[candCount++] = c;
        }
    }
    for (const auto& c : aCorners) {
        const Vec2 local = (c - b.pos).rotated(-b.angleRad);
        if (std::abs(local.x) <= bhx + kEps && std::abs(local.y) <= bhy + kEps) {
            bool dup = false;
            for (int i = 0; i < candCount; ++i) {
                if ((candidates[i] - c).lengthSq() < 1e-4) {
                    dup = true;
                    break;
                }
            }
            if (!dup && candCount < 8) {
                candidates[candCount++] = c;
            }
        }
    }

    if (candCount == 0) {
        double bestScoreB = 1e18;
        Vec2 bestCornerB = bCorners[0];
        for (const auto& c : bCorners) {
            const double s = (c - a.pos).dot(bestAxis);
            if (s < bestScoreB) { bestScoreB = s; bestCornerB = c; }
        }
        candidates[candCount++] = bestCornerB;
    }

    if (candCount <= 2) {
        for (int i = 0; i < candCount; ++i) {
            outManifold[i] = baseTemplate;
            outManifold[i].normal = bestAxis;
            outManifold[i].penetration = minOverlap;
            outManifold[i].contactPt = candidates[i];
        }
        return candCount;
    }

    // Pick the 2 extreme points along the contact tangent for maximum rotational stability
    const Vec2 tangent{-bestAxis.y, bestAxis.x};
    int minIdx = 0, maxIdx = 0;
    double minProj = candidates[0].dot(tangent);
    double maxProj = minProj;
    for (int i = 1; i < candCount; ++i) {
        const double p = candidates[i].dot(tangent);
        if (p < minProj) { minProj = p; minIdx = i; }
        if (p > maxProj) { maxProj = p; maxIdx = i; }
    }

    outManifold[0] = baseTemplate;
    outManifold[0].normal = bestAxis;
    outManifold[0].penetration = minOverlap;
    outManifold[0].contactPt = candidates[minIdx];

    if (maxIdx != minIdx && (candidates[maxIdx] - candidates[minIdx]).lengthSq() > 1e-4) {
        outManifold[1] = baseTemplate;
        outManifold[1].normal = bestAxis;
        outManifold[1].penetration = minOverlap;
        outManifold[1].contactPt = candidates[maxIdx];
        return 2;
    }
    return 1;
}

bool areConnectedByWeldOrHinge(const std::vector<JointConstraint>& joints, int idA, int idB) noexcept {
    for (const auto& j : joints) {
        if (j.broken) continue;
        if ((j.bodyIdA == idA && j.bodyIdB == idB) || (j.bodyIdA == idB && j.bodyIdB == idA)) {
            if (j.type == JointType::Weld || j.type == JointType::Revolute || j.type == JointType::MotorAxle) {
                return true;
            }
        }
    }
    return false;
}

void applyImpulsePair(RigidBody& a, RigidBody& b, const Vec2& rA, const Vec2& rB, const Vec2& impulse) noexcept {
    if (!a.isStatic) {
        a.vel -= impulse * a.invMass;
        a.angularVelRadS -= rA.cross(impulse) * a.invInertia;
    }
    if (!b.isStatic) {
        b.vel += impulse * b.invMass;
        b.angularVelRadS += rB.cross(impulse) * b.invInertia;
    }
}

double effectiveMassAlongDir(const RigidBody& a, const RigidBody& b, const Vec2& rA, const Vec2& rB, const Vec2& dir) noexcept {
    const double rnA = rA.cross(dir);
    const double rnB = rB.cross(dir);
    const double k = a.invMass + b.invMass + a.invInertia * rnA * rnA + b.invInertia * rnB * rnB;
    return (k > 1e-10) ? (1.0 / k) : 0.0;
}

}  // namespace

void SandboxWorld::clearArena(ArenaId newArena) {
    arenaId = newArena;
    bodies.clear();
    joints.clear();
    sparks.clear();
    selectedBodyId = -1;
    selectedJointId = -1;
    activeSnapPreview = {};
    totalBrokenJoints = 0;
    simTimeS = 0.0;
    nextBodyId_ = 1;
    nextJointId_ = 1;

    if (arenaId == ArenaId::ZeroGBay) {
        gravity = {0.0, 0.0};
    } else {
        gravity = {0.0, -9.81};
    }

    // Build static machined concrete floor and arena obstacles
    auto addStaticSlab = [&](Vec2 pos, double w, double h, double ang = 0.0) {
        RigidBody b{};
        b.id = nextBodyId_++;
        b.partId = "arena_slab";
        b.shape = ShapeType::Box;
        b.material = MaterialId::Concrete;
        b.isStatic = true;
        b.pos = pos;
        b.prevPos = pos;
        b.angleRad = ang;
        b.prevAngleRad = ang;
        b.widthM = w;
        b.heightM = h;
        b.massKg = 0.0;
        b.invMass = 0.0;
        b.inertia = 0.0;
        b.invInertia = 0.0;
        b.friction = 0.85;
        b.restitution = 0.10;
        b.localSockets = {{0.0, h * 0.5}, {-w * 0.35, h * 0.5}, {w * 0.35, h * 0.5}};
        bodies.push_back(std::move(b));
    };

    // Main workshop floor slab at y = -0.5 (top surface at y = 0.0)
    addStaticSlab({0.0, -0.5}, 80.0, 1.0, 0.0);
    // Left and right arena boundary walls
    addStaticSlab({-38.0, 8.0}, 1.2, 18.0, 0.0);
    addStaticSlab({38.0, 8.0}, 1.2, 18.0, 0.0);

    if (arenaId == ArenaId::SuspensionRampCourse) {
        // 18-degree incline ramp and elevated landing deck
        addStaticSlab({6.5, 0.82}, 6.0, 0.5, 0.28);
        addStaticSlab({12.0, 1.50}, 6.0, 0.6, 0.0);
        // Speed bumps
        addStaticSlab({-4.5, 0.08}, 0.7, 0.22, 0.0);
        addStaticSlab({-2.5, 0.08}, 0.7, 0.22, 0.0);
    } else if (arenaId == ArenaId::DemolitionPit) {
        // Destructible target tower of oak & aluminum crates on the right side
        for (int row = 0; row < 3; ++row) {
            spawnPart("frame_alu", {9.0, 0.55 + row * 1.05}, 0.0, false);
            spawnPart("frame_alu", {10.5, 0.55 + row * 1.05}, 0.0, false);
        }
        spawnPart("plank_oak", {9.75, 3.85}, 0.0, false);
    }
}

int SandboxWorld::spawnPart(const std::string& partId, Vec2 pos, double angleRad, bool isStatic) {
    const auto* def = findPartDef(partId);
    if (!def) def = &getPartCatalog().front();

    const auto& mat = getMaterial(def->material);
    RigidBody b{};
    b.id = nextBodyId_++;
    b.partId = def->id;
    b.shape = def->shape;
    b.material = def->material;
    b.isStatic = isStatic;
    b.pos = pos;
    b.prevPos = pos;
    b.angleRad = normalizeAngle(angleRad);
    b.prevAngleRad = b.angleRad;
    b.widthM = def->widthM;
    b.heightM = def->heightM;
    b.radiusM = def->radiusM;
    b.friction = mat.friction;
    b.restitution = mat.restitution;
    b.actuator = def->actuator;
    b.channel = def->defaultChannel;
    b.actuatorPower = def->defaultPower;
    b.localSockets = def->sockets;

    const double area = (b.shape == ShapeType::Circle)
        ? (kPi * b.radiusM * b.radiusM)
        : (b.widthM * b.heightM);
    b.massKg = std::max(5.0, area * mat.densityKgM2);
    if (b.shape == ShapeType::Circle) {
        b.inertia = 0.5 * b.massKg * b.radiusM * b.radiusM;
    } else {
        b.inertia = (b.massKg * (b.widthM * b.widthM + b.heightM * b.heightM)) / 12.0;
    }

    if (b.isStatic) {
        b.invMass = 0.0;
        b.invInertia = 0.0;
    } else {
        b.invMass = 1.0 / b.massKg;
        b.invInertia = 1.0 / std::max(0.5, b.inertia);
    }

    const int assignedId = b.id;
    bodies.push_back(std::move(b));
    selectedBodyId = assignedId;
    return assignedId;
}

int SandboxWorld::createJoint(
    JointType type, int bodyA, int bodyB, Vec2 localA, Vec2 localB,
    SignalChannel channel, double breakThresholdNs
) {
    if (bodyA == bodyB) return -1;
    const auto* a = findBody(bodyA);
    const auto* b = findBody(bodyB);
    if (!a || !b) return -1;

    JointConstraint j{};
    j.id = nextJointId_++;
    j.type = type;
    j.bodyIdA = bodyA;
    j.bodyIdB = bodyB;
    j.localAnchorA = localA;
    j.localAnchorB = localB;
    j.refAngleRad = normalizeAngle(b->angleRad - a->angleRad);
    j.channel = channel;
    j.breakImpulseThresholdNs = std::max(100.0, breakThresholdNs);

    const Vec2 worldA = a->localToWorld(localA);
    const Vec2 worldB = b->localToWorld(localB);
    j.restLengthM = std::max(0.15, (worldB - worldA).length());

    if (type == JointType::MotorAxle) {
        if (j.channel == SignalChannel::None) j.channel = SignalChannel::Drive;
        j.motorTargetSpeedRadS = 14.0;
        j.maxMotorTorqueNm = (b->actuator == ActuatorType::WheelMotor && b->actuatorPower > 0.0)
            ? b->actuatorPower : 2800.0;
    } else if (type == JointType::HydraulicPiston) {
        if (j.channel == SignalChannel::None) j.channel = SignalChannel::ChannelB;
        j.pistonStrokeM = 1.25;
        j.pistonForceN = 16000.0;
    }

    const int assignedId = j.id;
    joints.push_back(std::move(j));
    selectedJointId = assignedId;
    return assignedId;
}

bool SandboxWorld::deleteBody(int bodyId) {
    auto it = std::find_if(bodies.begin(), bodies.end(), [&](const RigidBody& b) {
        return b.id == bodyId && !b.isStatic;
    });
    if (it == bodies.end()) return false;
    bodies.erase(it);

    joints.erase(std::remove_if(joints.begin(), joints.end(), [&](const JointConstraint& j) {
        return j.bodyIdA == bodyId || j.bodyIdB == bodyId;
    }), joints.end());

    if (selectedBodyId == bodyId) selectedBodyId = -1;
    return true;
}

bool SandboxWorld::deleteJoint(int jointId) {
    auto it = std::find_if(joints.begin(), joints.end(), [&](const JointConstraint& j) {
        return j.id == jointId;
    });
    if (it == joints.end()) return false;
    joints.erase(it);
    if (selectedJointId == jointId) selectedJointId = -1;
    return true;
}

RigidBody* SandboxWorld::findBody(int id) noexcept {
    for (auto& b : bodies) if (b.id == id) return &b;
    return nullptr;
}

const RigidBody* SandboxWorld::findBody(int id) const noexcept {
    for (const auto& b : bodies) if (b.id == id) return &b;
    return nullptr;
}

JointConstraint* SandboxWorld::findJoint(int id) noexcept {
    for (auto& j : joints) if (j.id == id) return &j;
    return nullptr;
}

const JointConstraint* SandboxWorld::findJoint(int id) const noexcept {
    for (const auto& j : joints) if (j.id == id) return &j;
    return nullptr;
}

int SandboxWorld::hitTestBody(Vec2 worldPt) const noexcept {
    for (auto it = bodies.rbegin(); it != bodies.rend(); ++it) {
        if (it->isStatic || it->destroyed) continue;
        if (it->shape == ShapeType::Circle) {
            if ((worldPt - it->pos).lengthSq() <= (it->radiusM + 0.12) * (it->radiusM + 0.12)) {
                return it->id;
            }
        } else {
            const Vec2 local = it->worldToLocal(worldPt);
            if (std::abs(local.x) <= 0.5 * it->widthM + 0.12 &&
                std::abs(local.y) <= 0.5 * it->heightM + 0.12) {
                return it->id;
            }
        }
    }
    return -1;
}

SnapCandidate SandboxWorld::findBestSocketSnap(int draggedBodyId, double snapRadiusM) const noexcept {
    SnapCandidate best{};
    const auto* dragged = findBody(draggedBodyId);
    if (!dragged || dragged->localSockets.empty()) return best;

    double bestDist = snapRadiusM;
    for (const auto& dSock : dragged->localSockets) {
        const Vec2 dWorld = dragged->localToWorld(dSock);
        for (const auto& other : bodies) {
            if (other.id == draggedBodyId || other.destroyed) continue;
            for (const auto& oSock : other.localSockets) {
                const Vec2 oWorld = other.localToWorld(oSock);
                const double dist = (oWorld - dWorld).length();
                if (dist < bestDist) {
                    bestDist = dist;
                    best.valid = true;
                    best.targetBodyId = other.id;
                    best.targetLocalSocket = oSock;
                    best.draggedLocalSocket = dSock;
                    best.worldSnapDelta = oWorld - dWorld;
                }
            }
        }
    }
    return best;
}

bool SandboxWorld::snapAndJoinBody(int draggedBodyId, JointType joinType) {
    const auto snap = findBestSocketSnap(draggedBodyId, 0.65);
    if (!snap.valid) return false;
    auto* dragged = findBody(draggedBodyId);
    if (!dragged) return false;

    dragged->pos += snap.worldSnapDelta;
    dragged->prevPos = dragged->pos;

    JointType actualType = joinType;
    if (dragged->actuator == ActuatorType::WheelMotor && joinType == JointType::Weld) {
        actualType = JointType::MotorAxle;
    }
    createJoint(actualType, snap.targetBodyId, draggedBodyId, snap.targetLocalSocket, snap.draggedLocalSocket,
                dragged->channel, 12000.0);
    activeSnapPreview = {};
    return true;
}

void SandboxWorld::triggerDetonation(int explosiveBodyId) {
    auto* centerBody = findBody(explosiveBodyId);
    if (!centerBody || centerBody->destroyed) return;
    const Vec2 blastPos = centerBody->pos;
    const double blastImpulse = std::max(6000.0, centerBody->actuatorPower);
    const double blastRadius = 6.5;

    centerBody->destroyed = true;

    // Emit radial explosion sparks
    for (int i = 0; i < 28; ++i) {
        const double ang = (static_cast<double>(i) / 28.0) * kTwoPi;
        const double spd = 4.5 + (i % 4) * 2.2;
        sparks.push_back({blastPos, {std::cos(ang) * spd, std::sin(ang) * spd}, 1.0f, 0.55f, 0.15f, 0.65});
    }

    // Apply radial blast impulse and sever nearby weak joints
    for (auto& b : bodies) {
        if (b.id == explosiveBodyId || b.isStatic || b.destroyed) continue;
        const Vec2 d = b.pos - blastPos;
        const double r = d.length();
        if (r < blastRadius) {
            const Vec2 dir = (r > 1e-4) ? (d / r) : Vec2{0.0, 1.0};
            const double falloff = (1.0 - r / blastRadius);
            const Vec2 imp = dir * (blastImpulse * falloff * falloff);
            b.vel += imp * b.invMass;
            b.angularVelRadS += (falloff * 2.5) * ((b.id % 2 == 0) ? 1.0 : -1.0);
        }
    }

    for (auto& j : joints) {
        if (j.broken) continue;
        if (j.bodyIdA == explosiveBodyId || j.bodyIdB == explosiveBodyId) {
            j.broken = true;
            ++totalBrokenJoints;
            continue;
        }
        const auto* a = findBody(j.bodyIdA);
        if (a && (a->localToWorld(j.localAnchorA) - blastPos).length() < 2.4) {
            j.broken = true;
            ++totalBrokenJoints;
        }
    }
}

void SandboxWorld::stepSubstep(double dt) {
    if (dt <= 0.0) return;
    simTimeS += dt;

    // 1. Update visual sparks
    for (auto it = sparks.begin(); it != sparks.end(); ) {
        it->ttlS -= dt;
        if (it->ttlS <= 0.0) {
            it = sparks.erase(it);
        } else {
            it->vel += gravity * (0.35 * dt);
            it->pos += it->vel * dt;
            ++it;
        }
    }

    // 2. Evaluate optical proximity sensors first so they can feed Channel C
    bool anySensorSignal = false;
    for (auto& s : bodies) {
        s.sensorTriggered = false;
        if (s.destroyed || s.actuator != ActuatorType::ProximitySensor) continue;
        const Vec2 beamDir{std::cos(s.angleRad), std::sin(s.angleRad)};
        const double maxRange = std::max(1.0, s.actuatorPower);
        for (const auto& other : bodies) {
            if (other.id == s.id || other.destroyed || other.partId == "arena_slab") continue;
            const Vec2 rel = other.pos - s.pos;
            const double along = rel.dot(beamDir);
            const double perp = std::abs(rel.cross(beamDir));
            if (along > 0.2 && along <= maxRange && perp < 0.85) {
                s.sensorTriggered = true;
                anySensorSignal = true;
                break;
            }
        }
    }

    // 3. Integrate external forces (gravity, rocket thrusters, electromagnets, explosive triggers)
    std::vector<int> pendingDetonations;
    for (auto& b : bodies) {
        if (b.destroyed) continue;
        b.prevPos = b.pos;
        b.prevAngleRad = b.angleRad;

        const double sig = controls.evaluateChannel(b.channel, anySensorSignal);
        b.actuatorActive = std::abs(sig) > 0.05;

        Vec2 force = b.isStatic ? Vec2{0.0, 0.0} : (gravity * b.massKg);

        if (b.actuator == ActuatorType::RocketThruster && b.actuatorActive && !b.isStatic) {
            const Vec2 thrustDir{std::cos(b.angleRad), std::sin(b.angleRad)};
            force += thrustDir * (b.actuatorPower * std::abs(sig));
        } else if (b.actuator == ActuatorType::Electromagnet && b.actuatorActive) {
            for (auto& other : bodies) {
                if (other.id == b.id || other.isStatic || other.destroyed) continue;
                if (other.material != MaterialId::Steel && other.material != MaterialId::CastIron) continue;
                const Vec2 d = b.pos - other.pos;
                const double distSq = d.lengthSq();
                if (distSq > 0.04 && distSq < 16.0) {
                    const Vec2 pull = d.normalized() * (b.actuatorPower / std::max(0.35, distSq));
                    other.vel += (pull * other.invMass) * dt;
                    if (!b.isStatic) {
                        force -= pull;
                    }
                }
            }
        } else if (b.actuator == ActuatorType::ExplosiveCharge && b.actuatorActive) {
            pendingDetonations.push_back(b.id);
        }

        if (!b.isStatic) {
            b.vel += (force * b.invMass) * dt;
            // Mild linear and angular air damping for numerical stability
            b.vel *= std::max(0.0, 1.0 - 0.08 * dt);
            b.angularVelRadS *= std::max(0.0, 1.0 - 0.14 * dt);
        }
    }

    for (int expId : pendingDetonations) {
        triggerDetonation(expId);
    }

    // 4. Apply continuous spring-damper and hydraulic piston forces prior to velocity constraint solver
    for (auto& j : joints) {
        if (j.broken) continue;
        auto* a = findBody(j.bodyIdA);
        auto* b = findBody(j.bodyIdB);
        if (!a || !b || a->destroyed || b->destroyed) {
            j.broken = true;
            continue;
        }

        if (j.type == JointType::SuspensionSpring || j.type == JointType::HydraulicPiston) {
            const Vec2 rA = j.localAnchorA.rotated(a->angleRad);
            const Vec2 rB = j.localAnchorB.rotated(b->angleRad);
            const Vec2 pA = a->pos + rA;
            const Vec2 pB = b->pos + rB;
            const Vec2 delta = pB - pA;
            const double len = delta.length();
            const Vec2 dir = (len > 1e-6) ? (delta / len) : Vec2{0.0, 1.0};

            double targetLen = j.restLengthM;
            double kStiff = j.springStiffnessNPerM;
            double kDamp = j.springDampingNsPerM;

            if (j.type == JointType::HydraulicPiston) {
                const double sig = controls.evaluateChannel(j.channel, anySensorSignal);
                targetLen = j.restLengthM + std::clamp(sig, -1.0, 1.0) * j.pistonStrokeM;
                kStiff = 48000.0;
                kDamp = 3600.0;
            }

            const Vec2 vA = a->vel + crossScalarVec(a->angularVelRadS, rA);
            const Vec2 vB = b->vel + crossScalarVec(b->angularVelRadS, rB);
            const double relVel = (vB - vA).dot(dir);
            double forceMag = -kStiff * (len - targetLen) - kDamp * relVel;
            if (j.type == JointType::HydraulicPiston) {
                forceMag = std::clamp(forceMag, -j.pistonForceN, j.pistonForceN);
            }

            const Vec2 imp = dir * (forceMag * dt);
            applyImpulsePair(*a, *b, rA, rB, imp);
            j.currentImpulseNs = std::abs(forceMag * dt);
            j.stressRatio = std::clamp(j.currentImpulseNs / j.breakImpulseThresholdNs, 0.0, 1.5);
        }
    }

    // 5. Broadphase & Narrowphase Collision Detection
    std::vector<ContactConstraint> contacts;
    contacts.reserve(bodies.size() * 3);
    const std::size_t n = bodies.size();
    for (std::size_t i = 0; i < n; ++i) {
        const auto& a = bodies[i];
        if (a.destroyed) continue;
        const AABB2D boxA = a.computeAABB();
        for (std::size_t k = i + 1; k < n; ++k) {
            const auto& b = bodies[k];
            if (b.destroyed || (a.isStatic && b.isStatic)) continue;
            if (areConnectedByWeldOrHinge(joints, a.id, b.id)) continue;
            if (!boxA.overlaps(b.computeAABB())) continue;

            ContactConstraint baseC{};
            baseC.idxA = static_cast<int>(i);
            baseC.idxB = static_cast<int>(k);
            baseC.friction = std::sqrt(a.friction * b.friction);
            baseC.restitution = std::max(a.restitution, b.restitution);

            ContactConstraint manifold[2]{};
            int count = 0;
            if (a.shape == ShapeType::Circle && b.shape == ShapeType::Circle) {
                manifold[0] = baseC;
                if (collideCircleCircle(a, b, manifold[0])) count = 1;
            } else if (a.shape == ShapeType::Box && b.shape == ShapeType::Circle) {
                manifold[0] = baseC;
                if (collideBoxCircle(a, b, manifold[0])) count = 1;
            } else if (a.shape == ShapeType::Circle && b.shape == ShapeType::Box) {
                manifold[0] = baseC;
                if (collideBoxCircle(b, a, manifold[0])) {
                    manifold[0].normal = -manifold[0].normal;
                    count = 1;
                }
            } else {
                count = collideBoxBoxManifold(a, b, manifold, baseC);
            }

            for (int m = 0; m < count; ++m) {
                auto& c = manifold[m];
                const Vec2 rA = c.contactPt - a.pos;
                const Vec2 rB = c.contactPt - b.pos;
                const Vec2 vRel = (b.vel + crossScalarVec(b.angularVelRadS, rB)) -
                                  (a.vel + crossScalarVec(a.angularVelRadS, rA));
                const double vn = vRel.dot(c.normal);
                const double slop = 0.002;
                const double baumgarte = (0.20 / dt) * std::max(0.0, c.penetration - slop);
                const double bounce = (vn < -1.2) ? (-c.restitution * vn) : 0.0;
                c.biasVel = std::max(baumgarte, bounce);
                contacts.push_back(c);
            }
        }
    }

    // Reset impulse accumulators on rigid joints for this substep
    for (auto& j : joints) {
        if (j.type != JointType::SuspensionSpring && j.type != JointType::HydraulicPiston) {
            j.currentImpulseNs = 0.0;
        }
    }

    // 6. Iterative Sequential Impulse Solver (10 velocity + constraint iterations)
    constexpr int kSolverIterations = 10;
    for (int iter = 0; iter < kSolverIterations; ++iter) {
        // 6a. Solve Contact Constraints with accumulated impulse clamping
        for (auto& c : contacts) {
            auto& a = bodies[static_cast<std::size_t>(c.idxA)];
            auto& b = bodies[static_cast<std::size_t>(c.idxB)];
            const Vec2 rA = c.contactPt - a.pos;
            const Vec2 rB = c.contactPt - b.pos;

            const Vec2 vRel = (b.vel + crossScalarVec(b.angularVelRadS, rB)) -
                              (a.vel + crossScalarVec(a.angularVelRadS, rA));
            const double vn = vRel.dot(c.normal);
            const double mN = effectiveMassAlongDir(a, b, rA, rB, c.normal);
            double dJn = mN * (c.biasVel - vn);
            const double newJn = std::max(0.0, c.normalImpulseAcc + dJn);
            dJn = newJn - c.normalImpulseAcc;
            c.normalImpulseAcc = newJn;
            if (std::abs(dJn) > 0.0) {
                applyImpulsePair(a, b, rA, rB, c.normal * dJn);
            }

            // Coulomb Friction Impulse clamped to accumulated normal load
            const Vec2 tangent{-c.normal.y, c.normal.x};
            const Vec2 vRelAfter = (b.vel + crossScalarVec(b.angularVelRadS, rB)) -
                                   (a.vel + crossScalarVec(a.angularVelRadS, rA));
            const double vt = vRelAfter.dot(tangent);
            const double mT = effectiveMassAlongDir(a, b, rA, rB, tangent);
            double dJt = -vt * mT;
            const double maxJt = c.friction * c.normalImpulseAcc;
            const double newJt = std::clamp(c.tangentImpulseAcc + dJt, -maxJt, maxJt);
            dJt = newJt - c.tangentImpulseAcc;
            c.tangentImpulseAcc = newJt;
            if (std::abs(dJt) > 0.0) {
                applyImpulsePair(a, b, rA, rB, tangent * dJt);
            }
        }

        // 6b. Solve Joint Constraints (Weld, Revolute, MotorAxle, DistanceRope)
        for (auto& j : joints) {
            if (j.broken) continue;
            auto* a = findBody(j.bodyIdA);
            auto* b = findBody(j.bodyIdB);
            if (!a || !b) continue;

            const Vec2 rA = j.localAnchorA.rotated(a->angleRad);
            const Vec2 rB = j.localAnchorB.rotated(b->angleRad);
            const Vec2 pA = a->pos + rA;
            const Vec2 pB = b->pos + rB;

            if (j.type == JointType::DistanceRope) {
                const Vec2 d = pB - pA;
                const double len = d.length();
                if (len > j.restLengthM && len > 1e-6) {
                    const Vec2 dir = d / len;
                    const Vec2 vRel = (b->vel + crossScalarVec(b->angularVelRadS, rB)) -
                                      (a->vel + crossScalarVec(a->angularVelRadS, rA));
                    const double bias = (0.28 / dt) * (len - j.restLengthM);
                    const double mDir = effectiveMassAlongDir(*a, *b, rA, rB, dir);
                    const double impMag = (-vRel.dot(dir) - bias) * mDir;
                    applyImpulsePair(*a, *b, rA, rB, dir * impMag);
                    j.currentImpulseNs += std::abs(impMag);
                }
                continue;
            }

            if (j.type == JointType::Weld || j.type == JointType::Revolute || j.type == JointType::MotorAxle) {
                // Point-to-point positional lock along X and Y axes
                const Vec2 posErr = pB - pA;
                const Vec2 vRel = (b->vel + crossScalarVec(b->angularVelRadS, rB)) -
                                  (a->vel + crossScalarVec(a->angularVelRadS, rA));
                const Vec2 bias = posErr * (0.32 / dt);

                const Vec2 xAxis{1.0, 0.0};
                const double mx = effectiveMassAlongDir(*a, *b, rA, rB, xAxis);
                const double ix = (-(vRel.x + bias.x)) * mx;
                applyImpulsePair(*a, *b, rA, rB, xAxis * ix);

                const Vec2 vRelY = (b->vel + crossScalarVec(b->angularVelRadS, rB)) -
                                   (a->vel + crossScalarVec(a->angularVelRadS, rA));
                const Vec2 yAxis{0.0, 1.0};
                const double my = effectiveMassAlongDir(*a, *b, rA, rB, yAxis);
                const double iy = (-(vRelY.y + bias.y)) * my;
                applyImpulsePair(*a, *b, rA, rB, yAxis * iy);

                j.currentImpulseNs += std::hypot(ix, iy);

                const double invRotSum = a->invInertia + b->invInertia;
                if (invRotSum > 1e-10) {
                    if (j.type == JointType::Weld) {
                        const double angErr = normalizeAngle((b->angleRad - a->angleRad) - j.refAngleRad);
                        const double wErr = (b->angularVelRadS - a->angularVelRadS) + (0.35 / dt) * angErr;
                        const double rotImp = -wErr / invRotSum;
                        if (!a->isStatic) a->angularVelRadS -= rotImp * a->invInertia;
                        if (!b->isStatic) b->angularVelRadS += rotImp * b->invInertia;
                        j.currentImpulseNs += std::abs(rotImp) * 1.4;
                    } else if (j.type == JointType::MotorAxle) {
                        const double sig = controls.evaluateChannel(j.channel, anySensorSignal);
                        if (std::abs(sig) > 0.02) {
                            // Positive drive rolls right (+X) via clockwise angular velocity (-Z)
                            const double targetW = -sig * j.motorTargetSpeedRadS;
                            const double wErr = (b->angularVelRadS - a->angularVelRadS) - targetW;
                            const double maxImp = (j.maxMotorTorqueNm * dt) / kSolverIterations;
                            const double rotImp = std::clamp(-wErr / invRotSum, -maxImp, maxImp);
                            if (!a->isStatic) a->angularVelRadS -= rotImp * a->invInertia;
                            if (!b->isStatic) b->angularVelRadS += rotImp * b->invInertia;
                        }
                    }
                }
            }
        }
    }

    // 7. Check destructible joint stress limits & fracture overloaded joints with sparks
    for (auto& j : joints) {
        if (j.broken) continue;
        j.stressRatio = std::clamp(j.currentImpulseNs / j.breakImpulseThresholdNs, 0.0, 1.5);
        if (j.currentImpulseNs > j.breakImpulseThresholdNs) {
            j.broken = true;
            ++totalBrokenJoints;
            if (const auto* a = findBody(j.bodyIdA)) {
                const Vec2 breakPt = a->localToWorld(j.localAnchorA);
                for (int s = 0; s < 10; ++s) {
                    const double ang = (static_cast<double>(s) / 10.0) * kTwoPi;
                    sparks.push_back({breakPt, {std::cos(ang) * 3.5, std::sin(ang) * 3.5}, 1.0f, 0.82f, 0.30f, 0.45});
                }
            }
        }
    }

    // 8. Integrate positions and angles
    for (auto& b : bodies) {
        if (b.isStatic || b.destroyed) continue;
        b.pos += b.vel * dt;
        b.angleRad = normalizeAngle(b.angleRad + b.angularVelRadS * dt);
    }
}

double SandboxWorld::advanceFrame(double frameDtS) {
    const auto t0 = std::chrono::steady_clock::now();
    const double clampedDt = std::clamp(frameDtS, 0.001, 0.05);
    const double effectiveScale = isPlaying ? std::clamp(timeScale, 0.0, 2.0) : 0.0;

    if (effectiveScale <= 1e-4) {
        for (auto& b : bodies) {
            b.prevPos = b.pos;
            b.prevAngleRad = b.angleRad;
        }
        interpolationAlpha = 1.0;
        return 0.0;
    }

    constexpr double kFixedSubstep = 1.0 / 120.0;
    accumulatorS += clampedDt * effectiveScale;
    int steps = 0;
    while (accumulatorS >= kFixedSubstep && steps < 16) {
        stepSubstep(kFixedSubstep);
        accumulatorS -= kFixedSubstep;
        ++steps;
    }
    if (steps == 16) accumulatorS = 0.0;
    interpolationAlpha = std::clamp(accumulatorS / kFixedSubstep, 0.0, 1.0);

    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

WorkshopTelemetry SandboxWorld::buildTelemetry(double fps, double physicsMs) const noexcept {
    WorkshopTelemetry t{};
    t.simTimeS = simTimeS;
    t.timeScale = isPlaying ? timeScale : 0.0;
    t.isPlaying = isPlaying;
    t.arenaId = arenaId;
    t.gravityY = gravity.y;
    t.brokenJointsCount = totalBrokenJoints;
    t.selectedBodyId = selectedBodyId;
    t.selectedJointId = selectedJointId;
    t.fps = fps;
    t.physicsStepMs = physicsMs;

    for (const auto& b : bodies) {
        if (b.isStatic || b.destroyed) continue;
        ++t.bodyCount;
        t.totalContraptionMassKg += b.massKg;
        t.maxBodySpeedMs = std::max(t.maxBodySpeedMs, b.vel.length());
    }
    for (const auto& j : joints) {
        if (j.broken) continue;
        ++t.jointCount;
        t.maxJointStressRatio = std::max(t.maxJointStressRatio, j.stressRatio);
    }
    return t;
}

void SandboxWorld::capturePreTestSnapshot() {
    preTestSnapshot_ = serializeBlueprint();
}

bool SandboxWorld::restorePreTestSnapshot() {
    if (preTestSnapshot_.empty()) return false;
    const bool ok = deserializeBlueprint(preTestSnapshot_);
    isPlaying = false;
    timeScale = 0.0;
    return ok;
}

void SandboxWorld::pushUndoSnapshot() {
    undoStack_.push_back(serializeBlueprint());
    if (undoStack_.size() > 24) undoStack_.erase(undoStack_.begin());
    redoStack_.clear();
}

bool SandboxWorld::undo() {
    if (undoStack_.empty()) return false;
    redoStack_.push_back(serializeBlueprint());
    const std::string prev = undoStack_.back();
    undoStack_.pop_back();
    return deserializeBlueprint(prev);
}

bool SandboxWorld::redo() {
    if (redoStack_.empty()) return false;
    undoStack_.push_back(serializeBlueprint());
    const std::string next = redoStack_.back();
    redoStack_.pop_back();
    return deserializeBlueprint(next);
}

void SandboxWorld::loadStarterContraption(int presetIndex) {
    if (presetIndex == 0) {
        // Starter 0: All-Terrain Motorized Rover with Rocket Booster
        clearArena(ArenaId::SuspensionRampCourse);
        const int chassis = spawnPart("beam_steel_long", {-6.0, 1.15}, 0.0);
        const int cab = spawnPart("frame_alu", {-6.3, 1.80}, 0.0);
        const int booster = spawnPart("thruster_rocket", {-7.45, 1.50}, 0.0);
        const int wheelRear = spawnPart("wheel_drive", {-7.25, 0.65}, 0.0);
        const int wheelFront = spawnPart("wheel_drive", {-4.75, 0.65}, 0.0);

        createJoint(JointType::Weld, chassis, cab, {-0.3, 0.18}, {0.0, -0.45});
        createJoint(JointType::Weld, chassis, booster, {-1.35, 0.18}, {0.0, -0.15});
        createJoint(JointType::MotorAxle, chassis, wheelRear, {-1.25, -0.50}, {0.0, 0.0}, SignalChannel::Drive);
        createJoint(JointType::MotorAxle, chassis, wheelFront, {1.25, -0.50}, {0.0, 0.0}, SignalChannel::Drive);
    } else if (presetIndex == 1) {
        // Starter 1: Counterweight & Hydraulic Catapult
        clearArena(ArenaId::DemolitionPit);
        const int base = spawnPart("beam_steel_long", {-6.0, 0.35}, 0.0);
        const int mast = spawnPart("frame_alu", {-6.0, 1.15}, 0.0);
        const int arm = spawnPart("beam_steel_long", {-6.0, 1.95}, -0.15);
        const int payload = spawnPart("boulder_payload", {-7.3, 2.40}, 0.0);

        createJoint(JointType::Weld, base, mast, {0.0, 0.18}, {0.0, -0.48});
        createJoint(JointType::Revolute, mast, arm, {0.0, 0.45}, {0.0, 0.0});
        createJoint(JointType::HydraulicPiston, base, arm, {1.25, 0.18}, {1.25, 0.0}, SignalChannel::ChannelA);
        (void)payload;
    } else if (presetIndex == 2) {
        // Starter 2: Hydraulic Crane & Electromagnet Hoist
        clearArena(ArenaId::FlatProvingGround);
        const int chassis = spawnPart("beam_steel_long", {-3.0, 1.15}, 0.0);
        const int wL = spawnPart("wheel_heavy", {-4.35, 0.78}, 0.0);
        const int wR = spawnPart("wheel_heavy", {-1.65, 0.78}, 0.0);
        const int boom = spawnPart("beam_steel_long", {-1.8, 2.35}, 0.45);
        const int mag = spawnPart("magnet_lifter", {-0.45, 2.10}, 0.0);
        const int crate = spawnPart("ballast_iron", {0.0, 0.50}, 0.0);

        createJoint(JointType::MotorAxle, chassis, wL, {-1.35, -0.37}, {0.0, 0.0}, SignalChannel::Drive);
        createJoint(JointType::MotorAxle, chassis, wR, {1.35, -0.37}, {0.0, 0.0}, SignalChannel::Drive);
        createJoint(JointType::Revolute, chassis, boom, {-0.8, 0.18}, {-1.35, 0.0});
        createJoint(JointType::HydraulicPiston, chassis, boom, {0.8, 0.18}, {0.2, 0.0}, SignalChannel::ChannelA);
        createJoint(JointType::DistanceRope, boom, mag, {1.35, 0.0}, {0.0, 0.18}, SignalChannel::None);
        (void)crate;
    } else {
        // Starter 3: Twin-Booster Rocket Sled with Proximity Detonator
        clearArena(ArenaId::DemolitionPit);
        const int sled = spawnPart("beam_steel_long", {-8.0, 0.95}, 0.0);
        const int wL = spawnPart("wheel_drive", {-9.25, 0.60}, 0.0);
        const int wR = spawnPart("wheel_drive", {-6.75, 0.60}, 0.0);
        const int thr1 = spawnPart("thruster_rocket", {-9.35, 1.35}, 0.0);
        const int thr2 = spawnPart("thruster_rocket", {-9.35, 1.80}, 0.0);
        const int bomb = spawnPart("explosive_canister", {-6.65, 1.40}, 0.0);

        createJoint(JointType::MotorAxle, sled, wL, {-1.25, -0.35}, {0.0, 0.0}, SignalChannel::Drive);
        createJoint(JointType::MotorAxle, sled, wR, {1.25, -0.35}, {0.0, 0.0}, SignalChannel::Drive);
        createJoint(JointType::Weld, sled, thr1, {-1.35, 0.18}, {0.0, -0.18});
        createJoint(JointType::Weld, thr1, thr2, {0.0, 0.18}, {0.0, -0.18});
        createJoint(JointType::Weld, sled, bomb, {1.35, 0.18}, {0.0, -0.30});
    }
    capturePreTestSnapshot();
}

std::string SandboxWorld::serializeBlueprint() const {
    std::ostringstream os;
    os.precision(17);
    os << "FORGEBOX_BP_V1\n";
    os << static_cast<int>(arenaId) << " " << gravity.x << " " << gravity.y << "\n";

    std::vector<const RigidBody*> dynBodies;
    for (const auto& b : bodies) {
        if (!b.isStatic && !b.destroyed) dynBodies.push_back(&b);
    }
    os << dynBodies.size() << "\n";
    for (const auto* b : dynBodies) {
        os << b->id << " " << b->partId << " "
           << b->pos.x << " " << b->pos.y << " "
           << b->vel.x << " " << b->vel.y << " "
           << b->angleRad << " " << b->angularVelRadS << " "
           << static_cast<int>(b->channel) << " " << b->actuatorPower << "\n";
    }

    std::vector<const JointConstraint*> activeJoints;
    for (const auto& j : joints) {
        if (!j.broken) activeJoints.push_back(&j);
    }
    os << activeJoints.size() << "\n";
    for (const auto* j : activeJoints) {
        os << j->id << " " << static_cast<int>(j->type) << " "
           << j->bodyIdA << " " << j->bodyIdB << " "
           << j->localAnchorA.x << " " << j->localAnchorA.y << " "
           << j->localAnchorB.x << " " << j->localAnchorB.y << " "
           << j->refAngleRad << " " << static_cast<int>(j->channel) << " "
           << j->motorTargetSpeedRadS << " " << j->maxMotorTorqueNm << " "
           << j->restLengthM << " " << j->pistonStrokeM << " " << j->pistonForceN << " "
           << j->springStiffnessNPerM << " " << j->springDampingNsPerM << " "
           << j->breakImpulseThresholdNs << "\n";
    }
    return os.str();
}

bool SandboxWorld::deserializeBlueprint(const std::string& data) {
    std::istringstream is(data);
    std::string magic;
    if (!(is >> magic) || magic != "FORGEBOX_BP_V1") return false;

    int aId = 0;
    Vec2 grav{};
    if (!(is >> aId >> grav.x >> grav.y)) return false;

    clearArena(static_cast<ArenaId>(aId));
    // Remove demolition target blocks spawned by clearArena so deserialized state is exact
    bodies.erase(std::remove_if(bodies.begin(), bodies.end(), [](const RigidBody& b) {
        return !b.isStatic;
    }), bodies.end());
    gravity = grav;

    std::size_t numBodies = 0;
    if (!(is >> numBodies) || numBodies > 512) return false;
    int maxBodyId = nextBodyId_;

    for (std::size_t i = 0; i < numBodies; ++i) {
        int id = 0, ch = 0;
        std::string partId;
        Vec2 pos{}, vel{};
        double ang = 0.0, angVel = 0.0, power = 0.0;
        if (!(is >> id >> partId >> pos.x >> pos.y >> vel.x >> vel.y >> ang >> angVel >> ch >> power)) {
            return false;
        }
        const int spawnedId = spawnPart(partId, pos, ang, false);
        auto* b = findBody(spawnedId);
        if (b) {
            b->id = id;
            b->vel = vel;
            b->angularVelRadS = angVel;
            b->channel = static_cast<SignalChannel>(ch);
            b->actuatorPower = power;
        }
        maxBodyId = std::max(maxBodyId, id + 1);
    }
    nextBodyId_ = maxBodyId;

    std::size_t numJoints = 0;
    if (!(is >> numJoints) || numJoints > 1024) return false;
    int maxJointId = 1;
    joints.clear();
    for (std::size_t i = 0; i < numJoints; ++i) {
        JointConstraint j{};
        int typeInt = 0, chInt = 0;
        if (!(is >> j.id >> typeInt >> j.bodyIdA >> j.bodyIdB
                 >> j.localAnchorA.x >> j.localAnchorA.y
                 >> j.localAnchorB.x >> j.localAnchorB.y
                 >> j.refAngleRad >> chInt
                 >> j.motorTargetSpeedRadS >> j.maxMotorTorqueNm
                 >> j.restLengthM >> j.pistonStrokeM >> j.pistonForceN
                 >> j.springStiffnessNPerM >> j.springDampingNsPerM
                 >> j.breakImpulseThresholdNs)) {
            return false;
        }
        j.type = static_cast<JointType>(typeInt);
        j.channel = static_cast<SignalChannel>(chInt);
        maxJointId = std::max(maxJointId, j.id + 1);
        joints.push_back(std::move(j));
    }
    nextJointId_ = maxJointId;
    return true;
}

}  // namespace forgebox
