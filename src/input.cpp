// input.cpp
#include "input.h"

#include <GLFW/glfw3.h>

namespace catops {

void Input::init(GLFWwindow* window) {
    window_ = window;
    if (glfwRawMouseMotionSupported()) glfwSetInputMode(window_, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    setCaptured(true);
}

void Input::update() {
    prev_ = cur_;
    mprev_ = mcur_;
    for (int k = GLFW_KEY_SPACE; k <= GLFW_KEY_LAST && k < kMaxKeys; ++k)
        cur_[size_t(k)] = glfwGetKey(window_, k) == GLFW_PRESS ? 1 : 0;
    tapped_ = latch_;
    latch_.fill(0);
    for (int b = 0; b < 8; ++b) mcur_[size_t(b)] = glfwGetMouseButton(window_, b) == GLFW_PRESS ? 1 : 0;

    double x, y;
    glfwGetCursorPos(window_, &x, &y);
    if (firstMouse_) { lastX_ = x; lastY_ = y; firstMouse_ = false; }
    delta_ = captured_ ? glm::vec2(float(x - lastX_), float(y - lastY_)) : glm::vec2(0.0f);
    lastX_ = x; lastY_ = y;

    scrollFrame_ = scrollAccum_;
    scrollAccum_ = 0.0f;
}

bool Input::down(int key) const { return key >= 0 && key < kMaxKeys && cur_[size_t(key)]; }
bool Input::pressed(int key) const {
    if (key < 0 || key >= kMaxKeys) return false;
    return tapped_[size_t(key)] || (cur_[size_t(key)] && !prev_[size_t(key)]);
}
bool Input::mouseDown(int b) const { return b >= 0 && b < 8 && mcur_[size_t(b)]; }
bool Input::mousePressed(int b) const { return b >= 0 && b < 8 && mcur_[size_t(b)] && !mprev_[size_t(b)]; }

void Input::setCaptured(bool c) {
    captured_ = c;
    glfwSetInputMode(window_, GLFW_CURSOR, c ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    firstMouse_ = true;
}

} // namespace catops
