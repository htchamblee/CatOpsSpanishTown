// npc.h - stray dogs: patrol porches, alert (bark) when cat is near, flee if cat attacks.
#pragma once

#include "mesh.h"

#include <glm/glm.hpp>
#include <vector>

namespace catops {

class World;

// Dog patrol states
enum class DogState { Idle, Patrol, Alert, Flee };

struct Dog {
    glm::vec3 pos{};
    glm::vec3 vel{};
    float yaw = 0.0f;
    float speed = 1.8f;
    float gaitPhase = 0.0f;

    // Patrol: walk between these two points (porch-level).
    glm::vec3 patrolA{}, patrolB{};
    float patrolT = 0.0f;   // 0 = at A, 1 = at B, then reverses
    float patrolDir = 1.0f;

    // Flee: run away from the cat for this many seconds.
    float fleeTimer = 0.0f;
    glm::vec3 fleeDir{};

    DogState state = DogState::Idle;
    float barkTimer = 0.0f; // seconds until next possible bark
    bool alerted = false;
    float tailWag = 0.0f;   // visual tail angle offset

    // Combat
    float armorRating = 0.6f;   // 0 = perfect armor, 1 = no armor
    float hitTimer = 0.0f;      // seconds remaining for hit flash
};

class NpcSystem {
public:
    void addDog(const glm::vec3& pos, const glm::vec3& a, const glm::vec3& b);
    void loadDogs(const std::vector<Dog>& worldDogs);

    // Called once per frame. Updates all dogs, returns noise events.
    void update(float dt, float time, const glm::vec3& catPos, const World& world);

    // Build dog meshes into the dynamic opaque buffer.
    void buildOpaque(MeshBuilder& mb, float time) const;

    // Trigger flee for dogs within range of the cat.
    void reactToCat(const glm::vec3& catPos, float catSpeed, float catNoise);

    // Check if the cat's basic attack (45° arc, 0.2m range) hits any dogs.
    // Returns total damage dealt; also triggers flee and hit flash on hit dogs.
    float checkAttack(const glm::vec3& catPos, float catYaw, float attackMult);

    // Accessors for the last attack result (set by checkAttack).
    float lastDamageDealt() const { return lastDamageDealt_; }
    const glm::vec3& lastHitPos() const { return lastHitPos_; }

    size_t count() const { return dogs_.size(); }

private:
    std::vector<Dog> dogs_;
    float lastDamageDealt_ = 0.0f;   // damage dealt by last attack (for caller)
    glm::vec3 lastHitPos_{};         // hit position for last attack (for caller)
};

// Build a procedural tan/brown dog mesh into the MeshBuilder.
void buildDogMesh(MeshBuilder& mb, const glm::vec3& pos, float yaw,
                  float gaitPhase, float tailAngle, const glm::vec4& color, int mat);

} // namespace catops
