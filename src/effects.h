// effects.h - particles (cigarette smoke, sparks, catnip sparkles, grime dust)
// and the thrown toy-mouse projectiles.
#pragma once

#include "mesh.h"

#include <glm/glm.hpp>
#include <vector>

namespace catops {

class World;

struct Particle {
    glm::vec3 pos, vel;
    float age = 0.0f, life = 1.0f;
    float size0 = 0.02f, size1 = 0.1f;
    glm::vec4 color{1.0f};
    int mat = MAT_SMOKE;
    float buoyancy = 0.0f;   // upward accel (smoke rises), negative = gravity
    float drag = 1.0f;
};

struct ToyMouse {
    glm::vec3 pos, vel;
    float yaw = 0.0f, spin = 0.0f, age = 0.0f;
    bool resting = false;
};

struct DamageNumber {
    glm::vec3 pos{};     // world position (floats upward)
    float value = 0.0f;  // damage amount to display
    float age = 0.0f;    // time since creation
    float life = 1.5f;   // total lifetime before fading out
};

class Effects {
public:
    void emit(const Particle& p) { if (particles_.size() < maxParticles_) particles_.push_back(p); }
    void smokeWisp(const glm::vec3& at);
    void smokePuff(const glm::vec3& at, const glm::vec3& dir);
    void lighterSpark(const glm::vec3& at);
    void sparkle(const glm::vec3& at, const glm::vec3& color);
    void dustBurst(const glm::vec3& at, const glm::vec3& color);

    void throwMouse(const glm::vec3& from, const glm::vec3& vel);
    // Returns how many resting toy mice the cat picked back up.
    int collectMice(const glm::vec3& catPos);

    // Damage numbers (floating text).
    void showDamage(const glm::vec3& pos, float amount);

    void update(float dt, const World& world);
    void buildOpaque(MeshBuilder& mb) const;
    void buildTransparent(MeshBuilder& mb, const glm::vec3& camPos, const glm::vec3& camRight,
                          const glm::vec3& camUp) const;
    // Build damage numbers as screen-space UI text. Pass viewProj and screen size.
    void buildDamageUI(MeshBuilder& mb, const glm::mat4& viewProj, int screenWidth, int screenHeight) const;

    size_t particleCount() const { return particles_.size(); }
    const std::vector<ToyMouse>& mice() const { return mice_; }
    void setMaxParticles(int n) { maxParticles_ = n < 0 ? 0 : static_cast<size_t>(n); }

private:
    std::vector<Particle> particles_;
    size_t maxParticles_ = 2000;
    std::vector<ToyMouse> mice_;
    std::vector<DamageNumber> damageNumbers_;
    uint32_t seed_ = 12345u;
    float rnd(float a, float b);
};

} // namespace catops
