#include "ui/scene_viewport.hpp"
#include "physics/physics_world.hpp"
#include "platform/input.hpp"
#include "platform/window.hpp"
#include "simulation/simulation.hpp"

#include <imgui.h>

#include <cmath>

namespace balance::ui {

void SceneViewport::sync_world(std::uint64_t revision) {
    if (world_revision != revision) {
        world_revision = revision;
        body_selection.reset();
        joint_selection.reset();
        reset_camera();
    }
}

void SceneViewport::reset_camera() {
    view_camera = engine::graphics::Camera2D{};
    dragging = false;
}

void SceneViewport::layout(const engine::platform::Window& window, float sidebar) {
    if (window.get_width() == 0 || window.get_height() == 0) {
        view_rect = {0, 0, 0};
        return;
    }
    const auto width = static_cast<int>(window.get_framebuffer_width());
    const auto height = static_cast<int>(window.get_framebuffer_height());
    // На Retina размеры окна и координаты мыши переводим в пиксели буфера кадра.
    pixel_scale_x = static_cast<float>(width) / window.get_width();
    pixel_scale_y = static_cast<float>(height) / window.get_height();
    const int start = static_cast<int>(std::lround(sidebar * pixel_scale_x));
    view_rect = {start, width - start, height};
}

void SceneViewport::pick_body(const engine::physics::PhysicsWorld& world, engine::graphics::Point2 pixel) {
    const auto world_point = view_camera.world_at(pixel, view_rect);
    const b2Vec2 point{world_point.x, world_point.y};
    for (engine::physics::BodyId id = world.body_count() - 1; id >= 0; --id) {
        for (auto* fixture = world.body(id).GetFixtureList(); fixture; fixture = fixture->GetNext()) {
            if (fixture->TestPoint(point)) {
                select_body(id);
                return;
            }
        }
    }
    body_selection.reset();
}

void SceneViewport::handle_input(const engine::platform::Input& input, const engine::physics::PhysicsWorld& world,
                                 bool captured) {
    using engine::platform::MouseButton;

    if (!input.is_mouse_button_down(MouseButton::Right)) {
        dragging = false;
    }
    if (view_rect.width <= 0 || view_rect.height <= 0) {
        return;
    }
    const engine::graphics::Point2 pixel{input.get_mouse_x() * pixel_scale_x, input.get_mouse_y() * pixel_scale_y};
    const bool inside = pixel.x >= view_rect.x && pixel.x < view_rect.x + view_rect.width &&
                        pixel.y >= 0 && pixel.y < view_rect.height;
    if (!captured && inside) {
        const float scroll = input.get_scroll_y();
        if (scroll != 0 && !dragging) {
            view_camera.zoom_at(scroll, pixel, view_rect);
        }
        if (input.is_mouse_button_pressed(MouseButton::Right) && input.is_mouse_button_down(MouseButton::Right)) {
            dragging = true;
        }
        if (input.is_mouse_button_pressed(MouseButton::Left)) {
            pick_body(world, pixel);
        }
    }
    if (dragging) {
        view_camera.pan({input.get_mouse_delta_x() * pixel_scale_x, -input.get_mouse_delta_y() * pixel_scale_y},
                    view_rect);
    }
}

void SceneViewport::draw(engine::physics::PhysicsRenderer& renderer, simulation::Simulation& simulation) {
    if (view_rect.width <= 0 || view_rect.height <= 0) {
        return;
    }
    const auto effects = simulation.effects().recent_vectors();
    std::span<const engine::physics::DebugArrow> arrows;
    if (layers.arrows && !effects.empty()) {
        for (std::size_t i = 0; i < effects.size(); ++i) {
            const auto& effect = effects[i];
            const float scale = effect.kind == simulation::EffectKind::force ? 0.045f : 0.20f;
            const engine::physics::DebugArrow arrow{effect.point, effect.point + scale * effect.vector};
            if (i == static_cast<std::size_t>(debug_arrows.get_length())) {
                debug_arrows.append(arrow);
            } else {
                debug_arrows[static_cast<int>(i)] = arrow;
            }
        }
        arrows = {&debug_arrows[0], effects.size()};
    }
    renderer.draw(simulation.world(), view_camera, view_rect, {layers, body_selection, arrows});
}

void SceneViewport::draw_hint(float height) const {
    if (view_rect.width > 0 && view_rect.height > 0) {
        ImGui::GetForegroundDrawList()->AddText({view_rect.x / pixel_scale_x + 17, height - 23},
            IM_COL32(150, 170, 192, 255), "Click to select   /   Right-drag to pan   /   Scroll to zoom");
    }
}

}  // namespace balance::ui
