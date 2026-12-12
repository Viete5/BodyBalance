#include "scene/balance_scene.hpp"

#include "core/paths.hpp"
#include "platform/window.hpp"

#include <algorithm>

namespace balance::scene {

BalanceScene::BalanceScene(const engine::physics::WorldSettings& settings)
    : simulation(settings) {}

void BalanceScene::initialize(const engine::core::Paths& paths) {
    renderer.emplace(paths.get_shader_path("primitives.vert"), paths.get_shader_path("primitives.frag"));
}

void BalanceScene::update(const engine::scene::FrameContext& frame) {
    const float width = static_cast<float>(frame.window.get_width());
    const float height = static_cast<float>(frame.window.get_height());
    const float sidebar = std::clamp(width * 0.32f, 282.0f, 350.0f);
    // Команды из панели и выбор объекта обрабатываются до физических шагов этого кадра.
    panel.draw(simulation, viewport, sidebar, height);
    viewport.layout(frame.window, sidebar);
    viewport.handle_input(frame.input, simulation.world(), frame.mouse_captured);
    simulation.advance(frame.elapsed_seconds);
}

void BalanceScene::draw(const engine::scene::FrameContext& frame) {
    auto& view_renderer = renderer.value();
    view_renderer.clear_frame(static_cast<int>(frame.window.get_framebuffer_width()),
                              static_cast<int>(frame.window.get_framebuffer_height()));
    viewport.draw(view_renderer, simulation);
    viewport.draw_hint(static_cast<float>(frame.window.get_height()));
}

}  // namespace balance::scene
