#include "application.hpp"
#include "core/time.hpp"

#include <algorithm>

namespace balance {

std::expected<void, std::string> Application::run(const std::filesystem::path& shaders) {
    auto result = window.create("BodyBalance", 1060, 720);
    if (!result) return result;
    window.set_swap_interval(1);
    input.attach(window.get_window());
    result = imgui.initialize(window.get_window());
    if (!result) return result;
    result = renderer.initialize(shaders / "primitives.vert", shaders / "primitives.frag");
    if (!result) return result;
    result = simulation.initialize();
    if (!result) return result;
    simulation.set_running(true);

    engine::core::Time time;
    while (!window.should_close()) {
        time.update();
        input.begin_frame();
        window.poll_events();
        input.update_key_states();
        if (window.should_close()) break;
        if (window.get_width() <= ui::SimulationPanel::width || !window.get_height() ||
            !window.get_framebuffer_height() || !window.get_framebuffer_width()) {
            window.wait_events(0.05);
            continue;
        }
        imgui.begin_frame();
        if (!imgui.captures_keyboard()) {
            if (input.is_key_pressed(engine::platform::Key::Escape)) window.set_should_close(true);
            if (input.is_key_pressed(engine::platform::Key::F11)) result = window.toggle_fullscreen();
        }
        if (result) result = update(ui::SimulationPanel::draw(simulation), time.get_delta_time());
        if (result) result = draw();
        imgui.present();
        if (!result) return result;
        window.swap_buffers();
    }
    return {};
}

std::expected<void, std::string> Application::update(ui::Command command, double elapsed) {
    using enum ui::Command;
    constexpr float tilt_step = 5.f * b2_pi / 180.f;
    constexpr float ui_max_tilt = 15.f * b2_pi / 180.f;
    switch (command) {
        case Toggle: simulation.set_running(!simulation.running()); break;
        case Step: return simulation.step();
        case Restart:
            camera = initial_camera;
            return simulation.restart();
        case PushLeft:
        case PushRight:
            if (auto result = simulation.push(command == PushLeft ? -20.f : 20.f); !result) return result;
            break;
        case TiltLeft:
        case TiltZero:
        case TiltRight: {
            const float target = command == TiltZero
                ? 0.f
                : std::clamp(simulation.target_platform_angle() + (command == TiltLeft ? -tilt_step : tilt_step),
                             -ui_max_tilt, ui_max_tilt);
            if (auto result = simulation.set_platform_angle(target); !result) return result;
            break;
        }
        case Depth1:
        case Depth2:
        case Depth3: {
            const int depth = command == Depth1 ? 1 : (command == Depth2 ? 2 : 3);
            if (auto result = simulation.set_search_depth(depth); !result) return result;
            break;
        }
        case None: break;
    }
    return simulation.advance(elapsed);
}

std::expected<void, std::string> Application::draw() {
    const int width = window.get_framebuffer_width();
    const int height = window.get_framebuffer_height();
    const float sx = static_cast<float>(width) / window.get_width();
    const float sy = static_cast<float>(height) / window.get_height();
    const int start = static_cast<int>(ui::SimulationPanel::width * sx);
    const engine::graphics::Viewport view{start, width - start, height};
    if (!imgui.captures_mouse()) {
        if (input.get_scroll_y() != 0) {
            camera.zoom_at(input.get_scroll_y(), {sx * input.get_mouse_x(), sy * input.get_mouse_y()}, view);
        }
        if (input.is_mouse_button_down(engine::platform::MouseButton::Right)) {
            camera.pan({sx * input.get_mouse_delta_x(), -sy * input.get_mouse_delta_y()}, view);
        }
    }
    renderer.clear_frame(width, height);
    ui::SimulationPanel::draw_model(renderer, simulation);
    return renderer.flush(camera, view);
}

}  // namespace balance
