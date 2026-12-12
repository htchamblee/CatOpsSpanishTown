// bike.h - a cat-sized dirt bike for getting around the map quickly.
//
// B summons it under the kitten and she rides off; B again hops off and leaves it parked,
// and B near it climbs back on. W/S throttle and brake (S reverses when stopped), A/D steer,
// Shift for a top-speed boost, Space to hop, hold the left mouse button to wheelie. It is loud: every dog and skittish cat hears it.
// For testing and inspecting the map. FUTURE(SECRET): gate behind a hidden unlock
// (Game::bikeUnlocked_).
#pragma once

#include "mesh.h"

#include <glm/glm.hpp>
#include <cmath>

namespace catops {

class World;

struct BikeInput {
    float throttle = 0.0f;   // -1 brake/reverse .. 1 full throttle
    float steer = 0.0f;      // -1 left .. 1 right
    bool boost = false;
    bool jump = false;
    bool wheelie = false;    // held: lift the front wheel and balance on the back one
};

class DirtBike {
public:
    static constexpr float kWheelR = 0.11f, kWheelBase = 0.52f;
    static constexpr float kRadius = 0.27f;          // collision circle
    static constexpr float kTop = 15.0f, kBoostTop = 30.0f, kReverse = 3.0f;

    // Put the bike at p (ground under it), facing yaw.
    void place(const glm::vec3& p, float yaw, const World& world);
    void update(float dt, const BikeInput& in, const World& world);

    // Where the rider's feet frame sits (world) and how it is tilted.
    glm::vec3 riderRoot() const;
    glm::vec3 forward() const { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }
    glm::vec3 exhaustTip() const;
    glm::vec3 frontWheelBottom() const;
    float totalPitch() const { return pitch + wheelie; }   // nose-up tilt the rider shares
    glm::vec3 velocity() const { return forward() * speed + glm::vec3(0.0f, vy, 0.0f); }

    void buildMesh(MeshBuilder& mb) const;

    bool placed = false, ridden = false;
    glm::vec3 pos{0.0f};       // ground point between the wheels
    float yaw = 0.0f;          // 0 = facing +z, like the cat
    float speed = 0.0f;        // m/s along forward (negative = reversing)
    float vy = 0.0f;
    bool grounded = true;
    float lean = 0.0f;         // roll into turns (radians, + = leaning right)
    float pitch = 0.0f;        // nose up in the air (radians), about the middle of the bike
    float wheelie = 0.0f;      // nose up about the rear axle (radians): the back wheel stays planted
    float wheelieVel = 0.0f;
    float wheelieClock = 0.0f; // drives the balance wobble
    float frontSlam = 0.0f;    // set on the step the front wheel drops back hard (for dust)
    float wheelSpin = 0.0f;
    float throttleNow = 0.0f;  // for exhaust puffs
    float visY = 0.0f;         // smoothed height for drawing (curbs and steps don't snap)
    float landSpeed = 0.0f;    // set on the step it touches down (for dust)
};

} // namespace catops
