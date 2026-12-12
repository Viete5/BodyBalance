#include "core/application.hpp"
#include "platform/input.hpp"
#include "platform/window.hpp"
#include "physics/physics_renderer.hpp"
#include "graphics/opengl/opengl.hpp"
#include "scene/balance_scene.hpp"
#include "simulation/simulation.hpp"
#include "ui/imgui_session.hpp"
#include "ui/scene_viewport.hpp"
#include "ui/simulation_panel.hpp"

#include <GLFW/glfw3.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {

namespace physics = engine::physics;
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
    scroll(handle, 0, 1.25);
    mouse(handle, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0);
    const bool forwarded = input.get_mouse_delta_x() == 3 && input.get_mouse_delta_y() == -2 &&
                           input.get_scroll_y() == 1.25f &&
                           input.is_mouse_button_pressed(platform::MouseButton::Left);
    mouse(handle, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE, 0);
    cursor(handle, x, y);
    input.begin_frame();
    if (!forwarded) {
        throw std::runtime_error("Graphics smoke test: ImGui did not forward GLFW input");
    }
    std::puts("Verified ImGui forwarding of GLFW cursor, mouse button and wheel callbacks");
}

void verify_canvas(engine::graphics::Viewport view) {
    std::vector<unsigned char> pixels(static_cast<std::size_t>(view.width) * view.height * 4);
    glReadPixels(view.x, 0, view.width, view.height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
        const int red = pixels[i];
        const int green = pixels[i + 1];
        const int blue = pixels[i + 2];
        if (red > 145 && red > green + 25 && blue > 125 && std::abs(green - blue) < 14) {
            return;
        }
    }
    throw std::runtime_error("Graphics smoke test: no dynamic body pixels in canvas");
}

void verify_selection(platform::Window& window, platform::Input& input,
                      simulation::Simulation& simulation, ui::SceneViewport& viewport) {
    auto* handle = window.get_window();
    const auto cursor = glfwSetCursorPosCallback(handle, nullptr);
    glfwSetCursorPosCallback(handle, cursor);
    const auto mouse = glfwSetMouseButtonCallback(handle, nullptr);
    glfwSetMouseButtonCallback(handle, mouse);

    const auto rect = viewport.viewport();
    const auto& camera = viewport.camera();
    const auto center = simulation.world().body(simulation.probe_id()).GetWorldCenter();
    const auto origin = camera.get_position();
    const float x = rect.x + rect.width * (1 + (center.x - origin.x) / camera.get_half_width(rect)) / 2;
    const float y = rect.height * (1 - (center.y - origin.y) / camera.get_half_height()) / 2;
    const float logical_x = x * window.get_width() / window.get_framebuffer_width();
    const float logical_y = y * window.get_height() / window.get_framebuffer_height();
    input.begin_frame();
    cursor(handle, logical_x, logical_y);
    mouse(handle, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0);
    viewport.handle_input(input, simulation.world(), true);
    if (viewport.selected_body()) {
        throw std::runtime_error("Viewport selected an object while ImGui captured the mouse");
    }
    viewport.handle_input(input, simulation.world(), false);
    mouse(handle, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE, 0);
    if (viewport.selected_body() != simulation.probe_id()) {
        throw std::runtime_error("Viewport did not select the probe at its screen position");
    }

    auto& world = simulation.world();
    b2RevoluteJointDef joint;
    joint.Initialize(&world.body(simulation.platform_id()), &world.body(simulation.probe_id()), center);
    viewport.select_joint(world.add_revolute(joint));
    simulation.restart();
    viewport.sync_world(simulation.revision());
    if (viewport.selected_body() || viewport.selected_joint() || simulation.world().joint_count() != 0) {
        throw std::runtime_error("Viewport retained a selection from the old world");
    }
    std::puts("Verified screen picking, ImGui mouse capture and selection reset");
}

void verify_frame(platform::Window& window, engine::ui::ImGuiSession& imgui, physics::PhysicsRenderer& renderer,
                  ui::SimulationPanel& panel, ui::SceneViewport& viewport,
                  simulation::Simulation& simulation) {
    const auto width = static_cast<int>(window.get_framebuffer_width());
    const auto height = static_cast<int>(window.get_framebuffer_height());
    imgui.begin_frame();
    panel.draw(simulation, viewport, 320, static_cast<float>(window.get_height()));
    viewport.layout(window, 320);
    renderer.clear_frame(width, height);
    viewport.draw(renderer, simulation);
    viewport.draw_hint(static_cast<float>(window.get_height()));
    imgui.present();
    verify_canvas(viewport.viewport());
    if (glGetError() != GL_NO_ERROR) {
        throw std::runtime_error("Graphics test: OpenGL reported an error");
    }
    window.swap_buffers();
    std::printf("Rendered main scene at %dx%d\n", width, height);
}

void test_graphics() {
    platform::Window window;
    if (!window.create("BodyBalance graphics test", 1080, 740)) {
        throw std::runtime_error("Graphics test requires a GLFW/OpenGL display");
    }
    window.set_swap_interval(0);
    platform::Input input;
    input.attach(window.get_window());
    engine::ui::ImGuiSession imgui(window.get_window());
    const auto shaders = std::filesystem::path(BODYBALANCE_ENGINE_ASSETS_DIR) / "shaders";
    physics::PhysicsRenderer renderer(shaders / "primitives.vert", shaders / "primitives.frag");
    GLint profile = 0;
    glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
    if ((profile & GL_CONTEXT_CORE_PROFILE_BIT) == 0) {
        throw std::runtime_error("Graphics test requires a Core Profile");
    }
    std::printf("OpenGL %s, renderer %s\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
                reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

    simulation::Simulation simulation;
    ui::SimulationPanel panel;
    ui::SceneViewport viewport;

    window.poll_events();
    verify_input_chain(window, input);
    verify_frame(window, imgui, renderer, panel, viewport, simulation);
    verify_selection(window, input, simulation, viewport);
    const auto before_width = window.get_framebuffer_width();
    const auto before_height = window.get_framebuffer_height();
    window.resize(920, 660);
    window.poll_events();
    if (window.get_framebuffer_width() == before_width && window.get_framebuffer_height() == before_height) {
        throw std::runtime_error("Graphics test: framebuffer did not resize");
    }
    verify_frame(window, imgui, renderer, panel, viewport, simulation);
}

struct Lifecycle {
    int frames = 0;
    bool destroyed_with_context = false;
};

// Запускаем основную сцену через цикл движка и закрываем окно после двух кадров.
class ClosingScene final : public engine::scene::Scene {
public:
    explicit ClosingScene(Lifecycle& result) : result(result) {}
    ~ClosingScene() override {
        result.destroyed_with_context = glfwGetCurrentContext() != nullptr;
    }
    void initialize(const engine::core::Paths& paths) override { scene.initialize(paths); }

    void update(const engine::scene::FrameContext& frame) override {
        scene.update(frame);
    }

    void draw(const engine::scene::FrameContext& frame) override {
        scene.draw(frame);
        if (glGetError() != GL_NO_ERROR) {
            throw std::runtime_error("Application scene reported an OpenGL error");
        }
        if (++result.frames == 2) {
            frame.window.set_should_close(true);
        }
    }

private:
    Lifecycle& result;
    balance::scene::BalanceScene scene;
};

void test_application_lifecycle() {
    engine::core::ApplicationConfig config;
    config.title = "BodyBalance lifecycle test";
    config.assets_dir = BODYBALANCE_ENGINE_ASSETS_DIR;
    Lifecycle result;
    engine::core::Application application;
    if (application.run(std::make_unique<ClosingScene>(result), config) != 0 ||
        result.frames != 2 || !result.destroyed_with_context) {
        throw std::runtime_error("Engine did not finish and release the scene with its OpenGL context alive");
    }
    std::puts("Verified the application scene through startup, frames and shutdown");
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
