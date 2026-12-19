#include "platform/window.hpp"

#include <GLFW/glfw3.h>

namespace engine::platform {

namespace {

std::string glfw_error_details() {
    const char* detail = nullptr;
    const int code = glfwGetError(&detail);
    if (code == GLFW_NO_ERROR) return {};
    auto message = " (GLFW " + std::to_string(code) + ")";
    if (detail) {
        message += ": ";
        message += detail;
    }
    return message;
}

}  // namespace

std::expected<void, std::string>
Window::create(const char* title, unsigned int scr_width, unsigned int scr_height) {
    if (window) {
        return std::unexpected(std::string("Окно уже создано"));
    }
    if (!title || !scr_width || !scr_height) {
        return std::unexpected(std::string("Некорректные параметры окна"));
    }
    if (!glfwInit()) {
        return std::unexpected("Ошибка инициализации GLFW" + glfw_error_details());
    }
    glfw_initialized = true;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    window = glfwCreateWindow(static_cast<int>(scr_width), static_cast<int>(scr_height), title, nullptr, nullptr);
    if (!window) {
        auto detail = glfw_error_details();
        destroy();
        return std::unexpected("Ошибка создания окна" + detail);
    }
    glfwMakeContextCurrent(window);
    if (glfwGetCurrentContext() != window) {
        auto detail = glfw_error_details();
        destroy();
        return std::unexpected("Не удалось активировать контекст OpenGL" + detail);
    }
    windowed_width = static_cast<int>(scr_width);
    windowed_height = static_cast<int>(scr_height);
    glfwGetWindowPos(window, &windowed_pos_x, &windowed_pos_y);
    glfwSetWindowSizeLimits(window, 680, 460, GLFW_DONT_CARE, GLFW_DONT_CARE);
    update_framebuffer_size();
    return {};
}

Window::~Window() {
    destroy();
}

void Window::destroy() noexcept {
    if (window) {
        glfwDestroyWindow(window);
        window = nullptr;
    }
    if (glfw_initialized) {
        glfwTerminate();
        glfw_initialized = false;
    }

    window_width = 0;
    window_height = 0;
    framebuffer_width = 0;
    framebuffer_height = 0;
    windowed_pos_x = 0;
    windowed_pos_y = 0;
    windowed_width = 0;
    windowed_height = 0;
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

GLFWwindow* Window::get_window() const {
    return window;
}

bool Window::get_is_fullscreen() const {
    return is_fullscreen;
}

std::expected<void, std::string> Window::toggle_fullscreen() {
    if (!is_fullscreen) {
        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        if (!monitor) return std::unexpected("Нет основного монитора" + glfw_error_details());
        const GLFWvidmode* mode = glfwGetVideoMode(monitor);
        if (!mode) return std::unexpected("Нет видеорежима монитора" + glfw_error_details());
        glfwGetWindowPos(window, &windowed_pos_x, &windowed_pos_y);
        glfwGetWindowSize(window, &windowed_width, &windowed_height);
        glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
    } else {
        glfwSetWindowMonitor(window, nullptr, windowed_pos_x, windowed_pos_y, windowed_width, windowed_height, 0);
    }
    const bool fullscreen = glfwGetWindowMonitor(window) != nullptr;
    if (fullscreen == is_fullscreen) {
        return std::unexpected("Не удалось сменить режим окна" + glfw_error_details());
    }
    is_fullscreen = fullscreen;
    update_framebuffer_size();
    return {};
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

std::expected<void, std::string> Window::resize(int width, int height) {
    if (width <= 0 || height <= 0) {
        return std::unexpected(std::string("Размеры окна должны быть положительными"));
    }
    glfwGetError(nullptr);
    glfwSetWindowSize(window, width, height);
    if (auto detail = glfw_error_details(); !detail.empty()) {
        return std::unexpected("Не удалось изменить размер окна" + detail);
    }
    update_framebuffer_size();
    return {};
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
