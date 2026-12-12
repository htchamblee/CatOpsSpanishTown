// player.cpp - cat controller.
//
// Movement model: a vertical capsule approximated by a circle (radius kRadius)
// in xz plus a height. Horizontal collision pushes the circle out of axis-aligned
// boxes that overlap the cat's vertical span; anything lower than kStep above the
// feet is stepped onto instead. Gravity + "support height" handle standing on
// porches, cars, fences and the tree crotch. All motion is scaled by dt.
#include "player.h"

#include <glm/gtc/constants.hpp>
#include <algorithm>
#include <cmath>

namespace catops {

namespace {
const float PI = 3.14159265f;

float approachAngle(float a, float target, float maxStep) {
    float d = std::remainder(target - a, 2.0f * PI);
    if (std::fabs(d) <= maxStep) return target;
    return a + (d > 0 ? maxStep : -maxStep);
}
float smooth(float e0, float e1, float x) {
    float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
// 0 -> 1 -> 0 envelope over [a, b] with 'r' second ramps.
float bump(float a, float b, float x, float r = 0.2f) { return smooth(a, a + r, x) * (1.0f - smooth(b - r, b, x)); }

const float kPuffTimes[3] = {2.0f, 3.8f, 5.6f};
} // namespace

const char* grimeName(Grime g) {
    switch (g) {
    case Grime::Dirt: return "DIRT";
    case Grime::Soot: return "SOOT";
    case Grime::Ash: return "ASH";
    default: return "CLEAN";
    }
}

glm::vec3 grimeColor(Grime g) {
    switch (g) {
    case Grime::Dirt: return {0.45f, 0.33f, 0.2f};   // matches bark, fence wood, dirt
    case Grime::Soot: return {0.13f, 0.12f, 0.11f};  // matches asphalt, shadows, tires
    case Grime::Ash: return {0.64f, 0.63f, 0.6f};    // matches sidewalks, grey siding
    default: return {0.85f, 0.52f, 0.22f};
    }
}

const char* Visibility::label() const {
    if (value < 0.2f) return "HIDDEN";
    if (value < 0.45f) return "CONCEALED";
    if (value < 0.8f) return "VISIBLE";
    return "EXPOSED";
}

void Player::reset(const glm::vec3& p, float y) {
    pos = p;
    yaw = y;
    vel = glm::vec3(0.0f);
    grounded = true;
    climbing = wallPress = false;
    sprinting = crouching = crouchToggled = crouchSuppressed_ = false;
    lungeSpeed_ = 0.0f;
    swatTime_ = 1e9f;
    action = Action::None;
}

bool Player::canAct() const { return action == Action::None && grounded && !climbing && !riding; }

bool Player::startSmoking() {
    if (!canAct()) return false;
    action = Action::Smoking;
    actionTime = 0.0f;
    wallPress = false;
    return true;
}
bool Player::startScratching() {
    if (!canAct()) return false;
    action = Action::Scratching;
    actionTime = 0.0f;
    return true;
}
bool Player::startPicking(const glm::vec3& doorPos) {
    if (!canAct()) return false;
    action = Action::Picking;
    actionTime = 0.0f;
    yaw = std::atan2(doorPos.x - pos.x, doorPos.z - pos.z);
    return true;
}
void Player::applyGrime(Grime g) {
    buffs.grime = g;
    buffs.grimeTime = Buffs::kGrimeDuration;
}
void Player::startSwat() {
    swatTime_ = 0.0f;
    swatSide_ = -swatSide_;
}

void Player::addAdrenaline(float a) { stats.adrenaline = std::clamp(stats.adrenaline + a, 0.0f, 100.0f); }

// ============================================================================
void Player::tickTimers(float dt, float time) {
    evLightUp = evExhale = evFinishedSmoke = evFinishedScratch = evFinishedPick = evLanded = false;
    evLandSpeed = 0.0f;
    time_ = time;

    // Buffs / grime
    buffs.catnip = std::max(0.0f, buffs.catnip - dt);
    buffs.cool = std::max(0.0f, buffs.cool - dt);
    buffs.fed = std::max(0.0f, buffs.fed - dt);
    if (buffs.grime != Grime::None) {
        buffs.grimeTime -= dt;
        if (buffs.grimeTime <= 0.0f) { buffs.grime = Grime::None; buffs.grimeTime = 0.0f; }
    }
    // Attack cooldown decay.
    attackCooldown_ = std::max(0.0f, attackCooldown_ - dt);
    swatTime_ += dt;
    float grimeAmt = buffs.grime == Grime::None ? 0.0f : std::clamp(buffs.grimeTime / 15.0f, 0.0f, 1.0f) * 0.9f;
    furNow = glm::mix(furBase, grimeColor(buffs.grime), grimeAmt);
}

void Player::ride(float dt, float time, const glm::vec3& root, float bikeYaw, float lean, float pitch,
                  const glm::vec3& bikeVel, float bikeGroundY, const World& world) {
    tickTimers(dt, time);
    riding = true;
    pos = root;
    yaw = bikeYaw;
    vel = bikeVel;
    rideLean_ = lean;
    ridePitch_ = pitch;
    groundY = bikeGroundY;
    grounded = true;
    crouching = crouchToggled = climbing = wallPress = sprinting = false;
    action = Action::None;
    height = kStandH;
    speedNow_ = glm::length(glm::vec2(bikeVel.x, bikeVel.z));
    visualOffset_ = glm::vec3(0.0f);
    updateStats(dt);
    updateVisibility(world);
    noise = 1.0f;   // a two-stroke is not subtle
}

void Player::dismount(const glm::vec3& at, float facing) {
    riding = false;
    pos = at;
    yaw = facing;
    vel = glm::vec3(0.0f);
    grounded = true;
    rideLean_ = ridePitch_ = 0.0f;
    speedNow_ = 0.0f;
}

void Player::update(float dt, float time, const PlayerInput& in, World& world) {
    tickTimers(dt, time);
    riding = false;

    // Crouch: Ctrl = hold, C = toggle. Forced while something is overhead (under a car).
    if (in.crouchToggle) crouchToggled = !crouchToggled;
    if (!in.crouchHeld) crouchSuppressed_ = false;   // a lunge overrides Ctrl until it's released
    bool wantCrouch = (in.crouchHeld && !crouchSuppressed_) || crouchToggled;
    glm::vec2 xz(pos.x, pos.z);
    float ceil = world.ceilingAbove(xz, kRadius * 0.9f, pos.y + 0.05f, pos.y + kStandH);
    bool blocked = ceil < pos.y + kStandH;
    bool wasCrouching = crouching;
    crouching = !climbing && (wantCrouch || blocked);
    height = crouching ? kCrouchH : kStandH;

    // Crouch/sprint interaction:
    // - Crouching disables sprinting.
    // - Releasing crouch (stand up) keeps sprint off → normal walk.
    // - Pressing shift while crouched → clear crouch, start sprinting with lunge.
    if (crouching && !wasCrouching) {
        // Just crouched → disable sprinting.
        sprinting = false;
    } else if (!crouching && wasCrouching) {
        // Just stood up → sprint off (normal walk), unless shift triggered lunge.
        // (lunge sets sprinting=true below)
        sprinting = false;
    }

    // Shift toggles sprint. It stays on (walking, standing still, climbing, smoking...) until Shift is
    // pressed again or the cat crouches. Shift while crouched is a lunge out of the crouch into a sprint.
    bool shiftDown = in.sprint;
    if (shiftDown && !shiftHeld_) {
        if (crouching && !blocked && action == Action::None && !climbing) {
            crouchToggled = false;
            crouchSuppressed_ = in.crouchHeld;
            crouching = false;
            height = kStandH;
            sprinting = true;
            lungeSpeed_ = 8.0f;
        } else if (!crouching) {
            sprinting = !sprinting;
        }
        // Under a car or porch (blocked): no room to lunge; stay crouched.
    }
    shiftHeld_ = shiftDown;

    glm::vec2 wish(0.0f);
    if (action != Action::None) {
        updateAction(dt, in);
        // Don't reset sprinting preference when action starts — it persists.
        moveAndCollide(dt, glm::vec2(0.0f), world);
    } else if (climbing) {
        updateClimb(dt, in, world);
    } else {
        glm::vec2 f(in.camForward.x, in.camForward.z), r(in.camRight.x, in.camRight.z);
        wish = f * in.move.y + r * in.move.x;
        if (glm::length(wish) > 1.0f) wish = glm::normalize(wish);
        if (in.jump && grounded) {
            // Space while pushing into a tree trunk = start climbing.
            glm::vec2 fwd = glm::length(wish) > 0.1f ? glm::normalize(wish) : glm::vec2(std::sin(yaw), std::cos(yaw));
            for (const Contact& c : contacts_) {
                const Box& b = world.boxes()[size_t(c.box)];
                if ((b.flags & COL_CLIMBABLE) && glm::dot(fwd, -c.normal) > 0.3f) {
                    climbing = true;
                    climbBox_ = c.box;
                    vel = glm::vec3(0.0f);
                    grounded = false;
                    wallPress = false;
                    break;
                }
            }
            // Space while pressed against something low enough (fence, porch edge, car) = clamber up.
            bool mantled = !climbing && glm::length(wish) > 0.1f && tryMantle(glm::normalize(wish), world);
            if (!climbing && !mantled && !blocked) {
                vel.y = sprinting ? kSprintJump : kJump;
                grounded = false;
                wallPress = false;
            }
        }
        if (climbing) {
            PlayerInput grab = in;
            grab.jump = false;   // the Space that started the climb must not also kick off the trunk
            updateClimb(dt, grab, world);
        } else {
            moveAndCollide(dt, wish, world);
        }
    }

    // Wall press (MGS-style): push into a tall surface for a moment while walking/sneaking.
    if (grounded && !climbing && action == Action::None && !isSprinting()) {
        glm::vec2 p(pos.x, pos.z);
        if (!wallPress) {
            bool pushing = false;
            glm::vec2 n(0.0f);
            if (glm::length(wish) > 0.1f) {
                glm::vec2 wn = glm::normalize(wish);
                for (const Contact& c : contacts_) {
                    const Box& b = world.boxes()[size_t(c.box)];
                    if (b.mx.y > pos.y + 0.45f && !(b.flags & COL_CLIMBABLE) && glm::dot(wn, -c.normal) > 0.7f) {
                        pushing = true;
                        n = c.normal;
                    }
                }
            }
            wallTimer_ = pushing ? wallTimer_ + dt : 0.0f;
            if (wallTimer_ > 0.3f) { wallPress = true; wallNormal_ = n; }
        } else {
            glm::vec2 n;
            glm::vec3 c;
            bool near = world.nearestWall(p, pos.y, pos.y + height, kRadius + 0.08f, &c, &n);
            if (!near || glm::dot(wish, wallNormal_) > 0.5f) { wallPress = false; wallTimer_ = 0.0f; }
            else wallNormal_ = n;
        }
    } else {
        wallPress = false;
        wallTimer_ = 0.0f;
    }

    if (evLanded && evLandSpeed > 7.0f) addAdrenaline(8.0f);
    updateStats(dt);
    updateVisibility(world);

    // Noise (FUTURE(AI): guards/dogs/neighbours sample this for hearing checks)
    float n = 0.0f;
    if (climbing) n = 0.25f * std::fabs(in.move.y);
    else if (grounded && action == Action::None) {
        // Sprint effects only when actually moving (not idle or crouched).
        if (isSprinting()) n = 0.9f;
        else if (crouching) n = 0.08f * std::min(1.0f, speedNow_ / kSneak);
        else n = 0.3f * std::min(1.0f, speedNow_ / kWalk);
        if (speedNow_ > 0.1f) {
            if (vis.inTallGrass) n = n * 1.4f + 0.05f;
            if (vis.inBush) n = n * 1.6f + 0.08f;
        }
    }
    landNoise_ *= std::exp(-dt * 3.0f);
    if (evLanded) landNoise_ = std::max(landNoise_, std::min(1.0f, evLandSpeed / 8.0f));
    noise = std::clamp(std::max(n, landNoise_), 0.0f, 1.0f);

    // Decay lunge speed boost.
    if (lungeSpeed_ > 0.0f) {
        lungeSpeed_ -= dt * 8.0f;
        if (lungeSpeed_ < 0.0f) lungeSpeed_ = 0.0f;
    }

    visualOffset_ *= std::exp(-dt * 14.0f);
}

// ============================================================================
void Player::moveAndCollide(float dt, const glm::vec2& wishIn, const World& world) {
    glm::vec2 wish = wishIn;
    float speed = crouching ? kSneak : (sprinting ? kSprint : kWalk);
    // Lunge: temporary speed override when lunging out of crouch.
    if (lungeSpeed_ > 0.01f) speed = std::max(speed, lungeSpeed_);   // burst on top of sprint, never slower
    speed *= stats.speedMult;
    glm::vec2 tangent(-wallNormal_.y, wallNormal_.x);
    if (wallPress) {
        wish = tangent * glm::dot(wish, tangent);
        speed = kSneak * 1.1f;
    }
    glm::vec2 target = wish * speed;
    float accel = grounded ? (sprinting ? 9.0f : 14.0f) : 2.5f;
    glm::vec2 hv(vel.x, vel.z);
    // Lunge: instant speed burst, no smoothing.
    if (lungeSpeed_ > 0.01f && glm::length(wish) > 0.1f) {
        hv = target;
    } else {
        hv += (target - hv) * (1.0f - std::exp(-accel * dt));
    }
    if (wallPress) hv -= wallNormal_ * 0.3f;   // stay glued to the wall

    if (glm::length(wish) > 0.1f) {
        float targetYaw = std::atan2(wish.x, wish.y);
        yaw = approachAngle(yaw, targetYaw, 10.0f * dt);
    }

    // ---- Horizontal ----
    glm::vec2 p(pos.x, pos.z);
    p += hv * dt;
    contacts_.clear();
    float yMin = pos.y + (grounded ? kStep : 0.03f);
    world.resolveCircle(p, kRadius, yMin, pos.y + height, &contacts_);
    for (const Contact& c : contacts_) {
        float vn = glm::dot(hv, c.normal);
        if (vn < 0.0f) hv -= c.normal * vn;
    }
    pos.x = p.x;
    pos.z = p.y;
    vel.x = hv.x;
    vel.z = hv.y;
    speedNow_ = glm::length(glm::vec2(hv)) * (wallPress ? 1.0f : 1.0f);
    if (wallPress) speedNow_ = std::fabs(glm::dot(hv, tangent));
    float strideLen = sprinting ? 0.9f : (crouching ? 0.28f : 0.4f);
    gaitPhase_ = std::fmod(gaitPhase_ + dt * speedNow_ / strideLen, 1.0f);

    // ---- Mantle / grab while airborne ----
    if (!grounded && glm::length(wish) > 0.1f) {
        glm::vec2 wn = glm::normalize(wish);
        for (const Contact& c : contacts_) {
            const Box& b = world.boxes()[size_t(c.box)];
            if ((b.flags & COL_CLIMBABLE) && glm::dot(wn, -c.normal) > 0.3f) {
                climbing = true;
                climbBox_ = c.box;
                vel = glm::vec3(0.0f);
                return;
            }
        }
        if (tryMantle(wn, world)) return;
    }

    // ---- Vertical ----
    vel.y -= kGravity * dt;
    float newY = pos.y + vel.y * dt;
    glm::vec2 q(pos.x, pos.z);
    if (vel.y > 0.0f) {
        float c = world.ceilingAbove(q, kRadius * 0.8f, pos.y + height - 0.02f, newY + height);
        if (c < newY + height) { newY = c - height; vel.y = 0.0f; }
    }
    float support = world.supportHeight(q, kRadius * 0.7f, pos.y + kStep);
    groundY = support;
    bool was = grounded;
    if (newY <= support) {
        if (!was && vel.y < -1.0f) { evLanded = true; evLandSpeed = -vel.y; }
        if (was && support - pos.y > 0.02f) visualOffset_.y += pos.y - support;   // smooth step-ups
        newY = support;
        vel.y = 0.0f;
        grounded = true;
    } else if (was && vel.y <= 0.0f && newY - support < kStep) {
        visualOffset_.y += pos.y - support;                                        // stick to curbs / steps going down
        newY = support;
        vel.y = 0.0f;
        grounded = true;
    } else {
        grounded = false;
    }
    pos.y = newY;
    if (pos.y < -5.0f) pos = world.spawnPoint();   // safety net
}

bool Player::tryMantle(const glm::vec2& wn, const World& world) {
    for (const Contact& c : contacts_) {
        const Box& b = world.boxes()[size_t(c.box)];
        float top = b.mx.y;
        if (top <= pos.y + 0.05f || top > pos.y + kMantle || glm::dot(wn, -c.normal) <= 0.35f) continue;
        glm::vec2 bmn(b.mn.x, b.mn.z), bmx(b.mx.x, b.mx.z);
        float inset = std::min(kRadius, 0.5f * std::min(bmx.x - bmn.x, bmx.y - bmn.y));
        glm::vec2 tgt = glm::clamp(c.point - c.normal * inset, bmn, bmx);
        float headroom = world.ceilingAbove(tgt, kRadius * 0.8f, top + 0.01f, top + kCrouchH + 0.02f);
        if (headroom < top + kCrouchH) continue;
        glm::vec3 np(tgt.x, top, tgt.y);
        visualOffset_ += pos - np;
        pos = np;
        vel = glm::vec3(vel.x * 0.3f, 0.0f, vel.z * 0.3f);
        grounded = true;
        groundY = top;
        return true;
    }
    return false;
}

// ============================================================================
void Player::updateClimb(float dt, const PlayerInput& in, const World& world) {
    if (climbBox_ < 0 || climbBox_ >= int(world.boxes().size())) { climbing = false; return; }
    const Box& b = world.boxes()[size_t(climbBox_)];
    glm::vec2 c((b.mn.x + b.mx.x) * 0.5f, (b.mn.z + b.mx.z) * 0.5f);
    float half = (b.mx.x - b.mn.x) * 0.5f;
    glm::vec2 p(pos.x, pos.z);
    glm::vec2 n = p - c;
    n = glm::length(n) > 1e-4f ? glm::normalize(n) : glm::vec2(0, 1);

    float ang = std::atan2(n.y, n.x) + in.move.x * 1.6f * dt;   // A/D circles the trunk
    n = {std::cos(ang), std::sin(ang)};
    p = c + n * (half + kRadius + 0.01f);
    pos.x = p.x;
    pos.z = p.y;
    pos.y += in.move.y * kClimbSpeed * dt;
    yaw = std::atan2(-n.x, -n.y);
    vel = glm::vec3(0.0f);
    speedNow_ = std::fabs(in.move.y) * kClimbSpeed;
    gaitPhase_ = std::fmod(gaitPhase_ + dt * std::fabs(in.move.y) * 2.5f, 1.0f);
    grounded = false;
    contacts_.clear();

    if (pos.y + kStandH >= b.mx.y) {   // reached the crotch: hop onto the platform
        float top = world.supportHeight(c, 0.3f, b.mx.y + 0.6f);
        glm::vec3 np(c.x + n.x * 0.35f, top, c.y + n.y * 0.35f);
        visualOffset_ += pos - np;
        pos = np;
        climbing = false;
        grounded = true;
        return;
    }
    float floorY = world.supportHeight(p, kRadius * 0.7f, pos.y + 0.01f);
    if (pos.y <= floorY) {
        pos.y = floorY;
        if (in.move.y < 0.0f) { climbing = false; grounded = true; }
    }
    groundY = floorY;
    if (in.jump) {   // kick off the trunk
        climbing = false;
        vel = glm::vec3(n.x * 2.5f, 3.2f, n.y * 2.5f);
        yaw = std::atan2(n.x, n.y);
    }
}

// ============================================================================
void Player::updateAction(float dt, const PlayerInput& in) {
    float prev = actionTime;
    actionTime += dt;
    const float T = actionTime;
    bool cancel = glm::length(in.move) > 0.5f || in.jump;

    switch (action) {
    case Action::Smoking: {
        if (prev < 0.9f && T >= 0.9f) evLightUp = true;
        for (float pt : kPuffTimes)
            if (prev < pt + 0.7f && T >= pt + 0.7f) evExhale = true;
        bool done = T >= kSmokeDuration;
        if (done || (cancel && T > 1.0f)) {
            // A full cigarette = 30 s of "COOL". Stubbing out early gives a partial buff.
            float frac = std::min(1.0f, T / kSmokeDuration);
            buffs.cool = std::max(buffs.cool, 30.0f * frac);
            addAdrenaline(-20.0f * frac);
            evFinishedSmoke = true;
            action = Action::None;
        }
        break;
    }
    case Action::Scratching:
        if (T >= kScratchDuration) {
            stats.storedAttackBonus = std::min(0.6f, stats.storedAttackBonus + 0.15f);
            evFinishedScratch = true;
            action = Action::None;
        }
        break;
    case Action::Picking:
        if (T >= kPickDuration) { evFinishedPick = true; action = Action::None; }
        else if (cancel && T > 0.3f) action = Action::None;
        break;
    default: break;
    }
}

// ============================================================================
void Player::updateStats(float dt) {
    float baseline = buffs.catnip > 0.0f ? 85.0f : (buffs.cool > 0.0f ? 10.0f : 20.0f);
    float& a = stats.adrenaline;
    // Sprint adrenaline only when actually moving (not idle or crouched).
    if (isSprinting()) a += 9.0f * dt;
    else {
        float rate = buffs.catnip > 0.0f ? 0.8f : 0.12f;
        a += (baseline - a) * (1.0f - std::exp(-dt * rate));
    }
    a = std::clamp(a, 0.0f, 100.0f);

    stats.speedMult = 0.85f + 0.35f * a / 100.0f;
    if (buffs.catnip > 0.0f) stats.speedMult *= 1.3f;
    if (buffs.fed > 0.0f) stats.speedMult *= 1.1f;   // a full belly
    stats.attackMult = 1.0f + a / 200.0f + stats.storedAttackBonus + (buffs.catnip > 0.0f ? 0.5f : 0.0f) +
                       (buffs.cool > 0.0f ? 0.05f : 0.0f) + (buffs.fed > 0.0f ? 0.1f : 0.0f);
    stats.stealthMod = 1.0f + std::max(0.0f, a - 60.0f) / 100.0f * 0.75f;   // jittery when wired
    if (buffs.catnip > 0.0f) stats.stealthMod *= 1.3f;
    if (buffs.cool > 0.0f) stats.stealthMod *= 0.9f;                       // steady nerves
}

// ============================================================================
// Visibility: how easily a (future) observer could spot the cat right now.
// ============================================================================
void Player::updateVisibility(const World& world) {
    Visibility v;
    glm::vec2 p(pos.x, pos.z);
    glm::vec3 probe = pos + glm::vec3(0, 0.08f, 0);
    glm::vec3 grassC(0.0f), bushC(0.0f), wallC(0.0f), groundC(0.0f);
    v.crouched = crouching;
    v.inTallGrass = world.inZone(probe, ZoneType::TallGrass, &grassC);
    v.inBush = world.inZone(probe, ZoneType::Bush, &bushC);
    v.underCover = world.overheadCover(p, pos.y + height, 2.5f);
    v.inShade = world.inZone(probe, ZoneType::Shade);
    v.inSun = !v.underCover && !v.inShade && !v.inBush;
    glm::vec2 wn;
    v.againstWall = world.nearestWall(p, pos.y, pos.y + height, kRadius + 0.1f, &wallC, &wn);
    world.supportHeight(p, kRadius * 0.7f, pos.y + 0.02f, &groundC);

    float val = 1.0f;
    if (climbing) val *= 1.1f;
    else if (!grounded) val *= 1.2f;
    else if (action == Action::Smoking) val *= 1.05f;   // ember + smoke plume
    else if (isSprinting()) val *= 1.35f;
    else if (crouching) val *= speedNow_ > 0.1f ? 0.6f : 0.5f;
    else val *= speedNow_ > 0.1f ? 0.95f : 0.85f;

    if (v.inTallGrass) val *= crouching ? 0.3f : 0.55f;
    if (v.inBush) val *= 0.3f;
    if (v.underCover) val *= 0.45f;
    else if (v.inShade) val *= 0.8f;
    else if (v.inSun) val *= 1.1f;
    if (v.againstWall) val *= 0.8f;

    glm::vec3 backdrop = v.againstWall ? wallC : (v.inTallGrass ? grassC : (v.inBush ? bushC : groundC));
    v.camo = std::clamp(1.0f - glm::length(furNow - backdrop) / 0.55f, 0.0f, 1.0f);
    val *= 1.0f - 0.45f * v.camo;
    val *= stats.stealthMod;
    v.value = std::clamp(val, 0.0f, 1.5f);
    vis = v;
}

// ============================================================================
CatPose Player::pose() const {
    CatPose P;
    P.pos = pos + visualOffset_;
    P.yaw = yaw;
    P.time = time_;
    P.fur = furNow;
    float grimeAmt = buffs.grime == Grime::None ? 0.0f : std::clamp(buffs.grimeTime / 15.0f, 0.0f, 1.0f) * 0.75f;
    P.belly = glm::mix(glm::vec3(0.95f, 0.88f, 0.76f), grimeColor(buffs.grime), grimeAmt);
    P.gaitPhase = gaitPhase_;
    const float t = time_;
    float sp = speedNow_;

    if (climbing) {
        P.climb = 1.0f;
        P.tailUp = 0.3f;
        P.earsBack = 0.3f;
    } else if (!grounded) {
        P.airborne = true;
        P.airTuck = std::clamp(vel.y / 4.0f, -1.0f, 1.0f);
        P.bodyPitch = std::clamp(vel.y * 0.08f, -0.4f, 0.4f);
        P.hipHeight = 0.16f;
        P.tailUp = 0.5f;
    } else if (isSprinting()) {
        P.gallop = true;
        P.stride = 0.11f;
        P.lift = 0.05f;
        P.stretch = 1.12f;
        P.hipHeight = 0.16f + 0.012f * std::sin(gaitPhase_ * 4.0f * PI);
        P.bodyPitch = std::sin(gaitPhase_ * 2.0f * PI) * 0.08f;
        P.tailUp = 0.35f;
        P.tailSway = 0.1f;
        P.earsBack = 0.4f;
    } else if (crouching) {
        P.hipHeight = 0.1f;
        P.stride = 0.05f * std::min(1.0f, sp / kSneak);
        P.lift = 0.02f;
        P.earsBack = 0.8f;
        P.tailUp = 0.12f;
        P.tailSway = 0.1f;
        P.headPitch = -0.1f;
    } else {
        P.hipHeight = 0.17f;
        P.stride = 0.07f * std::min(1.0f, sp / kWalk);
        P.lift = 0.035f;
        P.tailUp = 0.62f;
        if (sp < 0.05f) {   // idle: breathe, look around
            P.hipHeight += 0.003f * std::sin(t * 2.5f);
            P.headYaw = std::sin(t * 0.4f) * 0.35f;
            P.tailSway = 0.35f;
        }
    }
    if (wallPress) { P.bodyRoll = 0.1f; P.earsBack = 0.7f; P.headYaw = 0.0f; }
    P.blink = std::fmod(t, 3.7f) < 0.12f ? 1.0f : 0.0f;

    if (riding) {   // tucked in on the bike, ears back in the wind
        P.ride = 1.0f;
        P.rootRoll = rideLean_;
        P.rootPitch = ridePitch_;
        P.hipHeight = 0.165f;
        P.bodyPitch = 0.12f;
        P.stride = 0.0f;
        P.headPitch = -0.05f;
        P.headYaw = 0.0f;
        P.earsBack = std::clamp(speedNow_ / 8.0f, 0.2f, 1.0f);
        P.tailUp = 0.3f;
        P.tailSway = 0.12f;
        return P;
    }
    const float T = actionTime;
    switch (action) {
    case Action::Smoking: {
        P.sit = smooth(0.0f, 0.5f, T) * (1.0f - smooth(kSmokeDuration - 0.4f, kSmokeDuration, T));
        P.cigarette = T > 0.4f;
        P.cigLength = 1.0f - 0.6f * std::clamp((T - 1.0f) / (kSmokeDuration - 1.0f), 0.0f, 1.0f);
        P.ember = T > 0.9f ? 0.35f + 0.1f * std::sin(t * 9.0f) : 0.0f;
        P.pawRaise = bump(0.45f, 1.4f, T);          // flick of the lighter
        for (float pt : kPuffTimes) {
            float inhale = bump(pt, pt + 0.7f, T, 0.25f);
            float exhale = bump(pt + 0.7f, pt + 1.4f, T, 0.25f);
            P.ember = std::max(P.ember, inhale);
            P.headPitch += 0.2f * inhale - 0.08f * exhale;
        }
        P.tailUp = 0.45f;
        P.tailSway = 0.55f;
        P.earsBack = 0.0f;
        P.stride = 0.0f;
        P.blink = 0.45f;                              // heavy-lidded, too cool to care
        break;
    }
    case Action::Scratching:
        P.scratch = bump(0.0f, kScratchDuration, T, 0.3f);
        P.tailUp = 0.9f;
        P.earsBack = 0.2f;
        break;
    case Action::Picking:
        P.sit = bump(0.0f, kPickDuration, T, 0.3f) * 0.6f;
        P.pawRaise = bump(0.2f, kPickDuration, T, 0.3f) * (0.75f + 0.1f * std::sin(t * 18.0f));
        P.headPitch = 0.15f;
        P.earsBack = 0.3f;
        break;
    default: break;
    }
    if (swatting()) {
        P.swat = std::max(swatProgress(), 1e-3f);
        P.swatSide = swatSide_;
        P.earsBack = std::max(P.earsBack, 0.85f * (1.0f - P.swat));
        P.headPitch -= 0.12f * std::sin(P.swat * PI);    // eyes on the target
        P.tailSway = 0.5f;
    }
    return P;
}

} // namespace catops
