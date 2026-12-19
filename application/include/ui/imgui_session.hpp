#ifndef IMGUI_SESSION_HPP
#define IMGUI_SESSION_HPP

#include <expected>
#include <string>

struct GLFWwindow;
struct ImGuiContext;

namespace balance::ui {

class ImGuiSession final {
public:
    ImGuiSession() = default;
    ~ImGuiSession();
    ImGuiSession(const ImGuiSession&) = delete;
    ImGuiSession& operator=(const ImGuiSession&) = delete;

    // Контекст OpenGL окна должен быть активен при инициализации и уничтожении сеанса.
    std::expected<void, std::string> initialize(GLFWwindow* window);

    void begin_frame() const;
    void present() const;
    bool captures_mouse() const;
    bool captures_keyboard() const;

private:
    void shutdown() noexcept;

    ImGuiContext* context = nullptr;
    bool glfw_ready = false;
    bool opengl_ready = false;
};

}  // namespace balance::ui

#endif // IMGUI_SESSION_HPP
