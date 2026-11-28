// camera.cpp
#include "camera.h"
#include "world.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace catops {

void ChaseCamera::look(const glm::vec2& d) {
    yaw -= d.x * sensitivity;
    pitch += d.y * sensitivity;
    pitch = std::clamp(pitch, -0.45f, 1.35f);
}

glm::vec3 ChaseCamera::flatForward() const { return {-std::sin(yaw), 0.0f, -std::cos(yaw)}; }
glm::vec3 ChaseCamera::flatRight() const { return {std::cos(yaw), 0.0f, -std::sin(yaw)}; }
glm::vec3 ChaseCamera::forward() const { return glm::normalize(target_ - position_); }

void ChaseCamera::snap(const glm::vec3& focus) { target_ = focus; snapped_ = false; }

void ChaseCamera::update(float dt, const glm::vec3& focus, float desiredDistance, const World& world) {
    if (!snapped_) { target_ = focus; distance_ = desiredDistance; snapped_ = true; }
    // Exponential smoothing that is frame-rate independent.
    float kT = 1.0f - std::exp(-dt * 14.0f);
    target_ += (focus - target_) * kT;
    float kD = 1.0f - std::exp(-dt * 5.0f);
    if (overview == 1) desiredDistance = 45.0f;
    if (overview == 2) desiredDistance = 150.0f;
    distance_ += (desiredDistance - distance_) * kD;
    float pitchUsed = overview == 1 ? std::max(pitch, 0.95f) : (overview == 2 ? 1.5f : pitch);

    auto dirFor = [&](float p) {
        return glm::vec3(std::sin(yaw) * std::cos(p), std::sin(p), std::cos(yaw) * std::cos(p));
    };
    glm::vec3 offsetDir = dirFor(pitchUsed);
    float dist = distance_;
    float hit;
    if (!overview) {
        // Pull the camera in front of walls / houses / cars between it and the cat.
        if (world.raycast(target_, offsetDir, dist + 0.2f, hit, COL_NO_CAMERA)) dist = std::max(0.25f, hit - 0.2f);
        // Under a car or porch the normal angle is blocked right away: drop to a low,
        // near-horizontal angle and look along the crawl space instead.
        if (dist < distance_ * 0.5f) {
            for (float lowPitch : {0.12f, 0.03f, 0.0f}) {
                glm::vec3 d = dirFor(lowPitch);
                float lowDist = distance_;
                if (world.raycast(target_, d, lowDist + 0.2f, hit, COL_NO_CAMERA)) lowDist = std::max(0.25f, hit - 0.2f);
                if (lowDist > dist + 0.3f) { offsetDir = d; dist = lowDist; break; }
            }
        }
    }
    position_ = target_ + offsetDir * dist;
    position_.y = std::max(position_.y, 0.06f);
}

glm::mat4 ChaseCamera::view() const { return glm::lookAt(position_, target_, glm::vec3(0, 1, 0)); }

glm::mat4 ChaseCamera::projection(float aspect) const {
    glm::mat4 p = glm::perspective(fovY, aspect, 0.03f, 1500.0f);
    p[1][1] *= -1.0f; // Vulkan's clip-space Y points down
    return p;
}

} // namespace catops
