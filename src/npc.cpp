// npc.cpp - stray dogs: patrol porches, bark, flee from the cat.
#include "npc.h"
#include "world.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace catops {

namespace {
const glm::vec3 DOG_COLOR = glm::vec3(0.45f, 0.32f, 0.18f);   // tan/brown
const glm::vec3 DOG_NOSE  = glm::vec3(0.12f, 0.08f, 0.06f);
glm::vec4 vec3ToColor(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
} // namespace

// ============================================================================
// Procedural dog model: ellipsoid body on top of cylinders legs, ellipsoid head,
// wagging tail, triangular ears.  Scale S = 1.5 gives a ~0.5m shoulder height.
// ============================================================================
void buildDogMesh(MeshBuilder& mb, const glm::vec3& pos, float yaw,
                  float gaitPhase, float tailAngle, const glm::vec4& color, int mat) {
    const float S = 1.5f;   // overall scale (dog ~50cm at shoulder)

    // Rotation matrix for the dog's yaw (about local Y).
    glm::mat4 rotY = glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0));

    // Transform a local point by rotation.
    auto xf = [&](glm::vec3 p) -> glm::vec3 {
        glm::vec4 v = rotY * glm::vec4(p, 1.0f);
        return glm::vec3(v.x, v.y, v.z);
    };

    // ---- Body: ellipsoid sitting on top of legs -----------------------------
    // Legs attach at y=0.  Body bottom must be at or below y=0 to connect.
    // Body Y-radius = 0.13*S; centre at y = 0.13*S → bottom at y = 0.
    {
        const float bodyY = 0.13f * S;    // body centre = Y-radius → bottom at y=0
        glm::vec3 center = xf(glm::vec3(0, bodyY, 0));
        // Ellipsoid: wider along Z (dog length), narrower along X (thickness).
        mb.ellipsoid(glm::translate(glm::mat4(1.0f), pos + center),
                     glm::vec3(0.14f, 0.13f, 0.22f) * S, color, MAT_FUR, 10, 8);
    }

    // ---- Head: ellipsoid attached to front of body --------------------------
    {
        const float headY = 0.24f * S;    // head centre above feet
        glm::vec3 headLocal = glm::vec3(0, headY, 0.24f * S);
        glm::vec3 headCenter = xf(headLocal);
        // Head sits slightly overlapping body front.
        mb.ellipsoid(glm::translate(glm::mat4(1.0f), pos + headCenter),
                     glm::vec3(0.08f, 0.08f, 0.1f) * S, color, MAT_FUR, 10, 8);
        // Nose: small ellipsoid at tip of snout.
        glm::vec3 noseLocal = glm::vec3(0, headY - 0.01f * S, 0.30f * S);
        mb.ellipsoid(glm::translate(glm::mat4(1.0f), pos + xf(noseLocal)),
                     glm::vec3(0.03f, 0.03f, 0.04f) * S, vec3ToColor(DOG_NOSE), MAT_FLAT);
    }

    // ---- Ears: two small flat pyramids on top of head -----------------------
    {
        const float earY = 0.30f * S;
        glm::vec3 tipL = xf(glm::vec3( 0.05f * S, earY,  0.20f * S));
        glm::vec3 tipR = xf(glm::vec3(-0.05f * S, earY,  0.20f * S));
        glm::vec3 tipT = xf(glm::vec3(0, earY + 0.04f * S, 0.24f * S));
        mb.triangle(pos + tipL, pos + tipT, pos + tipR, color, mat);

        glm::vec3 tipL2 = xf(glm::vec3(-0.05f * S, earY,  0.20f * S));
        glm::vec3 tipR2 = xf(glm::vec3(-0.02f * S, earY,  0.20f * S));
        glm::vec3 tipT2 = xf(glm::vec3(0, earY + 0.04f * S, 0.20f * S));
        mb.triangle(pos + tipL2, pos + tipT2, pos + tipR2, color, mat);
    }

    // ---- Legs: 4 cylinders with gait animation ------------------------------
    // Each leg attaches at the bottom of the body ellipsoid (y ≈ 0).
    // Legs go from y=0 (shoulder) to y=-0.18*S (feet).
    {
        const float legLen = 0.18f * S;
        auto legLift = [S](float phase) -> float {
            return sinf(phase) * 0.025f * S;   // small lift during stride
        };
        auto leg = [&](float bx, float bz, float lift) {
            // Transform leg base position by yaw rotation.
            glm::vec3 base = rotY * glm::vec4(bx, 0.0f, bz, 1.0f);
            glm::vec3 top(pos.x + base.x, pos.y + base.y + lift, pos.z + base.z);
            glm::vec3 bot(pos.x + base.x, pos.y + base.y - legLen + lift, pos.z + base.z);
            mb.limb(top, bot, 0.028f * S, 0.024f * S, color, mat, 6);
        };
        // Front legs: phase offset 0 and PI (opposite pair).
        leg( 0.10f * S,  0.10f * S,  legLift(gaitPhase));
        leg( 0.10f * S, -0.10f * S,  legLift(gaitPhase + glm::pi<float>()));
        // Back legs: phase offset PI and 0 (opposite pair).
        leg(-0.12f * S,  0.10f * S,  legLift(gaitPhase + glm::pi<float>()));
        leg(-0.12f * S, -0.10f * S,  legLift(gaitPhase));
    }

    // ---- Tail: short tapered cylinder, wagging -------------------------------
    {
        const float tailY = 0.16f * S;
        glm::vec3 tailBaseLocal = glm::vec3(0, tailY, -0.22f * S);
        glm::vec3 tailBase = xf(tailBaseLocal);
        // Tail swings side to side with a small upward arc.
        float wag = sinf(tailAngle * 10.0f) * 0.3f;
        glm::vec3 tailDirLocal = glm::vec3(wag * 0.04f * S, 0.08f * S, -0.10f * S);
        glm::vec3 tailEndLocal = tailBaseLocal + tailDirLocal;
        glm::vec3 tailEnd = xf(tailEndLocal);
        mb.limb(pos + tailBase, pos + tailEnd,
                0.018f * S, 0.012f * S, color, mat, 5);
    }
}

// ============================================================================
// NpcSystem
// ============================================================================
void NpcSystem::addDog(const glm::vec3& pos, const glm::vec3& a, const glm::vec3& b) {
    Dog d;
    d.pos = pos;
    d.patrolA = a;
    d.patrolB = b;
    d.patrolT = 0.0f;
    d.state = DogState::Patrol;
    dogs_.push_back(d);
}

void NpcSystem::update(float dt, float time, const glm::vec3& catPos, const World& world) {
    // Clamp dt to prevent spiral of death.
    dt = std::min(dt, 0.05f);

    for (Dog& d : dogs_) {
        // Decay hit flash timer for all dogs.
        d.hitTimer = std::max(0.0f, d.hitTimer - dt);

        // ------------------------------------------------------------------ Flee
        if (d.state == DogState::Flee) {
            d.fleeTimer -= dt;
            // Move along XZ only — zero out Y so dog stays on ground/porch level.
            glm::vec3 horizFlee = d.fleeDir;
            horizFlee.y = 0.0f;
            if (glm::length(horizFlee) > 0.001f) {
                horizFlee = glm::normalize(horizFlee);
                d.pos.x += horizFlee.x * d.speed * 1.8f * dt;
                d.pos.z += horizFlee.z * d.speed * 1.8f * dt;
                // Face the flee direction.
                d.yaw = std::atan2(horizFlee.x, horizFlee.z);
            }
            d.pos.y = std::max(d.pos.y, mapdim::kCurbTop);   // never below curb
            d.gaitPhase += dt * 12.0f;   // fast gait during flee

            // Collision push-out from world boxes.
            // Box convention: .mn.x/.mx.x = X range, .mn.z/.mx.z = Z range, .mn.y/.mx.y = Y height.
            const float dogR = 0.25f;   // generous dog radius (body + buffer)
            glm::vec2 cxz(d.pos.x, d.pos.z);
            // Dog's height range relative to its position.
            float dogYMin = d.pos.y - 0.3f;   // feet
            float dogYMax = d.pos.y + 0.5f;   // top of head
            for (const Box& bx : world.boxes()) {
                // Y overlap: only collide if box spans the dog's height.
                if (dogYMax <= bx.mn.y || dogYMin >= bx.mx.y) continue;
                // XZ: test if circle-centre is inside the expanded box.
                float bxMin[2] = { bx.mn.x - dogR, bx.mn.z - dogR };
                float bxMax[2] = { bx.mx.x + dogR, bx.mx.z + dogR };
                if (cxz.x > bxMin[0] && cxz.x < bxMax[0] &&
                    cxz.y > bxMin[1] && cxz.y < bxMax[1]) {
                    // Push out along the axis with smallest overlap.
                    float ox = std::min(bxMax[0] - cxz.x, cxz.x - bxMin[0]);
                    float oy = std::min(bxMax[1] - cxz.y, cxz.y - bxMin[1]);
                    // Push direction: towards the expanded-box edge.
                    float midX = (bxMin[0] + bxMax[0]) * 0.5f;
                    float midZ = (bxMin[1] + bxMax[1]) * 0.5f;
                    if (ox < oy) {
                        d.pos.x += (cxz.x < midX ? -ox : ox);
                    } else {
                        d.pos.z += (cxz.y < midZ ? -oy : oy);
                    }
                }
            }
            // Clamp Y to patrol (porch) level.
            d.pos.y = std::max(d.pos.y, d.patrolA.y);

            if (d.fleeTimer <= 0.0f) {
                d.state = DogState::Idle;
                d.barkTimer = 2.0f;   // calm down for 2 seconds before barking again
            }
            continue;
        }

        // ---------------------------------------------------------------- Patrol
        if (d.state == DogState::Patrol) {
            d.patrolT += d.patrolDir * dt * 0.15f;
            if (d.patrolT >= 1.0f) {
                d.patrolT = 1.0f;
                d.patrolDir = -1.0f;
            } else if (d.patrolT <= 0.0f) {
                d.patrolT = 0.0f;
                d.patrolDir = 1.0f;
            }

            // Move toward current patrol target.
            glm::vec3 target = glm::mix(d.patrolA, d.patrolB, d.patrolT);
            glm::vec3 dir = glm::normalize(glm::vec3(target.x - d.pos.x, 0.0f, target.z - d.pos.z));
            d.pos.x += dir.x * d.speed * dt;
            d.pos.z += dir.z * d.speed * dt;
            // Clamp Y to patrol height.
            d.pos.y = d.patrolA.y;

            // Face direction of travel.
            glm::vec2 moveDir2 = glm::normalize(glm::vec2(d.patrolB.x - d.patrolA.x,
                                                          d.patrolB.z - d.patrolA.z)) * d.patrolDir;
            d.yaw = std::atan2(moveDir2.x, moveDir2.y);

            d.gaitPhase += dt * 8.0f;
            d.tailWag += dt * 3.0f;   // wagging while relaxed

            // Check distance to cat for barking.
            float distToCat = glm::length(glm::vec2(d.pos.x, d.pos.z) - glm::vec2(catPos.x, catPos.z));
            if (distToCat < 8.0f) {
                d.barkTimer -= dt;
                if (d.barkTimer <= 0.0f) {
                    if (distToCat < 5.0f) {
                        d.state = DogState::Alert;
                        d.barkTimer = 8.0f + distToCat * 0.5f;
                    } else {
                        d.barkTimer = 5.0f + distToCat;
                    }
                }
            }
        }

        // --------------------------------------------------------------- Idle
        if (d.state == DogState::Idle) {
            d.tailWag += dt * 0.5f;
            d.barkTimer -= dt;
            if (d.barkTimer <= 0.0f) {
                d.state = DogState::Patrol;
            }
        }

        // --------------------------------------------------------------- Alert
        if (d.state == DogState::Alert) {
            d.tailWag = 0.0f;   // tail stiff when alert
            d.yaw = std::atan2(catPos.x - d.pos.x, catPos.z - d.pos.z);
            d.barkTimer -= dt;
            if (d.barkTimer <= 0.0f) {
                d.state = DogState::Patrol;
            }
        }
    }
}

float NpcSystem::checkAttack(const glm::vec3& catPos, float catYaw, float attackMult) {
    const float kRange = 1.5f;
    const float kHalfArc = glm::pi<float>() / 4.0f;  // 45 degrees
    const glm::vec3 catForward(std::sin(catYaw), 0.0f, std::cos(catYaw));

    for (Dog& d : dogs_) {
        // Compute 2D direction from cat to dog.
        glm::vec3 toDog(d.pos.x - catPos.x, 0.0f, d.pos.z - catPos.z);
        float dist = glm::length(toDog);

        // Out of range.
        if (dist > kRange || dist < 1e-4f) continue;

        // Check angle: is the dog within the 45° arc centered on cat's facing direction?
        glm::vec3 dir = toDog / dist;
        float cosAngle = glm::clamp(glm::dot(catForward, dir), -1.0f, 1.0f);
        float angle = std::acos(cosAngle);

        if (angle > kHalfArc) continue;

        // Dog is in range and within the arc — calculate damage.
        float damage = 1.0f * attackMult * d.armorRating;

        // Apply damage: trigger flee, hit flash.
        d.state = DogState::Flee;
        d.fleeDir = glm::vec3(d.pos.x - catPos.x, 0.0f, d.pos.z - catPos.z);
        d.fleeTimer = 4.0f;
        d.hitTimer = 0.3f;

        // Return the damage dealt (caller will show damage number).
        lastDamageDealt_ = damage;
        lastHitPos_ = catPos + catForward * dist * 0.5f;
        return damage;
    }
    lastDamageDealt_ = 0.0f;
    return 0.0f;
}

void NpcSystem::reactToCat(const glm::vec3& catPos, float catSpeed, float catNoise) {
    for (Dog& d : dogs_) {
        // Use XZ distance (ignore height difference — dog on porch, cat on street).
        float dist = glm::length(glm::vec2(d.pos.x, d.pos.z) - glm::vec2(catPos.x, catPos.z));
        // If cat is close and moving fast, or very noisy, dog flees.
        if (dist < 2.5f && catSpeed > 2.0f) {
            d.fleeDir = glm::vec3(d.pos.x - catPos.x, 0.0f, d.pos.z - catPos.z);
            d.fleeTimer = 4.0f;
            d.state = DogState::Flee;
        } else if (dist < 3.0f && catNoise > 0.7f) {
            d.fleeDir = glm::vec3(d.pos.x - catPos.x, 0.0f, d.pos.z - catPos.z);
            d.fleeTimer = 3.0f;
            d.state = DogState::Flee;
        }
        // If cat is very close and quiet, dog might alert instead.
        if (dist < 1.8f && catSpeed < 1.0f && d.state != DogState::Flee) {
            d.state = DogState::Alert;
            d.barkTimer = 6.0f;
        }
    }
}

void NpcSystem::buildOpaque(MeshBuilder& mb, float time) const {
    (void)time;
    for (const Dog& d : dogs_) {
        glm::vec4 col(vec3ToColor(DOG_COLOR));
        if (d.state == DogState::Alert) col = glm::vec4(0.9f, 0.5f, 0.15f, 1.0f);   // reddish when alert
        else if (d.hitTimer > 0.0f) col = glm::vec4(1.0f, 0.3f, 0.1f, 1.0f);       // bright red flash when hit
        buildDogMesh(mb, d.pos, d.yaw, d.gaitPhase, d.tailWag, col, MAT_FUR);
    }
}

// ============================================================================
// World integration: place dogs on porches
// ============================================================================
void World::addDogs(Rng& rng) {
    (void)rng;
    // Dog 1: porch of W-05 (shotgun, cream) - front left area.
    {
        glm::vec3 pos(5.5f, mapdim::kCurbTop + 0.38f, 50.0f);
        glm::vec3 a(5.0f, mapdim::kCurbTop + 0.38f, 49.0f);
        glm::vec3 b(6.0f, mapdim::kCurbTop + 0.38f, 51.0f);
        dogs_.emplace_back();
        dogs_.back().pos = pos;
        dogs_.back().patrolA = a;
        dogs_.back().patrolB = b;
        dogs_.back().patrolT = 0.5f;
        dogs_.back().state = DogState::Patrol;
        dogs_.back().barkTimer = 5.0f;
    }
    // Dog 2: porch of W-08 (shotgun) - front right area.
    {
        glm::vec3 pos(5.8f, mapdim::kCurbTop + 0.38f, 78.0f);
        glm::vec3 a(5.3f, mapdim::kCurbTop + 0.38f, 77.0f);
        glm::vec3 b(6.3f, mapdim::kCurbTop + 0.38f, 79.0f);
        dogs_.emplace_back();
        dogs_.back().pos = pos;
        dogs_.back().patrolA = a;
        dogs_.back().patrolB = b;
        dogs_.back().patrolT = 0.3f;
        dogs_.back().state = DogState::Patrol;
        dogs_.back().barkTimer = 8.0f;
    }
}

void NpcSystem::loadDogs(const std::vector<Dog>& worldDogs) { dogs_ = worldDogs; }

} // namespace catops
