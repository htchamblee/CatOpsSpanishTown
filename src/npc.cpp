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
glm::vec4 vec3ToHex(const glm::vec3& c) { return glm::vec4(c, 1.0f); }
} // namespace

// ============================================================================
// Procedural dog model: ellipsoid body, ellipsoid head, cylinders legs, tail.
// ============================================================================
void buildDogMesh(MeshBuilder& mb, const glm::vec3& pos, float yaw,
                  float gaitPhase, float tailAngle, const glm::vec4& color, int mat) {
    const float S = 1.2f;  // dog ~1.2m at shoulder, large enough to see from distance

    // Build rotation matrix for the dog's yaw.
    glm::mat4 rotY = glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0));

    // Transform a local point by rotation
    auto xf = [&](glm::vec3 p) {
        glm::vec4 v = rotY * glm::vec4(p, 1.0f);
        return glm::vec3(v.x, v.y, v.z);
    };

    // Body: ellipsoid on belly
    {
        glm::vec3 center = xf(glm::vec3(0, 0.15f, 0));
        mb.ellipsoid(glm::translate(glm::mat4(1.0f), pos + center),
                     glm::vec3(0.18f, 0.12f, 0.28f) * S, color, MAT_FUR, 6, 4);
    }

    // Head: ellipsoid at front-top of body
    {
        glm::vec3 headLocal = glm::vec3(0.22f, 0.28f, 0);
        glm::vec3 headCenter = xf(headLocal);
        mb.ellipsoid(glm::translate(glm::mat4(1.0f), pos + headCenter),
                     glm::vec3(0.09f, 0.08f, 0.1f) * S, color, MAT_FUR, 6, 4);
        // Nose
        glm::vec3 noseLocal = headLocal + glm::vec3(0.06f, -0.02f, 0);
        mb.ellipsoid(glm::translate(glm::mat4(1.0f), pos + xf(noseLocal)),
                     glm::vec3(0.035f, 0.03f, 0.04f) * S, vec3ToHex(DOG_NOSE), MAT_FLAT);
    }

    // Ears: two small triangles
    {
        glm::vec3 tipL = xf(glm::vec3(0.18f, 0.36f, 0.06f));
        glm::vec3 tipR = xf(glm::vec3(0.18f, 0.36f, -0.06f));
        glm::vec3 tipT = xf(glm::vec3(0.22f, 0.42f, 0.03f));
        mb.triangle(pos + tipL, pos + tipT, pos + tipR, color, mat);

        glm::vec3 tipL2 = xf(glm::vec3(0.18f, 0.36f, -0.06f));
        glm::vec3 tipR2 = xf(glm::vec3(0.18f, 0.36f, -0.03f));
        glm::vec3 tipT2 = xf(glm::vec3(0.22f, 0.42f, -0.03f));
        mb.triangle(pos + tipL2, pos + tipT2, pos + tipR2, color, mat);
    }

    // Legs: 4 cylinders with gait animation
    {
        auto legLift = [](float phase) -> float {
            return sinf(phase) * 0.04f;
        };
        auto leg = [&](float bx, float bz, float lift) {
            glm::vec3 base = rotY * glm::vec4(bx, 0.0f, bz, 1.0f);
            float y0 = pos.y + base.y + lift;
            float y1 = pos.y + base.y - 0.14f + lift;
            mb.limb(glm::vec3(pos.x + base.x, y0, pos.z + base.z),
                    glm::vec3(pos.x + base.x, y1, pos.z + base.z),
                    0.025f * S, 0.022f * S, color, mat, 5);
        };
        // Front legs (phase offset 0 and PI)
        leg(0.08f,  0.12f,  legLift(gaitPhase));
        leg(0.08f, -0.12f,  legLift(gaitPhase + glm::pi<float>()));
        // Back legs (phase offset PI and 0)
        leg(-0.10f, 0.12f,  legLift(gaitPhase + glm::pi<float>()));
        leg(-0.10f, -0.12f, legLift(gaitPhase));
    }

    // Tail: short tapered cylinder, wagging
    {
        glm::vec3 tailBase = xf(glm::vec3(-0.20f, 0.12f, 0));
        glm::vec3 tailDirLocal = glm::vec3(-0.15f, 0.15f + 0.05f * sinf(tailAngle * 12.0f), 0.0f);
        glm::vec3 tailEnd = xf(glm::vec3(-0.20f, 0.12f, 0) + tailDirLocal);
        mb.limb(pos + tailBase, pos + tailEnd, 0.02f * S, 0.015f * S, color, mat, 4);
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
    (void)world;  // future: check if dog is on a porch the cat can see
    for (Dog& d : dogs_) {
        // Flee state: run away from cat
        if (d.state == DogState::Flee) {
            d.fleeTimer -= dt;
            d.pos += d.fleeDir * d.speed * dt * 1.8f;   // run faster fleeing
            d.gaitPhase += dt * 12.0f;
            if (d.fleeTimer <= 0.0f) {
                d.state = DogState::Idle;
                d.barkTimer = 2.0f + time;   // calm down before barking again
            }
            continue;
        }

        // Patrol: walk back and forth between patrolA and patrolB
        if (d.state == DogState::Patrol) {
            d.patrolT += d.patrolDir * dt * 0.15f;
            if (d.patrolT >= 1.0f) {
                d.patrolT = 1.0f;
                d.patrolDir = -1.0f;
            } else if (d.patrolT <= 0.0f) {
                d.patrolT = 0.0f;
                d.patrolDir = 1.0f;
            }

            // Move toward current patrol target
            glm::vec3 target = glm::mix(d.patrolA, d.patrolB, d.patrolT);
            glm::vec3 dir = glm::normalize(target - d.pos);
            d.pos += dir * d.speed * dt;

            // Face direction of travel
            glm::vec3 moveDir = d.patrolDir * glm::normalize(d.patrolB - d.patrolA);
            d.yaw = std::atan2(moveDir.x, moveDir.z);

            d.gaitPhase += dt * 8.0f;
            d.tailWag += dt * 3.0f;   // wagging while relaxed

            // Check distance to cat for barking
            float distToCat = glm::length(d.pos - catPos);
            if (distToCat < 8.0f) {
                d.barkTimer -= dt;
                if (d.barkTimer <= 0.0f) {
                    if (distToCat < 5.0f) {
                        // Cat is close: alert!
                        d.state = DogState::Alert;
                        d.barkTimer = 8.0f + distToCat * 0.5f;
                    } else {
                        // Cat is far: random bark
                        d.barkTimer = 5.0f + distToCat;
                    }
                }
            }
        }

        // Idle: rest, wag tail slowly
        if (d.state == DogState::Idle) {
            d.tailWag += dt * 0.5f;
            d.barkTimer -= dt;
            if (d.barkTimer <= 0.0f) {
                d.state = DogState::Patrol;
            }
        }

        // Alert: stand still, ears up, look at cat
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

void NpcSystem::reactToCat(const glm::vec3& catPos, float catSpeed, float catNoise) {
    for (Dog& d : dogs_) {
        float dist = glm::length(d.pos - catPos);
        // If cat is close and moving fast, or very noisy, dog flees
        if (dist < 2.5f && catSpeed > 2.0f) {
            d.fleeDir = glm::normalize(d.pos - catPos);
            d.fleeTimer = 4.0f;
            d.state = DogState::Flee;
        } else if (dist < 3.0f && catNoise > 3.0f) {
            d.fleeDir = glm::normalize(d.pos - catPos);
            d.fleeTimer = 3.0f;
            d.state = DogState::Flee;
        }
        // If cat is very close and quiet, dog might alert instead
        if (dist < 1.8f && catSpeed < 1.0f && d.state != DogState::Flee) {
            d.state = DogState::Alert;
            d.barkTimer = 6.0f;
        }
    }
}

void NpcSystem::buildOpaque(MeshBuilder& mb, float time) const {
    (void)time;
    for (const Dog& d : dogs_) {
        glm::vec4 col(1.0f);
        if (d.state == DogState::Alert) col = glm::vec4(0.9f, 0.5f, 0.15f, 1.0f);   // reddish when alert
        buildDogMesh(mb, d.pos, d.yaw, d.gaitPhase, d.tailWag, col, MAT_FUR);
    }
}

// ============================================================================
// World integration: place dogs on porches
// ============================================================================
void World::addDogs(Rng& rng) {
    (void)rng;
    // Dog 1: east sidewalk, near the flamingo lot (z~42) - visible from early walk south.
    {
        glm::vec3 pos(5.5f, mapdim::kCurbTop + 0.38f, 30.0f);
        glm::vec3 a(4.5f, mapdim::kCurbTop + 0.38f, 28.0f);
        glm::vec3 b(6.5f, mapdim::kCurbTop + 0.38f, 32.0f);
        dogs_.emplace_back();
        dogs_.back().pos = pos;
        dogs_.back().patrolA = a;
        dogs_.back().patrolB = b;
        dogs_.back().patrolT = 0.5f;
        dogs_.back().state = DogState::Patrol;
        dogs_.back().barkTimer = 5.0f;
    }
    // Dog 2: east sidewalk near first houses (z~15) - close to spawn.
    {
        glm::vec3 pos(5.8f, mapdim::kCurbTop + 0.38f, 25.0f);
        glm::vec3 a(4.5f, mapdim::kCurbTop + 0.38f, 22.0f);
        glm::vec3 b(7.0f, mapdim::kCurbTop + 0.38f, 28.0f);
        dogs_.emplace_back();
        dogs_.back().pos = pos;
        dogs_.back().patrolA = a;
        dogs_.back().patrolB = b;
        dogs_.back().patrolT = 0.3f;
        dogs_.back().state = DogState::Patrol;
        dogs_.back().barkTimer = 8.0f;
    }
}

} // namespace catops
