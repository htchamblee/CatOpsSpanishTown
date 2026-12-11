// npc.cpp - neighbourhood dogs: porch patrol, barking, fleeing, getting routed.
#include "npc.h"
#include "world.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace catops {

namespace {
const float PI = 3.14159265f;
const glm::vec3 AX(1, 0, 0), AY(0, 1, 0), AZ(0, 0, 1);
const float kDogRadius = 0.22f;
const float kDogStep = 0.3f;     // can walk up porch steps (~0.15 m) but not onto a porch edge
const float kDogHeight = 0.7f;   // too tall to follow the cat under porches and cars

float approachAngle(float a, float target, float maxStep) {
    float d = std::remainder(target - a, 2.0f * PI);
    if (std::fabs(d) <= maxStep) return target;
    return a + (d > 0 ? maxStep : -maxStep);
}
float expApproach(float v, float target, float rate, float dt) { return v + (target - v) * (1.0f - std::exp(-rate * dt)); }

// Walk the dog along 'dir' with world collision; snaps to steps, drops off ledges.
void moveDog(Dog& d, glm::vec2 dir, float spd, float dt, const World& w) {
    glm::vec2 p(d.pos.x, d.pos.z), before = p;
    float len = glm::length(dir);
    if (len > 1e-5f && spd > 0.0f) {
        dir /= len;
        p += dir * spd * dt;
        w.resolveCircle(p, kDogRadius, d.pos.y + kDogStep, d.pos.y + kDogHeight, nullptr);
        d.yaw = approachAngle(d.yaw, std::atan2(dir.x, dir.y), 8.0f * dt);
    }
    d.pos.x = p.x;
    d.pos.z = p.y;
    float sup = w.supportHeight(p, 0.15f, d.pos.y + kDogStep);
    d.pos.y = sup >= d.pos.y ? sup : std::max(sup, d.pos.y - 4.0f * dt);
    d.speed = glm::length(p - before) / std::max(dt, 1e-4f);
}

glm::vec3 xfp(const glm::mat4& m, const glm::vec3& p) { return glm::vec3(m * glm::vec4(p, 1.0f)); }
} // namespace

// ============================================================================
// Model. Local frame: +z forward, +y up, origin on the ground between the feet.
// Medium mutt, ~0.45 m at the shoulder (the cat is 0.28 m tall).
// ============================================================================
void buildDogMesh(MeshBuilder& mb, const Dog& d, float time) {
    const float hit = d.hitTimer > 0.0f ? std::min(1.0f, d.hitTimer / 0.3f) : 0.0f;
    const glm::vec3 flash(1.0f, 0.25f, 0.1f);
    const glm::vec4 coat(glm::mix(d.coat, flash, hit * 0.8f), 1.0f);
    const glm::vec4 marks(glm::mix(d.markings, flash, hit * 0.6f), 1.0f);
    const glm::vec4 dark(glm::mix(d.coat * 0.6f, flash, hit * 0.6f), 1.0f);
    const glm::vec4 black(0.05f, 0.04f, 0.04f, 1.0f), pink(0.85f, 0.4f, 0.45f, 1.0f);

    const bool alert = d.state == DogState::Alert;
    const bool scared = d.state == DogState::Flee || (d.state == DogState::Routed && d.lie < 0.5f);
    const float moving = std::clamp(d.speed / 1.2f, 0.0f, 1.0f);
    const float run = std::clamp((d.speed - 1.5f) / 2.0f, 0.0f, 1.0f);
    const float lie = d.lie;

    glm::mat4 R = glm::rotate(glm::translate(glm::mat4(1.0f), d.pos), d.yaw, AY);
    const float bob = std::sin(d.gaitPhase * 4.0f * PI) * 0.012f * moving;
    const float bodyY = glm::mix(0.44f, 0.17f, lie) + bob;
    glm::mat4 B = glm::translate(R, glm::vec3(0, bodyY, 0));
    B = glm::rotate(B, run * 0.06f, AX);   // lean into a run

    // ---- Torso ----
    mb.ellipsoid(B, {0.12f, 0.13f, 0.27f}, coat, MAT_FLAT, 12, 8);                                  // barrel
    mb.ellipsoid(glm::translate(B, {0, 0.02f, 0.17f}), {0.125f, 0.145f, 0.13f}, coat, MAT_FLAT, 10, 7);   // chest
    mb.ellipsoid(glm::translate(B, {0, -0.06f, 0.17f}), {0.08f, 0.08f, 0.09f}, marks, MAT_FLAT, 8, 5);    // chest blaze
    mb.ellipsoid(glm::translate(B, {0, 0.01f, -0.19f}), {0.115f, 0.125f, 0.12f}, coat, MAT_FLAT, 10, 7);  // hips

    // ---- Legs: two-bone IK to a foot target; diagonal-pair trot ----
    struct LegDef { glm::vec3 pivot; float phaseOff; bool front; };
    const LegDef legs[4] = {
        {{0.075f, -0.06f, 0.2f}, 0.0f, true},  {{-0.075f, -0.06f, 0.2f}, 0.5f, true},
        {{0.075f, -0.05f, -0.2f}, 0.5f, false}, {{-0.075f, -0.05f, -0.2f}, 0.0f, false},
    };
    const float seg = 0.22f;                         // upper and lower leg length
    const float stride = 0.12f * moving + 0.08f * run, lift = 0.06f * moving;
    const glm::vec3 fwdW = xfp(R, AZ) - xfp(R, glm::vec3(0));
    for (const LegDef& L : legs) {
        glm::vec3 pivotL = glm::vec3(B * glm::vec4(L.pivot, 1.0f));
        glm::vec3 pr = glm::vec3(glm::inverse(R) * glm::vec4(pivotL, 1.0f));   // pivot in root space
        float ph = (d.gaitPhase + L.phaseOff) * 2.0f * PI;
        glm::vec3 foot(pr.x * 0.95f, std::max(0.0f, std::cos(ph)) * lift, pr.z + std::sin(ph) * stride);
        glm::vec3 lying = L.front ? glm::vec3(pr.x, 0.03f, pr.z + 0.24f) : glm::vec3(pr.x * 1.5f, 0.03f, pr.z + 0.06f);
        foot = glm::mix(foot, lying, lie);
        glm::vec3 a = xfp(R, pr), b = xfp(R, foot + glm::vec3(0, 0.03f, 0));
        float half = glm::length(b - a) * 0.5f;
        float bend = std::sqrt(std::max(0.0f, seg * seg - half * half));
        // Elbows point back, stifles (knees) point forward.
        glm::vec3 knee = (a + b) * 0.5f + fwdW * (L.front ? -bend : bend);
        mb.limb(a, knee, 0.042f, 0.032f, coat, MAT_FLAT, 6);
        mb.limb(knee, b, 0.03f, 0.024f, L.front ? coat : coat, MAT_FLAT, 6);
        glm::mat4 paw = glm::rotate(glm::translate(glm::mat4(1.0f), b + fwdW * 0.02f - glm::vec3(0, 0.01f, 0)), d.yaw, AY);
        mb.ellipsoid(paw, {0.033f, 0.022f, 0.048f}, marks, MAT_FLAT, 6, 4);
    }

    // ---- Neck + head ----
    float headPitch = alert ? 0.3f : (scared ? -0.25f : (lie > 0.5f ? -0.15f : 0.0f));
    if (d.state == DogState::Patrol && d.speed < 0.1f) headPitch -= 0.25f + 0.08f * std::sin(time * 3.0f);   // sniffing
    glm::mat4 H = glm::translate(B, {0, 0.24f, 0.39f});
    H = glm::rotate(H, -headPitch, AX);
    glm::vec3 neckA = xfp(B, {0, 0.06f, 0.24f}), neckB = xfp(H, {0, -0.03f, -0.05f});
    mb.limb(neckA, neckB, 0.075f, 0.06f, coat, MAT_FLAT, 8);
    {   // collar + tag. FUTURE(STORY): these are owned dogs - unlike our feral heroine.
        glm::vec3 c0 = glm::mix(neckA, neckB, 0.55f), dir = glm::normalize(neckB - neckA);
        mb.limb(c0 - dir * 0.018f, c0 + dir * 0.018f, 0.074f, 0.068f, glm::vec4(d.collar, 1.0f), MAT_PAINT, 10);
        mb.ellipsoid(glm::translate(glm::mat4(1.0f), c0 + fwdW * 0.05f - glm::vec3(0, 0.07f, 0)), glm::vec3(0.012f),
                     glm::vec4(0.9f, 0.75f, 0.2f, 1.0f), MAT_METAL, 6, 4);
    }
    mb.ellipsoid(H, {0.085f, 0.085f, 0.1f}, coat, MAT_FLAT, 10, 7);                                  // skull
    mb.ellipsoid(glm::translate(H, {0, -0.035f, 0.11f}), {0.05f, 0.045f, 0.08f}, marks, MAT_FLAT, 8, 6);   // muzzle
    mb.ellipsoid(glm::translate(H, {0, -0.02f, 0.188f}), {0.022f, 0.018f, 0.015f}, black, MAT_PAINT, 6, 4);  // nose
    for (float sx : {-1.0f, 1.0f})
        mb.ellipsoid(glm::translate(H, {sx * 0.043f, 0.025f, 0.075f}), glm::vec3(0.013f), black, MAT_PAINT, 6, 4);
    glm::mat4 J = glm::rotate(glm::translate(H, {0, -0.06f, 0.05f}), d.jaw * 0.5f, AX);              // bark!
    mb.ellipsoid(glm::translate(J, {0, -0.012f, 0.07f}), {0.042f, 0.02f, 0.07f}, marks, MAT_FLAT, 8, 5);
    if (d.jaw > 0.2f) mb.ellipsoid(glm::translate(J, {0, 0.006f, 0.08f}), {0.025f, 0.008f, 0.05f}, pink, MAT_FLAT, 6, 4);

    float earsUp = alert ? 1.0f : (scared ? 0.0f : 0.6f);
    for (float sx : {-1.0f, 1.0f}) {
        if (d.floppyEars) {
            glm::mat4 E = glm::translate(H, {sx * 0.085f, -0.005f, -0.01f});
            E = glm::rotate(E, sx * (0.15f + 0.35f * earsUp), AZ);
            mb.ellipsoid(glm::translate(E, {0, -0.04f, 0}), {0.018f, 0.075f, 0.05f}, dark, MAT_FLAT, 6, 5);
        } else {
            glm::mat4 E = glm::translate(H, {sx * 0.052f, 0.065f, -0.02f});
            E = glm::rotate(E, -sx * 0.25f, AZ);
            E = glm::rotate(E, -(1.0f - earsUp) * 0.9f, AX);   // pinned back when scared
            mb.cylinder(E, 0.036f, 0.0f, 0.095f, coat, MAT_FLAT, 3, true);
            mb.cylinder(glm::translate(E, {0, 0.006f, 0.008f}), 0.02f, 0.0f, 0.07f, pink, MAT_FLAT, 3, false);
        }
    }

    // ---- Tail: up and stiff when alert, wagging when relaxed, tucked when scared ----
    float tailUp = alert ? 1.0f : (scared ? -0.85f : (lie > 0.5f ? -0.4f : 0.35f));
    float wagAmp = alert ? 0.08f : (scared ? 0.0f : 0.55f);
    float basePitch = glm::mix(-1.2f, 1.0f, (tailUp + 1.0f) * 0.5f);
    glm::vec3 prev = xfp(B, {0, 0.08f, -0.3f});
    for (int i = 0; i < 6; ++i) {
        float k = float(i) / 5.0f;
        float yawA = std::sin(d.tailWag - k * 1.5f) * wagAmp * (0.3f + k);
        float pitchA = basePitch - k * 0.35f;
        glm::vec3 dirR(std::sin(yawA) * std::cos(pitchA), std::sin(pitchA), -std::cos(yawA) * std::cos(pitchA));
        glm::vec3 next = prev + glm::vec3(R * glm::vec4(dirR, 0.0f)) * 0.055f;
        mb.limb(prev, next, glm::mix(0.03f, 0.014f, k), glm::mix(0.03f, 0.014f, k + 0.2f), i > 3 ? marks : coat, MAT_FLAT, 5);
        prev = next;
    }
}

// ============================================================================
// Behaviour
// ============================================================================
void NpcSystem::update(float dt, const glm::vec3& catPos, const World& world) {
    dt = std::min(dt, 0.05f);
    for (Dog& d : dogs_) {
        d.hitTimer = std::max(0.0f, d.hitTimer - dt);
        d.barkCooldown = std::max(0.0f, d.barkCooldown - dt);
        float targetLie = 0.0f, targetJaw = 0.0f;
        const float catDist = glm::length(glm::vec2(d.pos.x - catPos.x, d.pos.z - catPos.z));

        switch (d.state) {
        case DogState::Idle:
        case DogState::Patrol: {
            d.state = DogState::Patrol;
            if (d.pauseTimer > 0.0f) {
                d.pauseTimer -= dt;
                moveDog(d, glm::vec2(0.0f), 0.0f, dt, world);
            } else {
                glm::vec3 tgt = d.patrolTarget ? d.patrolB : d.patrolA;
                glm::vec2 to(tgt.x - d.pos.x, tgt.z - d.pos.z);
                float dist = glm::length(to);
                if (dist < 0.08f) {
                    d.patrolTarget ^= 1;
                    d.pauseTimer = 2.0f + 0.8f * std::sin(d.pos.z * 7.0f);   // sniff around a bit
                } else {
                    moveDog(d, to, std::min(0.9f, dist / dt), dt, world);
                }
            }
            if (catDist < 5.0f && d.barkCooldown <= 0.0f) {   // spotted the cat: bark at it
                d.state = DogState::Alert;
                d.stateTimer = 4.0f;
            }
            break;
        }
        case DogState::Alert:
            moveDog(d, glm::vec2(0.0f), 0.0f, dt, world);
            d.yaw = approachAngle(d.yaw, std::atan2(catPos.x - d.pos.x, catPos.z - d.pos.z), 6.0f * dt);
            targetJaw = std::fmod(d.stateTimer, 0.6f) < 0.25f ? 1.0f : 0.0f;   // woof... woof...
            d.stateTimer -= dt;
            if (d.stateTimer <= 0.0f) { d.state = DogState::Patrol; d.barkCooldown = 6.0f; }
            break;
        case DogState::Flee:
            moveDog(d, glm::vec2(d.fleeDir.x, d.fleeDir.z), 3.2f, dt, world);
            d.stateTimer -= dt;
            if (d.stateTimer <= 0.0f) { d.state = DogState::Return; d.returnStage = 0; d.stuckTimer = 0.0f; }
            break;
        case DogState::Routed:   // run off, then lie down and sulk until healed
            d.stateTimer -= dt;
            if (d.stateTimer > 10.0f) moveDog(d, glm::vec2(d.fleeDir.x, d.fleeDir.z), 3.6f, dt, world);
            else { moveDog(d, glm::vec2(0.0f), 0.0f, dt, world); targetLie = 1.0f; }
            if (d.stateTimer <= 0.0f) {
                d.health = d.maxHealth;
                d.state = DogState::Return;
                d.returnStage = 0;
                d.stuckTimer = 0.0f;
            }
            break;
        case DogState::Return: {   // walk back to the porch via the front steps
            if (d.returnStage == 0 && d.pos.y >= d.patrolA.y - 0.05f) d.returnStage = 1;   // still on the porch
            glm::vec3 tgt = d.returnStage == 0 ? d.approach : d.patrolA;
            glm::vec2 to(tgt.x - d.pos.x, tgt.z - d.pos.z);
            float dist = glm::length(to);
            if (dist < 0.15f) {
                if (d.returnStage == 0) d.returnStage = 1;
                else { d.state = DogState::Patrol; d.patrolTarget = 1; break; }
            }
            moveDog(d, to, std::min(1.3f, dist / dt), dt, world);
            d.stuckTimer = d.speed < 0.05f ? d.stuckTimer + dt : 0.0f;
            if (d.stuckTimer > 3.0f) {   // FUTURE(AI): real pathfinding; for now hop home
                d.pos = d.patrolA;
                d.state = DogState::Patrol;
            }
            break;
        }
        }
        d.gaitPhase = std::fmod(d.gaitPhase + dt * d.speed / (d.speed > 1.5f ? 0.9f : 0.55f), 1.0f);
        d.tailWag += dt * (d.state == DogState::Patrol ? 9.0f : 3.0f);
        d.lie = expApproach(d.lie, targetLie, 3.0f, dt);
        d.jaw = expApproach(d.jaw, targetJaw, 18.0f, dt);
    }
}

void NpcSystem::reactToCat(const glm::vec3& catPos, float catSpeed, float catNoise) {
    for (Dog& d : dogs_) {
        if (d.state == DogState::Flee || d.state == DogState::Routed) continue;
        float dist = glm::length(glm::vec2(d.pos.x - catPos.x, d.pos.z - catPos.z));
        bool startled = (dist < 2.5f && catSpeed > 2.0f) || (dist < 3.0f && catNoise > 0.7f);
        if (startled) {
            d.fleeDir = glm::vec3(d.pos.x - catPos.x, 0.0f, d.pos.z - catPos.z);
            d.stateTimer = 3.0f;
            d.state = DogState::Flee;
        } else if (dist < 1.8f && catSpeed < 1.0f && d.state == DogState::Patrol) {
            d.state = DogState::Alert;   // a quiet cat right under its nose
            d.stateTimer = 4.0f;
        }
    }
}

std::vector<DogHit> NpcSystem::checkAttack(const glm::vec3& catPos, float catYaw, float attackMult) {
    std::vector<DogHit> hits;
    const float kHalfArc = glm::pi<float>() / 4.0f;   // 45 degrees either side
    const glm::vec2 fwd(std::sin(catYaw), std::cos(catYaw));
    for (Dog& d : dogs_) {
        if (d.state == DogState::Routed) continue;   // no kicking a dog when it's down
        glm::vec2 to(d.pos.x - catPos.x, d.pos.z - catPos.z);
        float dist = glm::length(to);
        if (dist > kAttackRange || dist < 1e-4f || std::fabs(d.pos.y - catPos.y) > 0.7f) continue;
        if (std::acos(glm::clamp(glm::dot(fwd, to / dist), -1.0f, 1.0f)) > kHalfArc) continue;

        // FUTURE(COMBAT): per-weapon base damage, criticals, dogs fighting back.
        float damage = 10.0f * attackMult * d.armorRating;
        d.health -= damage;
        d.hitTimer = 0.3f;
        d.fleeDir = glm::vec3(to.x, 0.0f, to.y);
        bool routed = d.health <= 0.0f;
        if (routed) {
            d.health = 0.0f;
            d.state = DogState::Routed;
            d.stateTimer = 14.0f;   // 4 s running away, 10 s lying low
        } else {
            d.state = DogState::Flee;
            d.stateTimer = 4.0f;
        }
        hits.push_back({d.pos + glm::vec3(0, 0.75f, 0), damage, routed});
    }
    return hits;
}

bool NpcSystem::anyBarking() const {
    for (const Dog& d : dogs_)
        if (d.state == DogState::Alert) return true;
    return false;
}

void NpcSystem::buildOpaque(MeshBuilder& mb, float time) const {
    for (const Dog& d : dogs_) buildDogMesh(mb, d, time);
}

// ============================================================================
// World integration: each dog guards the porch of a house on the west side.
// ============================================================================
void World::addDogs(Rng& rng) {
    (void)rng;
    struct Spec { const char* house; glm::vec3 coat, markings, collar; bool floppy; };
    const Spec specs[] = {
        {"W-05", {0.62f, 0.45f, 0.27f}, {0.9f, 0.82f, 0.65f}, {0.75f, 0.12f, 0.12f}, false},   // tan shepherd mix
        {"W-08", {0.13f, 0.12f, 0.12f}, {0.85f, 0.83f, 0.8f}, {0.15f, 0.35f, 0.75f}, true},    // black lab mix
    };
    for (const Spec& s : specs) {
        const Door* door = nullptr;
        for (const Door& dr : doors_)
            if (dr.label == s.house) door = &dr;
        if (!door) continue;
        // Door is 0.4 m in front of the facade; porches are 2-2.4 m deep with ~1 m of steps beyond.
        const float toStreet = door->pos.x < 0.0f ? 1.0f : -1.0f;
        glm::vec3 c = door->pos + glm::vec3(toStreet * 0.8f, 0, 0);
        Dog d;
        d.patrolA = c + glm::vec3(0, 0, -1.2f);
        d.patrolB = c + glm::vec3(0, 0, 1.2f);
        d.approach = glm::vec3(door->pos.x + toStreet * 3.6f, mapdim::kCurbTop, door->pos.z);
        d.pos = c;
        d.yaw = toStreet > 0.0f ? PI * 0.5f : -PI * 0.5f;
        d.coat = s.coat;
        d.markings = s.markings;
        d.collar = s.collar;
        d.floppyEars = s.floppy;
        dogs_.push_back(d);
    }
}

} // namespace catops
