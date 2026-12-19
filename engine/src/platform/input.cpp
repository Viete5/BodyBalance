#include "platform/input.hpp"

#include <GLFW/glfw3.h>

namespace engine::platform {

namespace {

int to_glfw_key(Key key) {
    switch (key) {
        case Key::Escape:
            return GLFW_KEY_ESCAPE;
        case Key::F11:
            return GLFW_KEY_F11;
        case Key::Count:
            return GLFW_KEY_UNKNOWN;
    }

    return GLFW_KEY_UNKNOWN;
}

int to_glfw_mouse_button(MouseButton button) {
    switch (button) {
        case MouseButton::Left:
            return GLFW_MOUSE_BUTTON_LEFT;
        case MouseButton::Right:
            return GLFW_MOUSE_BUTTON_RIGHT;
        case MouseButton::Middle:
            return GLFW_MOUSE_BUTTON_MIDDLE;
    }

    return GLFW_MOUSE_BUTTON_LEFT;
}

}  // namespace

Input::~Input() {
    if (window) {
        glfwSetCursorPosCallback(window, nullptr);
        glfwSetMouseButtonCallback(window, nullptr);
        glfwSetScrollCallback(window, nullptr);
        glfwSetWindowUserPointer(window, nullptr);
    }
}

void Input::attach(GLFWwindow* window) {
    if (!window || this->window) {
        return;
    }
    this->window = window;
    double x = 0;
    double y = 0;
    glfwGetCursorPos(window, &x, &y);
    last_x = static_cast<float>(x);
    last_y = static_cast<float>(y);

    glfwSetWindowUserPointer(window, this);
    glfwSetCursorPosCallback(window, cursor_position_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetScrollCallback(window, scroll_callback);
}

void Input::begin_frame() {
    previous_keys = current_keys;
    pressed_buttons.fill(false);
    scroll_y = 0;
    delta_x = 0.0f;
    delta_y = 0.0f;
}

void Input::update_key_states() {
    if (!window) {
        return;
    }

    for (std::size_t index = 0; index < current_keys.size(); ++index) {
        const Key key = static_cast<Key>(index);
        current_keys[index] = glfwGetKey(window, to_glfw_key(key)) == GLFW_PRESS;
    }
}

bool Input::is_key_down(Key key) const {
    const auto index = static_cast<std::size_t>(key);
    return index < current_keys.size() && current_keys[index];
}

bool Input::is_key_pressed(Key key) const {
    const auto index = static_cast<std::size_t>(key);
    return is_key_down(key) && !previous_keys[index];
}

bool Input::is_mouse_button_down(MouseButton button) const {
    if (!window) {
        return false;
    }

    return glfwGetMouseButton(window, to_glfw_mouse_button(button)) == GLFW_PRESS;
}

bool Input::is_mouse_button_pressed(MouseButton button) const {
    return pressed_buttons[static_cast<std::size_t>(button)];
}

float Input::get_mouse_delta_x() const {
    return delta_x;
}

float Input::get_mouse_delta_y() const {
    return delta_y;
}

void Input::cursor_position_callback(GLFWwindow* window, double x, double y) {
    auto* input = static_cast<Input*>(glfwGetWindowUserPointer(window));
    if (!input) {
        return;
    }

    const auto mouse_x = static_cast<float>(x);
    const auto mouse_y = static_cast<float>(y);
    input->delta_x += mouse_x - input->last_x;
    input->delta_y += input->last_y - mouse_y;
    input->last_x = mouse_x;
    input->last_y = mouse_y;
}

void Input::mouse_button_callback(GLFWwindow* window, int button, int action, int) {
    auto* input = static_cast<Input*>(glfwGetWindowUserPointer(window));
    if (input && action == GLFW_PRESS && button >= GLFW_MOUSE_BUTTON_LEFT &&
        button <= GLFW_MOUSE_BUTTON_MIDDLE) {
        input->pressed_buttons[static_cast<std::size_t>(button)] = true;
    }
}

void Input::scroll_callback(GLFWwindow* window, double, double y) {
    auto* input = static_cast<Input*>(glfwGetWindowUserPointer(window));
    if (input) {
        input->scroll_y += static_cast<float>(y);
    }
}

}  // namespace engine::platform
