#include "ui/imgui_session.hpp"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <stdexcept>

namespace engine::ui {

namespace {
constexpr char glsl_version[] = "#version 330 core";
}

ImGuiSession::ImGuiSession(GLFWwindow* window) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    auto& style = ImGui::GetStyle();
    style.WindowPadding = {15, 13};
    style.ItemSpacing = {7, 7};
    style.FramePadding = {7, 4};
    style.FrameRounding = 4;
    style.Colors[ImGuiCol_WindowBg] = {0.078f, 0.102f, 0.136f, 1};
    style.Colors[ImGuiCol_Border] = {0.19f, 0.25f, 0.33f, 1};

    if (!ImGui_ImplGlfw_InitForOpenGL(window, true)) {
        ImGui::DestroyContext();
        throw std::runtime_error("Unable to initialize the Dear ImGui GLFW backend");
    }
    if (!ImGui_ImplOpenGL3_Init(glsl_version)) {
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        throw std::runtime_error("Unable to initialize the Dear ImGui OpenGL backend");
    }
}

ImGuiSession::~ImGuiSession() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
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

}  // namespace engine::ui
