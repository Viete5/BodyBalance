#include "ui/imgui_session.hpp"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <filesystem>
#include <GLFW/glfw3.h>

namespace balance::ui {

namespace {
constexpr char glsl_version[] = "#version 330 core";
}

std::expected<void, std::string> ImGuiSession::initialize(GLFWwindow* window) {
    if (context) {
        return std::unexpected(std::string("Сеанс ImGui уже инициализирован"));
    }
    if (!window || glfwGetCurrentContext() != window || ImGui::GetCurrentContext()) {
        return std::unexpected(std::string("Недоступен контекст для ImGui"));
    }
    IMGUI_CHECKVERSION();
    context = ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    auto* fonts = ImGui::GetIO().Fonts;
    // На Retina растрируем шрифт с разрешением буфера кадра.
    int width = 0, pixels = 0;
    glfwGetWindowSize(window, &width, nullptr);
    glfwGetFramebufferSize(window, &pixels, nullptr);
    const float scale = width > 0 && pixels > width ? static_cast<float>(pixels) / width : 1.f;
    for (const char* path : {"/System/Library/Fonts/Supplemental/Arial.ttf",
                             "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "C:/Windows/Fonts/arial.ttf"}) {
        std::error_code error;
        if (std::filesystem::is_regular_file(path, error) &&
            fonts->AddFontFromFileTTF(path, 17 * scale, nullptr, fonts->GetGlyphRangesCyrillic())) {
            ImGui::GetIO().FontGlobalScale = 1.f / scale;
            break;
        }
    }
    if (fonts->Fonts.empty()) {
        fonts->AddFontDefault();
    }
    ImGui::StyleColorsDark();
    auto& style = ImGui::GetStyle();
    style.WindowPadding = {15, 13};
    style.ItemSpacing = {7, 7};
    style.FramePadding = {7, 4};
    style.FrameRounding = 4;
    style.Colors[ImGuiCol_WindowBg] = {0.078f, 0.102f, 0.136f, 1};
    style.Colors[ImGuiCol_Border] = {0.19f, 0.25f, 0.33f, 1};

    glfw_ready = ImGui_ImplGlfw_InitForOpenGL(window, true);
    if (!glfw_ready) {
        shutdown();
        return std::unexpected(std::string("Ошибка подключения ImGui к GLFW"));
    }
    opengl_ready = ImGui_ImplOpenGL3_Init(glsl_version);
    if (!opengl_ready) {
        shutdown();
        return std::unexpected(std::string("Ошибка подключения ImGui к OpenGL"));
    }
    return {};
}

ImGuiSession::~ImGuiSession() {
    shutdown();
}

void ImGuiSession::shutdown() noexcept {
    if (!context) return;

    // Освобождаем подключённые модули в контексте этого сеанса.
    if (opengl_ready) ImGui_ImplOpenGL3_Shutdown();
    if (glfw_ready) ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext(context);

    context = nullptr;
    glfw_ready = false;
    opengl_ready = false;
}

void ImGuiSession::begin_frame() const {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void ImGuiSession::present() const {
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

bool ImGuiSession::captures_mouse() const { return ImGui::GetIO().WantCaptureMouse; }
bool ImGuiSession::captures_keyboard() const { return ImGui::GetIO().WantCaptureKeyboard; }

}  // namespace balance::ui
