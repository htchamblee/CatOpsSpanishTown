// bike.cpp - the cat-sized dirt bike: arcade handling, world collision, procedural mesh.
#include "bike.h"
#include "world.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

namespace catops {

namespace {
const float PI = 3.14159265f;
const float kStepUp = 0.3f;     // rolls up curbs and single stair steps
const float kGravity = 14.0f;
const glm::vec3 AX(1, 0, 0), AY(0, 1, 0), AZ(0, 0, 1);
glm::vec3 xfp(const glm::mat4& m, const glm::vec3& p) { return glm::vec3(m * glm::vec4(p, 1.0f)); }
float expApproach(float v, float target, float rate, float dt) { return v + (target - v) * (1.0f - std::exp(-rate * dt)); }
}

void DirtBike::place(const glm::vec3& p, float y, const World& world) {
    glm::vec2 q(p.x, p.z);
    world.resolveCircle(q, kRadius, p.y + kStepUp, p.y + 0.8f, nullptr);
    pos = {q.x, world.supportHeight(q, 0.2f, p.y + kStepUp), q.y};
    visY = pos.y;
    yaw = y;
    speed = vy = lean = pitch = wheelie = wheelieVel = 0.0f;
    grounded = true;
    placed = true;
}

void DirtBike::update(float dt, const BikeInput& in, const World& world) {
    landSpeed = 0.0f;
    frontSlam = 0.0f;
    const float throttle = ridden ? std::clamp(in.throttle, -1.0f, 1.0f) : 0.0f;
    const float steer = ridden ? std::clamp(in.steer, -1.0f, 1.0f) : 0.0f;
    throttleNow = expApproach(throttleNow, std::fabs(throttle), 6.0f, dt);

    // ---- Longitudinal: engine, brakes, drag (little grip in the air) ----
    const float grip = grounded ? 1.0f : 0.15f;
    const float top = in.boost && ridden ? kBoostTop : kTop;
    if (throttle > 0.0f) {
        if (speed < 0.0f) speed = std::min(0.0f, speed + 16.0f * dt * grip);                  // braking out of reverse
        else speed += throttle * (in.boost ? 14.0f : 8.0f) * dt * grip * std::max(0.25f, 1.0f - speed / top);
    } else if (throttle < 0.0f) {
        if (speed > 0.2f) speed = std::max(0.0f, speed - 18.0f * dt * grip);                  // brake
        else speed = std::max(-kReverse, speed + throttle * 4.0f * dt * grip);                 // reverse
    } else {
        float drag = (1.2f + 0.015f * speed * speed) * dt * grip;
        speed = speed > 0.0f ? std::max(0.0f, speed - drag) : std::min(0.0f, speed + drag);
    }
    if (speed > top) speed = std::max(top, speed - 10.0f * dt);   // boost released

    // ---- Steering: tighter at low speed, lazier when flat out ----
    const float steerRate = 2.6f * std::clamp(std::fabs(speed) / 2.0f, 0.0f, 1.0f) / (1.0f + std::fabs(speed) * 0.05f);
    const float frontGrip = 1.0f - 0.55f * std::clamp(wheelie / 0.4f, 0.0f, 1.0f);   // front wheel up: steer by leaning
    const float yawRate = -steer * steerRate * (speed < 0.0f ? -1.0f : 1.0f) * (grounded ? frontGrip : 0.3f);
    yaw += yawRate * dt;
    const float parkedLean = (!ridden && std::fabs(speed) < 0.3f) ? 0.2f : 0.0f;   // resting on the side stand
    lean = expApproach(lean, std::clamp(-yawRate * std::fabs(speed) * 0.07f, -0.55f, 0.55f) + parkedLean, 8.0f, dt);

    // ---- Horizontal move with collision: slide along walls, lose the speed into them ----
    glm::vec2 f(std::sin(yaw), std::cos(yaw));
    glm::vec2 v = f * speed;
    glm::vec2 p(pos.x, pos.z);
    p += v * dt;
    std::vector<Contact> contacts;
    world.resolveCircle(p, kRadius, pos.y + (grounded ? kStepUp : 0.05f), pos.y + 0.8f, &contacts);
    for (const Contact& c : contacts) {
        float vn = glm::dot(v, c.normal);
        if (vn < 0.0f) v -= c.normal * vn * 1.2f;
    }
    if (!contacts.empty()) speed = glm::dot(v, f);
    pos.x = p.x;
    pos.z = p.y;

    // ---- Vertical: ride up steps, fly off ledges ----
    const float sup = world.supportHeight(p, 0.18f, pos.y + (grounded ? kStepUp : 0.05f));
    if (ridden && in.jump && grounded) {
        vy = 4.6f + std::fabs(speed) * 0.06f;
        grounded = false;
    }
    if (grounded && sup >= pos.y - 0.35f && vy <= 0.0f) {
        pos.y = sup;                                    // follow the ground (small drops stay grounded)
        vy = 0.0f;
    } else {
        grounded = false;
        vy -= kGravity * dt;
        pos.y += vy * dt;
        if (pos.y <= sup) {
            landSpeed = -vy;
            pos.y = sup;
            vy = 0.0f;
            grounded = true;
        }
    }
    pitch = grounded ? expApproach(pitch, 0.0f, 10.0f, dt) : std::clamp(vy * 0.06f, -0.4f, 0.4f);

    // ---- Wheelie: pop the front and balance on the back wheel; let go and it drops ----
    // Needs a bit of forward speed to lift; the balance point wanders so it looks ridden, not locked.
    wheelieClock += dt;
    const float lift = std::clamp((speed - 0.8f) / 2.5f, 0.0f, 1.0f);
    if (ridden && in.wheelie && grounded && lift > 0.0f) {
        const float target = lift * (0.62f + 0.06f * std::sin(wheelieClock * 2.3f) + 0.03f * std::sin(wheelieClock * 5.7f));
        wheelieVel += (55.0f * (target - wheelie) - 9.0f * wheelieVel) * dt;
    } else {
        wheelieVel += (-16.0f * std::cos(wheelie) - 2.0f * wheelieVel) * dt;   // gravity brings the nose down
    }
    wheelie += wheelieVel * dt;
    if (wheelie <= 0.0f) {
        if (wheelieVel < -2.5f && grounded) frontSlam = -wheelieVel;
        wheelie = 0.0f;
        wheelieVel = 0.0f;
    }
    wheelie = std::min(wheelie, 0.85f);
    visY = grounded ? expApproach(visY, pos.y, 18.0f, dt) : pos.y;
    if (std::fabs(visY - pos.y) > 0.5f) visY = pos.y;
    wheelSpin = std::fmod(wheelSpin + speed * dt / kWheelR, 2.0f * PI);
}

namespace {
glm::mat4 bikeFrame(const DirtBike& b) {
    glm::mat4 m = glm::translate(glm::mat4(1.0f), glm::vec3(b.pos.x, b.visY, b.pos.z));
    m = glm::rotate(m, b.yaw, AY);
    m = glm::rotate(m, b.lean, AZ);           // + lean rolls the top to the bike's right (-x local)
    if (b.wheelie > 0.0f) {                   // pivot on the rear axle so the back tyre stays on the ground
        const glm::vec3 axle(0.0f, DirtBike::kWheelR, -DirtBike::kWheelBase * 0.5f);
        m = glm::translate(glm::rotate(glm::translate(m, axle), -b.wheelie, AX), -axle);
    }
    m = glm::rotate(m, -b.pitch, AX);
    return m;
}
}

glm::vec3 DirtBike::frontWheelBottom() const { return xfp(bikeFrame(*this), {0.0f, 0.0f, kWheelBase * 0.5f}); }
glm::vec3 DirtBike::riderRoot() const { return xfp(bikeFrame(*this), {0.0f, 0.19f, -0.05f}); }
glm::vec3 DirtBike::exhaustTip() const { return xfp(bikeFrame(*this), {-0.065f, 0.25f, -0.3f}); }

// ============================================================================
// Mesh. Local frame: +z forward, +y up, origin on the ground between the wheels.
// About 0.75 m long with 0.22 m wheels: a pit bike shrunk to fit a kitten.
// ============================================================================
void DirtBike::buildMesh(MeshBuilder& mb) const {
    const glm::mat4 F = bikeFrame(*this);
    auto P = [&](float x, float y, float z) { return xfp(F, {x, y, z}); };
    const glm::vec4 red = hexColor(0xD8262E), white = hexColor(0xF2F2EE), black = hexColor(0x141414),
                    tyre = hexColor(0x1C1C1E), alloy = hexColor(0xB9BDC2), frame = hexColor(0x2B2D31),
                    chrome = hexColor(0xD4D7DA), seat = hexColor(0x202022), knob = hexColor(0x2A2A2C);

    // ---- Wheels: knobby tyres that visibly turn, alloy hubs, three spokes ----
    for (float wz : {kWheelBase * 0.5f, -kWheelBase * 0.5f}) {
        glm::mat4 W = glm::translate(F, {0.0f, kWheelR, wz});
        W = glm::rotate(W, wheelSpin, AX);
        glm::mat4 tyreM = glm::translate(glm::rotate(W, PI * 0.5f, AZ), {0.0f, -0.024f, 0.0f});
        mb.cylinder(tyreM, kWheelR - 0.008f, kWheelR - 0.008f, 0.048f, tyre, MAT_FLAT, 18, true);
        mb.cylinder(glm::translate(glm::rotate(W, PI * 0.5f, AZ), {0.0f, -0.026f, 0.0f}), 0.075f, 0.075f, 0.052f, black, MAT_FLAT, 14, true);
        mb.cylinder(glm::translate(glm::rotate(W, PI * 0.5f, AZ), {0.0f, -0.03f, 0.0f}), 0.022f, 0.022f, 0.06f, alloy, MAT_METAL, 8, true);
        for (int k = 0; k < 14; ++k) {                       // tread knobs
            float a = float(k) / 14.0f * 2.0f * PI;
            glm::mat4 K = glm::rotate(W, a, AX);
            mb.box(glm::translate(K, {0.0f, kWheelR - 0.004f, 0.0f}), {0.026f, 0.007f, 0.009f}, knob, MAT_FLAT);
        }
        for (int k = 0; k < 3; ++k) {                        // spokes
            float a = float(k) / 3.0f * 2.0f * PI;
            glm::vec3 d(0.0f, std::cos(a), std::sin(a));
            mb.beam(xfp(W, d * 0.02f), xfp(W, d * 0.07f), 0.01f, alloy, MAT_METAL);
        }
    }

    // ---- Fork, frame, swingarm ----
    for (float sx : {-0.034f, 0.034f}) {
        mb.limb(P(sx, 0.36f, 0.16f), P(sx, kWheelR, kWheelBase * 0.5f), 0.012f, 0.01f, chrome, MAT_METAL, 6);   // forks
        mb.limb(P(sx, 0.125f, 0.0f), P(sx, kWheelR, -kWheelBase * 0.5f), 0.011f, 0.009f, alloy, MAT_METAL, 6);  // swingarm
    }
    mb.limb(P(0.0f, 0.34f, 0.15f), P(0.0f, 0.13f, 0.03f), 0.015f, 0.013f, frame, MAT_METAL, 6);      // down tube
    mb.limb(P(0.0f, 0.33f, 0.14f), P(0.0f, 0.27f, -0.2f), 0.012f, 0.011f, frame, MAT_METAL, 6);      // top / seat rail
    mb.limb(P(0.0f, 0.14f, -0.04f), P(0.0f, 0.27f, -0.12f), 0.011f, 0.011f, frame, MAT_METAL, 6);    // seat stay
    mb.limb(P(0.0f, 0.15f, -0.02f), P(0.0f, 0.26f, -0.24f), 0.022f, 0.012f, hexColor(0xD6A21E), MAT_PAINT, 6);   // shock spring

    // ---- Engine, exhaust, pegs ----
    mb.box(glm::translate(F, {0.0f, 0.135f, 0.02f}), {0.042f, 0.048f, 0.06f}, hexColor(0x5A5D62), MAT_METAL);
    mb.box(glm::translate(F, {0.0f, 0.19f, 0.06f}), {0.03f, 0.03f, 0.03f}, hexColor(0x8A8E94), MAT_METAL);   // cylinder head
    mb.limb(P(0.03f, 0.18f, 0.09f), P(-0.05f, 0.15f, 0.06f), 0.009f, 0.009f, chrome, MAT_METAL, 6);
    mb.limb(P(-0.05f, 0.15f, 0.06f), P(-0.065f, 0.22f, -0.12f), 0.01f, 0.012f, chrome, MAT_METAL, 6);
    mb.limb(P(-0.065f, 0.22f, -0.12f), P(-0.065f, 0.25f, -0.29f), 0.018f, 0.016f, hexColor(0x9EA2A8), MAT_METAL, 8);   // silencer
    for (float sx : {-0.07f, 0.07f}) mb.beam(P(sx * 0.5f, 0.12f, -0.04f), P(sx, 0.12f, -0.05f), 0.012f, black, MAT_METAL);

    // ---- Bodywork: tank, shrouds, seat, fenders, number plate ----
    mb.ellipsoid(glm::translate(F, {0.0f, 0.3f, 0.06f}), {0.048f, 0.036f, 0.085f}, red, MAT_PAINT, 10, 6);
    for (float sx : {-1.0f, 1.0f})
        mb.box(glm::rotate(glm::translate(F, {sx * 0.045f, 0.27f, 0.1f}), sx * 0.25f, AY), {0.006f, 0.035f, 0.055f}, white, MAT_PAINT);
    mb.box(glm::rotate(glm::translate(F, {0.0f, 0.3f, -0.1f}), -0.08f, AX), {0.038f, 0.014f, 0.12f}, seat, MAT_FLAT);
    mb.box(glm::rotate(glm::translate(F, {0.0f, 0.255f, 0.27f}), 0.25f, AX), {0.03f, 0.006f, 0.08f}, red, MAT_PAINT);     // front fender
    mb.box(glm::rotate(glm::translate(F, {0.0f, 0.3f, -0.27f}), 0.35f, AX), {0.036f, 0.006f, 0.1f}, red, MAT_PAINT);      // rear fender
    mb.box(glm::rotate(glm::translate(F, {0.0f, 0.34f, 0.2f}), -0.35f, AX), {0.042f, 0.04f, 0.005f}, white, MAT_PAINT);  // number plate
    mb.box(glm::rotate(glm::translate(F, {0.0f, 0.343f, 0.206f}), -0.35f, AX), {0.007f, 0.026f, 0.003f}, black, MAT_FLAT);   // a big "1"
    for (float sx : {-1.0f, 1.0f})
        mb.box(glm::translate(F, {sx * 0.04f, 0.285f, -0.21f}), {0.004f, 0.028f, 0.045f}, white, MAT_PAINT);   // side plates

    // ---- Bars ----
    mb.beam(P(-0.11f, 0.375f, 0.15f), P(0.11f, 0.375f, 0.15f), 0.011f, chrome, MAT_METAL);
    mb.limb(P(0.0f, 0.34f, 0.15f), P(0.0f, 0.375f, 0.15f), 0.013f, 0.013f, frame, MAT_METAL, 6);
    for (float sx : {-1.0f, 1.0f}) mb.limb(P(sx * 0.085f, 0.375f, 0.15f), P(sx * 0.125f, 0.375f, 0.15f), 0.012f, 0.012f, black, MAT_FLAT, 6);
    mb.ellipsoid(glm::translate(F, {0.0f, 0.335f, 0.235f}), {0.02f, 0.016f, 0.008f}, hexColor(0xFFF4C8), MAT_GLOW, 8, 5);   // headlight
}

} // namespace catops
