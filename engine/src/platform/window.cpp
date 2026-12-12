#include "platform/window.hpp"

#include <GLFW/glfw3.h>
#include <cstdio>

namespace engine::platform {

Window::~Window() {
    destroy();
}

bool Window::create(const char* title, unsigned int scr_width, unsigned int scr_height) {
    if (window) {
        return false;
    }
    glfwSetErrorCallback([](int code, const char* message) {
        std::fprintf(stderr, "GLFW %d: %s\n", code, message);
    });
    if (!glfwInit()) {
        return false;
    }
    glfw_initialized = true;
#ifdef __APPLE__
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
#endif
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    windowed_width = static_cast<int>(scr_width);
    windowed_height = static_cast<int>(scr_height);

    window = glfwCreateWindow(scr_width, scr_height, title, nullptr, nullptr);
    if (window == nullptr) {
        destroy();
        return false;
    }

    glfwMakeContextCurrent(window);
    glfwGetWindowPos(window, &windowed_pos_x, &windowed_pos_y);
    glfwSetWindowSizeLimits(window, 680, 460, GLFW_DONT_CARE, GLFW_DONT_CARE);
    update_framebuffer_size();
    return true;
}

void Window::destroy() {
    if (window) {
        glfwDestroyWindow(window);
        window = nullptr;
    }
    if (glfw_initialized) {
        glfwTerminate();
        glfw_initialized = false;
    }
    is_fullscreen = false;
}

bool Window::should_close() const {
    return glfwWindowShouldClose(window);
}

void Window::set_should_close(bool value) {
    glfwSetWindowShouldClose(window, value ? GLFW_TRUE : GLFW_FALSE);
}

unsigned int Window::get_height() const {
    return window_height;
}

unsigned int Window::get_width() const {
    return window_width;
}

float Window::get_aspect_ratio() const {
    if (framebuffer_height == 0) {
        return 1.0f;
    }

    return static_cast<float>(framebuffer_width) / static_cast<float>(framebuffer_height);
}

GLFWwindow* Window::get_window() const {
    return window;
}

bool Window::get_is_fullscreen() const {
    return is_fullscreen;
}

void Window::toggle_fullscreen() {
    if (!window) {
        return;
    }

    if (!is_fullscreen) {
        glfwGetWindowPos(window, &windowed_pos_x, &windowed_pos_y);
        glfwGetWindowSize(window, &windowed_width, &windowed_height);

        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        if (!monitor) {
            return;
        }

        const GLFWvidmode* mode = glfwGetVideoMode(monitor);
        if (!mode) {
            return;
        }

        glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);

        is_fullscreen = true;
        update_framebuffer_size();
        return;
    }

    glfwSetWindowMonitor(window, nullptr, windowed_pos_x, windowed_pos_y, windowed_width, windowed_height, 0);

    is_fullscreen = false;
    update_framebuffer_size();
}

void Window::set_cursor_disabled(bool value) {
    if (!window) {
        return;
    }

    glfwSetInputMode(window, GLFW_CURSOR, value ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
}

void Window::update_framebuffer_size() {
    int width = 0;
    int height = 0;
    glfwGetWindowSize(window, &width, &height);
    window_width = static_cast<unsigned int>(width);
    window_height = static_cast<unsigned int>(height);
    glfwGetFramebufferSize(window, &width, &height);
    framebuffer_width = static_cast<unsigned int>(width);
    framebuffer_height = static_cast<unsigned int>(height);
}

unsigned int Window::get_framebuffer_width() const { return framebuffer_width; }
unsigned int Window::get_framebuffer_height() const { return framebuffer_height; }

void Window::resize(int width, int height) {
    glfwSetWindowSize(window, width, height);
    update_framebuffer_size();
}

void Window::set_swap_interval(int interval) {
    glfwSwapInterval(interval);
}

void Window::wait_events(double seconds) const {
    glfwWaitEventsTimeout(seconds);
}

void Window::swap_buffers() {
    glfwSwapBuffers(window);
}

void Window::poll_events() {
    glfwPollEvents();
    update_framebuffer_size();
}

}  // namespace engine::platform
