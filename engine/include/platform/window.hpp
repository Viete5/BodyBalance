#ifndef WINDOW_HPP
#define WINDOW_HPP

#include <expected>
#include <string>

struct GLFWwindow;

namespace engine::platform {

class Window final {
public:
    Window() = default;
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    // После ошибки инициализацию можно повторить. Рабочее окно сохраняется при повторном вызове.
    std::expected<void, std::string>
    create(const char* title = "", unsigned int scr_width = 800, unsigned int scr_height = 600);

    bool should_close() const;
    void set_should_close(bool value);

    unsigned int get_width() const;
    unsigned int get_height() const;
    unsigned int get_framebuffer_width() const;
    unsigned int get_framebuffer_height() const;
    std::expected<void, std::string> resize(int width, int height);
    void set_swap_interval(int interval);
    void wait_events(double seconds) const;

    GLFWwindow* get_window() const;

    bool get_is_fullscreen() const;

    std::expected<void, std::string> toggle_fullscreen();

    void swap_buffers();
    void poll_events();
private:
    void destroy() noexcept;
    void update_framebuffer_size();

    GLFWwindow* window = nullptr;
    bool glfw_initialized = false;
    unsigned int window_width = 0;
    unsigned int window_height = 0;
    bool is_fullscreen = false;

    int windowed_pos_x = 0;
    int windowed_pos_y = 0;
    int windowed_width = 0;
    int windowed_height = 0;

    unsigned int framebuffer_width = 0;
    unsigned int framebuffer_height = 0;
};

} // engine::platform

#endif // WINDOW_HPP
