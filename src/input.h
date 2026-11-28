// input.h - polled keyboard/mouse state with per-frame edge detection.
#pragma once

#include <glm/glm.hpp>
#include <array>
#include <cstdint>

struct GLFWwindow;

namespace catops {

class Input {
public:
    void init(GLFWwindow* window);
    // Call once per frame after glfwPollEvents().
    void update();

    bool down(int key) const;
    bool pressed(int key) const;   // went down this frame
    bool mouseDown(int button) const;
    bool mousePressed(int button) const;

    glm::vec2 mouseDelta() const { return delta_; }
    float scroll() const { return scrollFrame_; }   // +1 per notch up this frame

    void setCaptured(bool captured);
    bool captured() const { return captured_; }

    // Routed from the GLFW scroll / key callbacks (see Game). Key presses are
    // latched so a tap shorter than one frame is never missed.
    void addScroll(double dy) { scrollAccum_ += float(dy); }
    void latchKey(int key) { if (key >= 0 && key < kMaxKeys) latch_[size_t(key)] = 1; }

private:
    static constexpr int kMaxKeys = 512;
    GLFWwindow* window_ = nullptr;
    std::array<uint8_t, kMaxKeys> cur_{}, prev_{}, latch_{}, tapped_{};
    std::array<uint8_t, 8> mcur_{}, mprev_{};
    double lastX_ = 0, lastY_ = 0;
    bool firstMouse_ = true;
    glm::vec2 delta_{0.0f};
    float scrollAccum_ = 0.0f, scrollFrame_ = 0.0f;
    bool captured_ = false;
};

} // namespace catops
