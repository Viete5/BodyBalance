#include "results.hpp"
#include "application.hpp"
#include "graphics/opengl/GLShaderProgram.hpp"
#include "platform/input.hpp"
#include "platform/window.hpp"
#include "graphics/opengl/opengl.hpp"
#include "simulation/simulation.hpp"
#include "ui/imgui_session.hpp"
#include "ui/simulation_panel.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>

#include <cstdio>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {

using test::must;
using test::expect_error;

namespace graphics = engine::graphics;
namespace platform = engine::platform;
namespace simulation = balance::simulation;
namespace ui = balance::ui;

void verify_input_chain(platform::Window& window, platform::Input& input) {
    auto* handle = window.get_window();
    const auto scroll = glfwSetScrollCallback(handle, nullptr);
    glfwSetScrollCallback(handle, scroll);
    const auto cursor = glfwSetCursorPosCallback(handle, nullptr);
    glfwSetCursorPosCallback(handle, cursor);
    const auto mouse = glfwSetMouseButtonCallback(handle, nullptr);
    glfwSetMouseButtonCallback(handle, mouse);
    if (!scroll || !cursor || !mouse) {
        throw std::runtime_error("Graphics smoke test: GLFW input callbacks are missing");
    }

    input.begin_frame();
    const float x = input.get_mouse_x();
    const float y = input.get_mouse_y();
    cursor(handle, x + 3, y + 2);
    cursor(handle, x + 7, y - 1);
    scroll(handle, 0, 1.25);
    scroll(handle, 0, -0.5);
    mouse(handle, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0);
    mouse(handle, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE, 0);
    if (input.get_mouse_x() != x + 7 || input.get_mouse_y() != y - 1 ||
        input.get_mouse_delta_x() != 7 || input.get_mouse_delta_y() != 1 ||
        input.get_scroll_y() != 0.75f || !input.is_mouse_button_pressed(platform::MouseButton::Left)) {
        throw std::runtime_error("Graphics smoke test: ImGui did not forward and accumulate GLFW input");
    }

    input.begin_frame();
    if (input.get_mouse_delta_x() != 0 || input.get_mouse_delta_y() != 0 ||
        input.get_scroll_y() != 0 || input.is_mouse_button_pressed(platform::MouseButton::Left) ||
        input.get_mouse_x() != x + 7 || input.get_mouse_y() != y - 1) {
        throw std::runtime_error("Input did not reset per-frame state");
    }
    cursor(handle, x, y);
    input.begin_frame();
    std::puts("Verified ImGui forwarding of GLFW cursor, mouse button and wheel callbacks");
}

void verify_canvas(engine::graphics::Viewport view) {
    std::vector<unsigned char> pixels(static_cast<std::size_t>(view.width) * view.height * 4);
    glReadPixels(view.x, 0, view.width, view.height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    bool person = false, center = false, support = false;
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
        const int r = pixels[i], g = pixels[i + 1], b = pixels[i + 2];
        if (b > 235 && g > 180 && r < 180) person = true;
        if (r > 240 && g > 150 && b < 90) center = true;
        if (g > 215 && r < 70 && b > 140) support = true;
    }
    if (!person || !center || !support) throw std::runtime_error("Missing human, center or support pixels");
}

void verify_frame(platform::Window& window, ui::ImGuiSession& imgui,
                  graphics::Renderer2D& renderer, simulation::Simulation& simulation) {
    const int width = window.get_framebuffer_width();
    const int height = window.get_framebuffer_height();
    const int start = ui::SimulationPanel::width * width / window.get_width();
    const graphics::Viewport view{start, width - start, height};
    const graphics::Camera2D camera({0, 0.82f}, 1.18f);
    imgui.begin_frame();
    ui::SimulationPanel::draw(simulation);
    renderer.clear_frame(width, height);
    ui::SimulationPanel::draw_model(renderer, simulation);
    must(renderer.flush(camera, view));
    imgui.present();
    verify_canvas(view);
    if (ImGui::GetDrawData()->TotalVtxCount == 0 || glGetError() != GL_NO_ERROR) {
        throw std::runtime_error("Empty panel or OpenGL error");
    }
    window.swap_buffers();
    std::printf("Rendered human and support at %dx%d\n", width, height);
}

void verify_controls(simulation::Simulation& simulation) {
    // Передаём события непосредственно ImGui без перемещения системного курсора.
    auto button = [&](float x, float y, ui::Command expected) {
        auto& io = ImGui::GetIO();
        io.ClearEventsQueue();
        io.ClearInputMouse();
        io.AddFocusEvent(true);
        io.AddMousePosEvent(x, y);
        ImGui::NewFrame();
        ui::SimulationPanel::draw(simulation);
        ImGui::EndFrame();
        for (bool pressed : {true, false}) {
            io.AddMouseButtonEvent(0, pressed);
            ImGui::NewFrame();
            const auto command = ui::SimulationPanel::draw(simulation);
            ImGui::EndFrame();
            if (command != (pressed ? ui::Command::None : expected)) {
                throw std::runtime_error("Unexpected panel command at " + std::to_string(x) + ", " + std::to_string(y));
            }
        }
    };
    button(70, 158, ui::Command::Toggle);
    button(190, 158, ui::Command::Step);
    simulation.set_running(true);
    button(190, 158, ui::Command::None);
    button(70, 158, ui::Command::Toggle);
    button(130, 200, ui::Command::Restart);
    button(70, 266, ui::Command::PushLeft);
    button(190, 266, ui::Command::PushRight);
    std::puts("Verified pause, run, step, restart and both push commands");
}

void test_shader_errors(const std::filesystem::path& shaders) {
    using engine::graphics::opengl::GLShader;
    const auto fixtures = std::filesystem::path(TEST_SHADER_DIR);
    const auto vertex = shaders / "primitives.vert";
    const auto fragment = shaders / "primitives.frag";
    GLint program = 0;
    {
        GLShader shader;
        expect_error(shader.initialize(vertex, fixtures / "missing.frag"), "Не удалось открыть шейдер", "missing shader");
        expect_error(shader.initialize(vertex, fixtures / "empty.frag"), "Некорректный размер шейдера", "empty shader");
        expect_error(shader.initialize(vertex, fixtures / "invalid.frag"),
                     "Ошибка компиляции шейдера", "invalid fragment shader");
        expect_error(shader.initialize(vertex, fixtures / "mismatch.frag"),
                     "Ошибка линковки шейдерной программы", "mismatched shader interface");
        must(shader.initialize(vertex, fragment));
        expect_error(shader.initialize(vertex, fragment), "Шейдерная программа уже создана", "repeated shader init");
        shader.activate();
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        expect_error(shader.set_uniform4f("unknown", 1, 0, 0, 1), "Нет параметра шейдера unknown", "missing uniform");
        glUseProgram(0);
        expect_error(shader.set_uniform4f("camera", 1, 0, 0, 1), "Ошибка установки параметра camera", "inactive program");
    }
    if (!program || glIsProgram(static_cast<GLuint>(program))) {
        throw std::runtime_error("Shader program was not deleted when its owner left scope");
    }

    engine::graphics::opengl::VBO buffer;
    must(buffer.initialize());
    expect_error(buffer.set_data(nullptr, std::numeric_limits<std::size_t>::max()),
                 "Слишком большой буфер", "size overflow");
}

void verify_rendering(platform::Window& window) {
    window.set_swap_interval(0);
    platform::Input input;
    input.attach(window.get_window());
    double x = 0;
    double y = 0;
    glfwGetCursorPos(window.get_window(), &x, &y);
    if (input.get_mouse_x() != static_cast<float>(x) || input.get_mouse_y() != static_cast<float>(y) ||
        input.get_mouse_delta_x() != 0 || input.get_mouse_delta_y() != 0) {
        throw std::runtime_error("Input did not initialize the cursor position at attach");
    }
    ui::ImGuiSession imgui;
    expect_error(imgui.initialize(nullptr), "Недоступен контекст для ImGui", "no context");
    must(imgui.initialize(window.get_window()));
    auto* imgui_context = ImGui::GetCurrentContext();
    expect_error(imgui.initialize(window.get_window()), "Сеанс ImGui уже инициализирован", "repeated initialization");
    {
        ui::ImGuiSession other;
        expect_error(other.initialize(window.get_window()),
                     "Недоступен контекст для ImGui", "duplicate session");
    }
    if (!imgui_context || ImGui::GetCurrentContext() != imgui_context) {
        throw std::runtime_error("Rejected initialization disturbed the original ImGui context");
    }
    const auto shaders = std::filesystem::path(BODYBALANCE_ENGINE_ASSETS_DIR) / "shaders";
    test_shader_errors(shaders);
    graphics::Renderer2D renderer;
    // Провоцируем ошибку после успешной сборки шейдера и проверяем повторную инициализацию.
    glEnable(0);
    expect_error(renderer.initialize(shaders / "primitives.vert", shaders / "primitives.frag"),
                 "Не удалось создать VBO", "partial renderer initialization");
    must(renderer.initialize(shaders / "primitives.vert", shaders / "primitives.frag"));
    expect_error(renderer.initialize(shaders / "primitives.vert", shaders / "primitives.frag"),
                 "Рендерер уже инициализирован", "repeated renderer initialization");
    GLint major = 0;
    GLint minor = 0;
    GLint profile = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
    if (major < 3 || (major == 3 && minor < 3) || (profile & GL_CONTEXT_CORE_PROFILE_BIT) == 0) {
        throw std::runtime_error("Graphics test requires OpenGL 3.3 Core Profile or newer");
    }
    std::printf("OpenGL %s, GLSL %s, renderer %s\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
                reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION)),
                reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

    simulation::Simulation simulation;
    must(simulation.initialize());
    window.poll_events();
    verify_input_chain(window, input);
    for (int i = 0; i < 120; ++i) must(simulation.step());
    verify_frame(window, imgui, renderer, simulation);
    must(simulation.push(20));
    for (int i = 0; i < 12; ++i) must(simulation.step());
    verify_frame(window, imgui, renderer, simulation);
    must(simulation.set_platform_angle(8.f * b2_pi / 180.f));
    for (int i = 0; i < 60; ++i) must(simulation.step());
    verify_frame(window, imgui, renderer, simulation);
    must(simulation.restart());
    must(simulation.step());
    const auto before_width = window.get_framebuffer_width();
    const auto before_height = window.get_framebuffer_height();
    must(window.resize(920, 660));
    window.poll_events();
    if (window.get_framebuffer_width() == before_width && window.get_framebuffer_height() == before_height) {
        throw std::runtime_error("Graphics test: framebuffer did not resize");
    }
    verify_frame(window, imgui, renderer, simulation);
    verify_controls(simulation);
}

void test_graphics() {
    platform::Window window;
    expect_error(window.create("invalid", 0, 740), "Некорректные параметры окна", "zero width");

    // У окна без графического API не получится активировать контекст. Затем пробуем создать окно заново.
    if (!glfwInit()) {
        throw std::runtime_error("GLFW initialization failed in the graphics test");
    }
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    expect_error(window.create(), "Не удалось активировать контекст OpenGL", "partial window initialization");
    if (window.get_window() || window.get_width() || window.get_height() ||
        window.get_framebuffer_width() || window.get_framebuffer_height() || window.get_is_fullscreen()) {
        throw std::runtime_error("Failed creation left window state behind");
    }
    must(window.create("BodyBalance graphics test", 1080, 740));
    auto* handle = window.get_window();
    expect_error(window.create(), "Окно уже создано", "repeated create on the same window");
    if (window.get_window() != handle || glfwGetCurrentContext() != handle) {
        throw std::runtime_error("Repeated creation disturbed the original window or context");
    }

    expect_error(window.resize(-1, 740), "Размеры окна должны быть положительными", "negative width");
    verify_rendering(window);
    if (glfwGetWindowUserPointer(handle) || glfwSetCursorPosCallback(handle, nullptr) ||
        glfwSetMouseButtonCallback(handle, nullptr) || glfwSetScrollCallback(handle, nullptr)) {
        throw std::runtime_error("Input left GLFW callbacks or its user pointer installed");
    }
}

void test_application_lifecycle() {
    {
        balance::Application application;
        auto error = application.run(std::filesystem::path(TEST_SHADER_DIR) / "missing");
        expect_error(error, "Не удалось открыть шейдер", "startup error propagation");
    }
    if (ImGui::GetCurrentContext() != nullptr)
        throw std::runtime_error("ImGui context survived failed startup");
}

}  // namespace

int main() {
    try {
        test_graphics();
        test_application_lifecycle();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
