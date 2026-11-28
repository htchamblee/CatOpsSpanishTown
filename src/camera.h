// camera.h - third-person chase camera (orbit with mouse, collides with world).
#pragma once

#include <glm/glm.hpp>

namespace catops {

class World;

class ChaseCamera {
public:
    float yaw = 3.14159265f;  // radians; camera sits at target + (sin(yaw), ., cos(yaw)) * dist
    float pitch = 0.32f;      // radians above horizontal
    float sensitivity = 0.0025f;
    float fovY = glm::radians(60.0f);
    int overview = 0;         // F2 cycles: 0 = chase, 1 = high orbit, 2 = near top-down map of the block

    void look(const glm::vec2& mouseDelta);
    void update(float dt, const glm::vec3& focus, float desiredDistance, const World& world);
    void snap(const glm::vec3& focus);

    glm::mat4 view() const;
    glm::mat4 projection(float aspect) const;   // Vulkan clip space (y down, z 0..1)

    glm::vec3 position() const { return position_; }
    glm::vec3 forward() const;      // full 3D look direction
    glm::vec3 flatForward() const;  // xz-plane forward used for movement
    glm::vec3 flatRight() const;

private:
    glm::vec3 position_{0.0f}, target_{0.0f};
    float distance_ = 2.0f;
    bool snapped_ = false;
};

} // namespace catops
