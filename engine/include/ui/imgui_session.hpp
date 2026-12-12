#ifndef IMGUI_SESSION_HPP
#define IMGUI_SESSION_HPP

struct GLFWwindow;

namespace engine::ui {

class ImGuiSession final {
public:
    explicit ImGuiSession(GLFWwindow* window);
    ~ImGuiSession();
    ImGuiSession(const ImGuiSession&) = delete;
    ImGuiSession& operator=(const ImGuiSession&) = delete;

    void begin_frame() const;
    void present() const;
    bool captures_mouse() const;
    bool captures_keyboard() const;
};

}  // namespace engine::ui

#endif // IMGUI_SESSION_HPP
