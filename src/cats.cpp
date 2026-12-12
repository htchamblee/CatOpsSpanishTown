// cats.cpp - neighbourhood cats: wander, loaf, groom, nap, greet, watch, hiss, swat, flee.
#include "cats.h"
#include "npc.h"
#include "world.h"

#include <algorithm>
#include <cmath>

namespace catops {

namespace {
const float PI = 3.14159265f;
const float kSwatDuration = 0.32f;    // same timing as the kitten's swat (Player::kSwatDuration)
const float kStepUp = 0.22f;          // same step height as the kitten
const float kWalk = 0.8f, kTrot = 1.7f, kRun = 3.7f;

float frand(uint32_t& s) {            // xorshift32 -> [0, 1)
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return float(s >> 8) / 16777216.0f;
}
float frange(uint32_t& s, float a, float b) { return a + (b - a) * frand(s); }
float approachAngle(float a, float target, float maxStep) {
    float d = std::remainder(target - a, 2.0f * PI);
    if (std::fabs(d) <= maxStep) return target;
    return a + (d > 0 ? maxStep : -maxStep);
}
float expApproach(float v, float target, float rate, float dt) { return v + (target - v) * (1.0f - std::exp(-rate * dt)); }
glm::vec2 rotate2(glm::vec2 v, float a) { return {v.x * std::cos(a) - v.y * std::sin(a), v.x * std::sin(a) + v.y * std::cos(a)}; }

struct CatSpec {
    const char* name;
    CatTemper temper;
    float x, z, roam, scale;
    uint32_t fur, belly, eyes;
};
// Homes around Spanish Town and the Capitol grounds (game metres, +x east, +z south).
const CatSpec kCats[] = {
    {"PRALINE", CatTemper::Friendly, 7.5f, 24.0f, 12.0f, 1.15f, 0xE8D2A6, 0xF6EEDC, 0x5FA8D8},          // cream, N 8th by the spawn
    {"BOUDREAUX", CatTemper::Territorial, -50.0f, 110.0f, 14.0f, 1.38f, 0x7D7F84, 0xC9C6BE, 0xD8B23A},  // grey tabby tom, Bungalow Ln
    {"MARIE LAVEAU", CatTemper::Skittish, -168.0f, 160.0f, 12.0f, 1.2f, 0x1A1A1C, 0x232325, 0xE0C020}, // black, Seventh Street Park
    {"BEIGNET", CatTemper::Friendly, -132.0f, 100.0f, 12.0f, 1.1f, 0xF1EEE8, 0xFBF9F4, 0x6BB0E0},      // white, N 7th
    {"SAZERAC", CatTemper::Skittish, -90.0f, 150.0f, 14.0f, 1.2f, 0x6B4A2E, 0xC7A57E, 0x9CC040},       // brown tabby, Lucilla Ln
    {"CHOUPI", CatTemper::Friendly, -470.0f, -130.0f, 18.0f, 1.15f, 0x4A2F1F, 0xD08A45, 0xE0A030},      // tortie, Capitol garden
    {"HUEY", CatTemper::Territorial, -505.0f, -100.0f, 10.0f, 1.32f, 0x161618, 0xF2F0EA, 0x9CD050},     // tuxedo, by the memorial
    {"GRIS-GRIS", CatTemper::Skittish, -160.0f, -300.0f, 16.0f, 1.25f, 0x8E9198, 0xBFC2C8, 0xE8A020},  // grey, Veterans park
};

bool freeSpot(const World& w, glm::vec2 p, float r, float y) {
    glm::vec2 q = p;
    w.resolveCircle(q, r, y + kStepUp, y + 0.3f, nullptr);
    return glm::length(q - p) < 1e-3f;
}
} // namespace

// ============================================================================
void CatSystem::spawn(const World& world) {
    cats_.clear();
    uint32_t seed = 0x5EED1899u;
    for (const CatSpec& s : kCats) {
        NpcCat c;
        c.name = s.name;
        c.temper = s.temper;
        c.roam = s.roam;
        c.scale = s.scale;
        c.fur = glm::vec3(hexColor(s.fur));
        c.belly = glm::vec3(hexColor(s.belly));
        c.eyes = glm::vec3(hexColor(s.eyes));
        c.rng = seed = seed * 1664525u + 1013904223u;
        if (c.rng == 0) c.rng = 1;
        // Nudge the home out of walls, fences and cars: spiral outwards until the cat fits.
        glm::vec2 home(s.x, s.z);
        for (int i = 0; i < 200; ++i) {
            float a = float(i) * 2.4f, r = 0.35f * std::sqrt(float(i));
            glm::vec2 p = home + glm::vec2(std::cos(a), std::sin(a)) * r;
            float y = world.supportHeight(p, 0.1f, 0.5f);
            if (freeSpot(world, p, 0.14f * c.scale, y)) { home = p; break; }
        }
        c.home = {home.x, world.supportHeight(home, 0.1f, 0.5f), home.y};
        c.pos = c.home;
        c.target = home;
        c.yaw = frange(c.rng, -PI, PI);
        c.mood = frand(c.rng) < 0.5f ? CatMood::Loaf : CatMood::Nap;
        c.moodTimer = frange(c.rng, 3.0f, 12.0f);
        cats_.push_back(c);
    }
}

// ============================================================================
void CatSystem::move(NpcCat& c, glm::vec2 dir, float spd, float dt, const World& world) {
    glm::vec2 p(c.pos.x, c.pos.z), before = p;
    float len = glm::length(dir);
    if (len > 1e-5f && spd > 0.0f) {
        dir /= len;
        p += dir * spd * dt;
        world.resolveCircle(p, 0.12f * c.scale, c.pos.y + kStepUp, c.pos.y + 0.24f * c.scale, nullptr);
        c.yaw = approachAngle(c.yaw, std::atan2(dir.x, dir.y), 7.0f * dt);
    }
    c.pos.x = p.x;
    c.pos.z = p.y;
    float sup = world.supportHeight(p, 0.1f, c.pos.y + kStepUp);
    c.pos.y = sup >= c.pos.y ? sup : std::max(sup, c.pos.y - 5.0f * dt);
    c.speed = glm::length(p - before) / std::max(dt, 1e-4f);
    // Stuck against something: the walk/flee logic picks a new heading.
    c.stuckTimer = (spd > 0.3f && c.speed < spd * 0.25f) ? c.stuckTimer + dt : 0.0f;
}

void CatSystem::think(NpcCat& c, float dt, const glm::vec3& catPos, float catVis, float catNoise, float catSpeed,
                      const std::vector<Dog>& dogs) {
    c.chatCooldown -= dt;
    c.swatCooldown -= dt;
    c.hitTimer = std::max(0.0f, c.hitTimer - dt);
    c.grudge = std::max(0.0f, c.grudge - dt);
    c.swatTime += dt;
    c.moodTimer -= dt;

    const glm::vec2 me(c.pos.x, c.pos.z), you(catPos.x, catPos.z);
    const glm::vec2 toYou = you - me;
    const float dist = glm::length(toYou);
    const bool level = std::fabs(catPos.y - c.pos.y) < 1.5f;
    auto event = [&](CatEvent::Kind k, glm::vec2 push = glm::vec2(0.0f)) {
        events_.push_back({k, c.name, c.pos, push});
        c.chatCooldown = 20.0f;
    };
    auto flee = [&](glm::vec2 from, float secs) {
        glm::vec2 away = me - from;
        c.fleeDir = glm::length(away) > 1e-3f ? glm::normalize(away) : glm::vec2(std::sin(c.yaw), std::cos(c.yaw));
        if (c.mood != CatMood::Flee) c.fleeDir = rotate2(c.fleeDir, frange(c.rng, -0.5f, 0.5f));
        c.mood = CatMood::Flee;
        c.moodTimer = secs;
    };

    // Dogs: every cat gives them a wide berth.
    for (const Dog& d : dogs) {
        if (d.state == DogState::Routed) continue;
        glm::vec2 dp(d.pos.x, d.pos.z);
        if (glm::length(dp - me) < 3.5f && std::fabs(d.pos.y - c.pos.y) < 1.5f) { flee(dp, 2.5f); break; }
    }

    if (c.mood != CatMood::Flee) {
        const float noticeRange = 1.2f + 5.0f * std::min(catVis, 1.2f) + 7.0f * catNoise;
        const bool notices = level && dist < noticeRange;
        CatTemper temper = c.temper;
        if (temper == CatTemper::Friendly && c.grudge > 0.0f) temper = CatTemper::Skittish;
        if (notices) {
            switch (temper) {
            case CatTemper::Friendly:
                if (catSpeed > 3.2f && dist < 3.0f) flee(you, 1.5f);   // a sprinting kitten is too much
                else c.mood = CatMood::Greet;
                break;
            case CatTemper::Skittish: {
                float comfort = 2.5f + 4.0f * catNoise + (catSpeed > 2.5f ? 2.5f : 0.0f);
                if (dist < comfort) flee(you, frange(c.rng, 3.0f, 4.5f));
                else c.mood = CatMood::Watch;
                break;
            }
            case CatTemper::Territorial:
                c.mood = dist < 4.5f ? CatMood::Hiss : CatMood::Watch;
                break;
            }
        } else if (c.mood == CatMood::Greet || c.mood == CatMood::Watch || c.mood == CatMood::Hiss) {
            c.mood = CatMood::Loaf;
            c.moodTimer = frange(c.rng, 3.0f, 7.0f);
        }
    }

    const float faceYou = std::atan2(toYou.x, toYou.y);
    switch (c.mood) {
    case CatMood::Greet:
        if (dist > 0.65f * c.scale) {
            move_ = {toYou, dist > 3.0f ? kTrot : kWalk};
        } else {
            move_ = {glm::vec2(0.0f), 0.0f};
            c.yaw = approachAngle(c.yaw, faceYou, 5.0f * dt);
            if (c.chatCooldown <= 0.0f) event(CatEvent::Greeted);
        }
        break;
    case CatMood::Watch:
        move_ = {glm::vec2(0.0f), 0.0f};
        c.yaw = approachAngle(c.yaw, faceYou, 4.0f * dt);
        break;
    case CatMood::Hiss:
        move_ = {glm::vec2(0.0f), 0.0f};
        c.yaw = approachAngle(c.yaw, faceYou, 6.0f * dt);
        if (c.chatCooldown <= 0.0f) event(CatEvent::Hissed);
        if (dist < 0.62f * c.scale + 0.25f && c.swatCooldown <= 0.0f && level) {
            c.swatTime = 0.0f;
            c.swatSide = -c.swatSide;
            c.swatCooldown = 1.3f;
            events_.push_back({CatEvent::SwattedYou, c.name, c.pos, dist > 1e-3f ? toYou / dist * 2.6f : glm::vec2(0.0f)});
        }
        break;
    case CatMood::Flee:
        if (c.stuckTimer > 0.25f) { c.fleeDir = rotate2(c.fleeDir, frand(c.rng) < 0.5f ? 1.2f : -1.2f); c.stuckTimer = 0.0f; }
        move_ = {c.fleeDir, kRun};
        if (c.moodTimer <= 0.0f) { c.mood = CatMood::Watch; c.moodTimer = 4.0f; }
        break;
    case CatMood::Wander: {
        glm::vec2 to = c.target - me;
        if (glm::length(to) < 0.4f || c.moodTimer <= 0.0f || c.stuckTimer > 0.8f) {
            float r = frand(c.rng);
            c.mood = r < 0.45f ? CatMood::Loaf : (r < 0.75f ? CatMood::Groom : CatMood::Nap);
            c.moodTimer = c.mood == CatMood::Nap ? frange(c.rng, 14.0f, 30.0f) : frange(c.rng, 4.0f, 12.0f);
            move_ = {glm::vec2(0.0f), 0.0f};
        } else {
            move_ = {to, kWalk};
        }
        break;
    }
    case CatMood::Loaf:
    case CatMood::Groom:
    case CatMood::Nap:
        move_ = {glm::vec2(0.0f), 0.0f};
        if (c.moodTimer <= 0.0f) {
            c.mood = CatMood::Wander;
            glm::vec2 home(c.home.x, c.home.z);
            float a = frange(c.rng, -PI, PI), r = c.roam * std::sqrt(frand(c.rng));
            c.target = home + glm::vec2(std::cos(a), std::sin(a)) * r;
            if (glm::length(me - home) > c.roam * 1.5f) c.target = home;   // strayed too far: head home
            c.moodTimer = 20.0f;
        }
        break;
    }
}

void CatSystem::update(float dt, const glm::vec3& catPos, float catVis, float catNoise, float catSpeed,
                       const std::vector<Dog>& dogs, const World& world) {
    for (NpcCat& c : cats_) {
        move_ = {glm::vec2(0.0f), 0.0f};
        think(c, dt, catPos, catVis, catNoise, catSpeed, dogs);
        move(c, move_.dir, move_.speed, dt, world);
        // Keep out of the kitten's personal space (she doesn't get pushed).
        glm::vec2 d(c.pos.x - catPos.x, c.pos.z - catPos.z);
        float minD = 0.2f + 0.14f * c.scale, len = glm::length(d);
        if (len < minD && std::fabs(catPos.y - c.pos.y) < 0.5f) {
            glm::vec2 push = len > 1e-4f ? d / len : glm::vec2(1.0f, 0.0f);
            move(c, push, (minD - len) / std::max(dt, 1e-4f), dt, world);
        }
        c.gaitPhase = std::fmod(c.gaitPhase + c.speed * dt / (c.speed > 2.5f ? 0.9f : 0.4f) / c.scale, 1.0f);

        // Smoothed posture
        const bool still = c.speed < 0.1f;
        auto to = [&](float& v, float target) { v = expApproach(v, target, 5.0f, dt); };
        to(c.sit, still && (c.mood == CatMood::Greet || c.mood == CatMood::Watch || c.mood == CatMood::Groom) ? 1.0f : 0.0f);
        to(c.loaf, still && (c.mood == CatMood::Loaf || c.mood == CatMood::Nap) ? 1.0f : 0.0f);
        to(c.nap, still && c.mood == CatMood::Nap ? 1.0f : 0.0f);
        to(c.groom, still && c.mood == CatMood::Groom ? 1.0f : 0.0f);
        to(c.bristle, c.mood == CatMood::Hiss ? 1.0f : 0.0f);
    }
}

int CatSystem::swattedBy(const glm::vec3& catPos, float catYaw) {
    int hits = 0;
    const glm::vec2 fwd(std::sin(catYaw), std::cos(catYaw)), you(catPos.x, catPos.z);
    for (NpcCat& c : cats_) {
        glm::vec2 d = glm::vec2(c.pos.x, c.pos.z) - you;
        float dist = glm::length(d);
        if (dist > 1.0f + 0.1f * c.scale || dist < 1e-4f || std::fabs(c.pos.y - catPos.y) > 0.6f) continue;
        if (glm::dot(d / dist, fwd) < 0.7071f) continue;   // 90-degree arc, like the dog check
        ++hits;
        c.hitTimer = 0.3f;
        if (c.temper == CatTemper::Territorial) {
            c.mood = CatMood::Hiss;   // the tom swats straight back
            c.swatCooldown = std::min(c.swatCooldown, 0.15f);
            c.chatCooldown = 0.0f;
        } else {
            if (c.temper == CatTemper::Friendly) c.grudge = 30.0f;
            c.mood = CatMood::Flee;
            c.fleeDir = d / dist;
            c.moodTimer = c.temper == CatTemper::Friendly ? 3.0f : 5.0f;
            events_.push_back({CatEvent::Yowled, c.name, c.pos, glm::vec2(0.0f)});
        }
    }
    return hits;
}

// ============================================================================
CatPose CatSystem::pose(const NpcCat& c, float t) const {
    CatPose P;
    P.pos = c.pos;
    P.yaw = c.yaw;
    P.scale = c.scale;
    P.time = t + float(c.rng % 97u);   // desynchronise tails and blinks
    P.fur = glm::mix(c.fur, glm::vec3(1.0f, 0.25f, 0.1f), std::min(1.0f, c.hitTimer / 0.3f) * 0.7f);
    P.belly = c.belly;
    P.eyes = c.eyes;
    P.gaitPhase = c.gaitPhase;
    const float sp = c.speed;
    if (sp > 2.5f) {
        P.gallop = true;
        P.stride = 0.11f;
        P.lift = 0.05f;
        P.stretch = 1.12f;
        P.hipHeight = 0.16f + 0.012f * std::sin(c.gaitPhase * 4.0f * PI);
        P.bodyPitch = std::sin(c.gaitPhase * 2.0f * PI) * 0.08f;
        P.tailUp = 0.3f;
        P.tailSway = 0.1f;
        P.earsBack = 0.6f;
    } else {
        P.stride = 0.07f * std::min(1.0f, sp / kWalk);
        P.lift = 0.035f;
        P.hipHeight = glm::mix(0.17f, 0.075f, c.loaf);
        P.tailUp = glm::mix(0.62f, 0.08f, c.loaf);
        P.tailSway = glm::mix(0.3f, 0.06f, c.loaf);
    }
    P.sit = c.sit;
    if (c.mood == CatMood::Greet) { P.tailUp = 1.0f; P.tailSway = 0.15f; }
    if (c.mood == CatMood::Watch) { P.tailSway = 0.45f; P.earsBack = 0.15f; P.headPitch = 0.05f; }
    // Grooming: lick a paw, wipe the face.
    float lick = std::sin(P.time * 5.5f);
    P.pawRaise = c.groom * (0.75f + 0.25f * lick);
    P.headPitch += c.groom * (-0.25f + 0.12f * lick);
    P.headYaw = c.groom * 0.2f;
    // Napping: eyes shut, head down, curled tail.
    P.headPitch -= c.nap * 0.3f;
    P.blink = std::max(c.nap, std::fmod(P.time, 4.3f) < 0.12f ? 1.0f : 0.0f);
    // Hissing: up on its toes, ears pinned, tail bottle-brushed straight up.
    P.hipHeight = glm::mix(P.hipHeight, 0.195f, c.bristle);
    P.earsBack = glm::mix(P.earsBack, 1.0f, c.bristle);
    P.tailUp = glm::mix(P.tailUp, 1.0f, c.bristle);
    P.tailSway = glm::mix(P.tailSway, 0.04f, c.bristle);
    P.headPitch -= 0.12f * c.bristle;
    if (c.swatTime < kSwatDuration) {
        P.swat = std::max(c.swatTime / kSwatDuration, 1e-3f);
        P.swatSide = c.swatSide;
    }
    return P;
}

void CatSystem::buildOpaque(MeshBuilder& mb, float time, const glm::vec3& camPos) const {
    for (const NpcCat& c : cats_) {
        glm::vec3 d = c.pos - camPos;
        if (glm::dot(d, d) > 90.0f * 90.0f) continue;   // too small to see
        buildCatMesh(mb, pose(c, time));
    }
}

void CatSystem::buildShadows(MeshBuilder& transparent, const glm::vec3& camPos) const {
    for (const NpcCat& c : cats_) {
        glm::vec3 d = c.pos - camPos;
        if (glm::dot(d, d) > 60.0f * 60.0f) continue;
        transparent.billboard({c.pos.x, c.pos.y + 0.012f, c.pos.z}, {1, 0, 0}, {0, 0, 1}, 0.21f * c.scale,
                              {0, 0, 0, 0.45f}, MAT_SHADOW);
    }
}

} // namespace catops
