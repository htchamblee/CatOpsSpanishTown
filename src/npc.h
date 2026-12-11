// npc.h - neighbourhood dogs: guard their porches, bark at the cat, flee when hit.
//
// FUTURE(AI): perception (Player::vis / Player::noise), chasing, and humans
// plug in here alongside the dogs.
#pragma once

#include "mesh.h"

#include <glm/glm.hpp>
#include <vector>

namespace catops {

class World;

enum class DogState { Idle, Patrol, Alert, Flee, Routed, Return };

struct Dog {
    // Kinematics (pos = point between the feet, on whatever surface the dog stands on)
    glm::vec3 pos{};
    float yaw = 0.0f;            // 0 = facing +z (south), same convention as the cat
    float speed = 0.0f;          // current ground speed (drives the gait)
    float gaitPhase = 0.0f;

    // Home porch: patrol between two points, reach it via the front steps.
    glm::vec3 patrolA{}, patrolB{};
    glm::vec3 approach{};        // ground point in front of the porch steps
    int patrolTarget = 1;        // 0 = A, 1 = B
    float pauseTimer = 0.0f;     // standing still between patrol legs
    float stuckTimer = 0.0f;
    int returnStage = 0;         // Return: 0 = head for the steps, 1 = climb onto the porch

    DogState state = DogState::Patrol;
    float stateTimer = 0.0f;     // time left in Flee / Alert / Routed
    glm::vec3 fleeDir{};
    float barkCooldown = 3.0f;   // seconds until the dog will bark again
    float tailWag = 0.0f;        // wag phase

    // Look
    glm::vec3 coat{0.62f, 0.45f, 0.27f};
    glm::vec3 markings{0.9f, 0.82f, 0.65f};   // muzzle, chest, paws
    glm::vec3 collar{0.75f, 0.12f, 0.12f};
    bool floppyEars = false;
    float lie = 0.0f;            // 0 = standing, 1 = lying down (smoothed)
    float jaw = 0.0f;            // 0 = closed, 1 = barking (smoothed)

    // Combat
    float armorRating = 0.6f;    // damage multiplier: 0 = takes nothing, 1 = full damage
    float maxHealth = 30.0f;
    float health = 30.0f;
    float hitTimer = 0.0f;       // seconds remaining for the hit flash
};

struct DogHit {
    glm::vec3 pos;               // where to show the damage number
    float damage;
    bool routed;                 // this hit knocked the dog's health to zero
};

class NpcSystem {
public:
    void loadDogs(const std::vector<Dog>& worldDogs) { dogs_ = worldDogs; }

    // Fixed-step update: movement, collision, state machine.
    void update(float dt, const glm::vec3& catPos, const World& world);

    // Make dogs flee from a fast or noisy cat, and bristle at a close, quiet one.
    void reactToCat(const glm::vec3& catPos, float catSpeed, float catNoise);

    // Cat's claw swipe: hits every dog within kAttackRange in a 90-degree arc
    // (45 degrees either side of the cat's facing). Hit dogs take damage and flee.
    static constexpr float kAttackRange = 1.2f;
    std::vector<DogHit> checkAttack(const glm::vec3& catPos, float catYaw, float attackMult);

    void buildOpaque(MeshBuilder& mb, float time) const;

    size_t count() const { return dogs_.size(); }
    const std::vector<Dog>& dogs() const { return dogs_; }
    bool anyBarking() const;

private:
    std::vector<Dog> dogs_;
};

// Procedural dog: articulated legs with a trotting gait, head with an opening
// jaw, ears (pointy or floppy), wagging tail, collar. 'pos' is the ground point.
void buildDogMesh(MeshBuilder& mb, const Dog& d, float time);

} // namespace catops
