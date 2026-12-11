// effects.cpp
#include "effects.h"
#include "world.h"
#include "text.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace catops {

float Effects::rnd(float a, float b) {
    seed_ = seed_ * 1664525u + 1013904223u;
    return a + (b - a) * float(seed_ >> 8) / float(1u << 24);
}

void Effects::smokeWisp(const glm::vec3& at) {
    Particle p;
    p.pos = at;
    p.vel = {rnd(-0.02f, 0.02f), rnd(0.05f, 0.1f), rnd(-0.02f, 0.02f)};
    p.life = rnd(1.6f, 2.4f);
    p.size0 = 0.008f;
    p.size1 = rnd(0.06f, 0.1f);
    p.color = {0.82f, 0.82f, 0.85f, 0.35f};
    p.buoyancy = 0.06f;
    p.drag = 0.6f;
    emit(p);
}

void Effects::smokePuff(const glm::vec3& at, const glm::vec3& dir) {
    for (int i = 0; i < 14; ++i) {
        Particle p;
        p.pos = at;
        p.vel = dir * rnd(0.25f, 0.5f) + glm::vec3(rnd(-0.06f, 0.06f), rnd(0.02f, 0.12f), rnd(-0.06f, 0.06f));
        p.life = rnd(1.8f, 3.0f);
        p.size0 = 0.02f;
        p.size1 = rnd(0.14f, 0.24f);
        p.color = {0.88f, 0.88f, 0.9f, 0.45f};
        p.buoyancy = 0.08f;
        p.drag = 1.6f;
        p.age = rnd(0.0f, 0.15f);
        emit(p);
    }
}

void Effects::lighterSpark(const glm::vec3& at) {
    for (int i = 0; i < 10; ++i) {
        Particle p;
        p.pos = at;
        p.vel = {rnd(-0.4f, 0.4f), rnd(0.1f, 0.6f), rnd(-0.4f, 0.4f)};
        p.life = rnd(0.2f, 0.45f);
        p.size0 = 0.012f;
        p.size1 = 0.004f;
        p.color = {1.0f, 0.7f, 0.25f, 1.0f};
        p.mat = MAT_EMBER;
        p.buoyancy = -3.0f;
        p.drag = 0.5f;
        emit(p);
    }
    Particle flame;   // brief lighter flame
    flame.pos = at;
    flame.vel = {0, 0.02f, 0};
    flame.life = 0.5f;
    flame.size0 = 0.03f;
    flame.size1 = 0.02f;
    flame.color = {1.0f, 0.75f, 0.3f, 0.9f};
    flame.mat = MAT_EMBER;
    emit(flame);
}

void Effects::sparkle(const glm::vec3& at, const glm::vec3& color) {
    Particle p;
    p.pos = at + glm::vec3(rnd(-0.2f, 0.2f), rnd(0.0f, 0.3f), rnd(-0.2f, 0.2f));
    p.vel = {rnd(-0.05f, 0.05f), rnd(0.1f, 0.3f), rnd(-0.05f, 0.05f)};
    p.life = rnd(0.5f, 0.9f);
    p.size0 = 0.018f;
    p.size1 = 0.0f;
    p.color = glm::vec4(color, 0.9f);
    p.mat = MAT_EMBER;
    emit(p);
}

void Effects::dustBurst(const glm::vec3& at, const glm::vec3& color) {
    for (int i = 0; i < 24; ++i) {
        Particle p;
        p.pos = at + glm::vec3(rnd(-0.12f, 0.12f), rnd(0.0f, 0.15f), rnd(-0.12f, 0.12f));
        p.vel = {rnd(-0.5f, 0.5f), rnd(0.2f, 0.7f), rnd(-0.5f, 0.5f)};
        p.life = rnd(0.6f, 1.2f);
        p.size0 = 0.04f;
        p.size1 = rnd(0.1f, 0.16f);
        p.color = glm::vec4(color, 0.55f);
        p.buoyancy = -0.6f;
        p.drag = 2.5f;
        emit(p);
    }
}

void Effects::throwMouse(const glm::vec3& from, const glm::vec3& vel) {
    ToyMouse m;
    m.pos = from;
    m.vel = vel;
    m.yaw = std::atan2(vel.x, vel.z);
    m.spin = rnd(8.0f, 14.0f);
    mice_.push_back(m);
    // FUTURE(AI): emit a NoiseEvent{pos, loudness} on landing so dogs/humans investigate.
}

int Effects::collectMice(const glm::vec3& catPos) {
    int n = 0;
    for (size_t i = 0; i < mice_.size();) {
        const ToyMouse& m = mice_[i];
        if (m.age > 1.0f && glm::length(m.pos - catPos) < 0.4f) {
            mice_.erase(mice_.begin() + long(i));
            ++n;
        } else {
            ++i;
        }
    }
    return n;
}

void Effects::showDamage(const glm::vec3& pos, float amount) {
    DamageNumber dn;
    dn.pos = pos;
    dn.value = amount;
    dn.age = 0.0f;
    dn.life = 1.5f;
    if (damageNumbers_.size() < 64) {  // cap to prevent overflow
        damageNumbers_.push_back(dn);
    }
}

void Effects::update(float dt, const World& world) {
    const glm::vec3 wind(0.12f, 0.0f, 0.05f);   // gentle river breeze toward the east
    for (Particle& p : particles_) {
        p.age += dt;
        p.vel += glm::vec3(0, p.buoyancy, 0) * dt;
        p.vel += (wind * (p.mat == MAT_SMOKE ? 1.0f : 0.0f) - p.vel) * (1.0f - std::exp(-p.drag * dt)) * 0.5f;
        p.pos += p.vel * dt;
    }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) { return p.age >= p.life; }),
                     particles_.end());

    // Damage numbers: float upward and fade.
    for (DamageNumber& dn : damageNumbers_) {
        dn.age += dt;
        dn.pos.y += dt * 0.25f;  // float upward slowly
    }
    damageNumbers_.erase(std::remove_if(damageNumbers_.begin(), damageNumbers_.end(),
                                        [](const DamageNumber& dn) { return dn.age >= dn.life; }),
                         damageNumbers_.end());

    // Toy mice: simple ballistic projectile with axis-separated bounces.
    const float r = 0.04f;
    for (ToyMouse& m : mice_) {
        m.age += dt;
        if (m.resting) continue;
        int steps = 4;
        float h = dt / float(steps);
        for (int s = 0; s < steps; ++s) {
            m.vel.y -= 9.8f * h;
            for (int axis = 0; axis < 3; ++axis) {
                glm::vec3 np = m.pos;
                np[axis] += m.vel[axis] * h;
                bool hit = world.pointInSolid(np, r) || (axis == 1 && np.y < r);
                if (hit) {
                    if (axis == 1 && m.vel.y < 0.0f) {
                        m.vel.y *= -0.35f;
                        m.vel.x *= 0.7f;
                        m.vel.z *= 0.7f;
                        m.spin *= 0.6f;
                    } else {
                        m.vel[axis] *= -0.4f;
                    }
                } else {
                    m.pos = np;
                }
            }
        }
        m.yaw += m.spin * dt;
        if (glm::length(m.vel) < 0.25f && (world.pointInSolid(m.pos - glm::vec3(0, 0.02f, 0), r) || m.pos.y < r + 0.02f)) {
            m.resting = true;
            m.vel = glm::vec3(0.0f);
        }
    }
}

void Effects::buildOpaque(MeshBuilder& mb) const {
    const glm::vec4 grey = hexColor(0x8E8A86), pink = hexColor(0xF0A0B0);
    for (const ToyMouse& m : mice_) {
        glm::mat4 R = glm::rotate(glm::translate(glm::mat4(1.0f), m.pos), m.yaw, glm::vec3(0, 1, 0));
        mb.ellipsoid(R, {0.025f, 0.022f, 0.045f}, grey, MAT_FUR, 8, 5);
        for (float sx : {-1.0f, 1.0f})
            mb.ellipsoid(glm::translate(R, {sx * 0.015f, 0.02f, 0.025f}), {0.01f, 0.012f, 0.004f}, pink, MAT_FLAT, 5, 3);
        glm::vec3 a = glm::vec3(R * glm::vec4(0, 0, -0.04f, 1)), b = glm::vec3(R * glm::vec4(0.02f, 0.0f, -0.1f, 1));
        mb.limb(a, b, 0.004f, 0.002f, pink, MAT_FLAT, 4);
    }
}

void Effects::buildTransparent(MeshBuilder& mb, const glm::vec3& camPos, const glm::vec3& camRight,
                               const glm::vec3& camUp) const {
    // Back-to-front sort so alpha blending looks right.
    std::vector<const Particle*> order;
    order.reserve(particles_.size());
    for (const Particle& p : particles_) order.push_back(&p);
    std::sort(order.begin(), order.end(), [&](const Particle* a, const Particle* b) {
        return glm::dot(a->pos - camPos, a->pos - camPos) > glm::dot(b->pos - camPos, b->pos - camPos);
    });
    for (const Particle* p : order) {
        float t = p->age / p->life;
        float size = p->size0 + (p->size1 - p->size0) * t;
        glm::vec4 c = p->color;
        c.a *= (1.0f - t) * std::min(1.0f, p->age * 8.0f + 0.2f);
        mb.billboard(p->pos, camRight, camUp, size, c, p->mat);
    }
}

void Effects::buildDamageUI(MeshBuilder& mb, const glm::mat4& viewProj, int screenWidth, int screenHeight) const {
    glm::vec3 R(1.0f, 0.0f, 0.0f);
    glm::vec3 D(0.0f, 1.0f, 0.0f);  // +Y = down in screen space
    const float px = std::max(2.0f, std::round(float(screenHeight) / 720.0f * 3.0f));   // font pixel, scales with resolution

    for (const DamageNumber& dn : damageNumbers_) {
        float t = dn.age / dn.life;
        float fadeIn = std::min(1.0f, dn.age / 0.05f);
        float fadeOut = 1.0f - t;
        float alpha = fadeIn * fadeOut;
        if (alpha < 0.01f) continue;

        // Convert world position to screen X only (horizontal placement).
        glm::vec4 clip = viewProj * glm::vec4(dn.pos, 1.0f);
        if (clip.w <= 0.0f) continue;  // behind camera
        float ndcX = clip.x / clip.w;
        float sx = (ndcX + 1.0f) * 0.5f * float(screenWidth);

        // Screen Y: the projection already flips Y for Vulkan (NDC -1 = top), so map directly.
        // The world position also floats upward; add a little extra screen drift.
        float ndcY = clip.y / clip.w;
        float sy = (ndcY + 1.0f) * 0.5f * float(screenHeight) - dn.age * 40.0f;

        char buf[16];
        std::snprintf(buf, sizeof buf, "%.0f", dn.value);
        float w = textWidth(buf, px) - px;
        glm::vec3 origin(sx - w * 0.5f, sy - 3.5f * px, 0.0f);   // centred on the hit point
        drawText(mb, origin + glm::vec3(px * 0.5f, px * 0.5f, 0.0f), R, D, px, buf, glm::vec4(0.0f, 0.0f, 0.0f, alpha * 0.7f), MAT_UNLIT);
        drawText(mb, origin, R, D, px, buf, glm::vec4(1.0f, 0.85f, 0.3f, alpha), MAT_UNLIT);
    }
}

} // namespace catops
