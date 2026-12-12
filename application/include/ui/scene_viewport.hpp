#ifndef SCENE_VIEWPORT_HPP
#define SCENE_VIEWPORT_HPP

#include "physics/physics_renderer.hpp"

#include <cstdint>
#include <optional>

namespace engine::platform {
class Input;
class Window;
}

namespace balance::simulation {
class Simulation;
}

namespace balance::ui {

class SceneViewport final {
public:
    void sync_world(std::uint64_t revision);
    void reset_camera();
    void layout(const engine::platform::Window& window, float sidebar);
    void handle_input(const engine::platform::Input& input, const engine::physics::PhysicsWorld& world, bool captured);
    void draw(engine::physics::PhysicsRenderer& renderer, simulation::Simulation& simulation);
    void draw_hint(float height) const;
    engine::graphics::Viewport viewport() const { return view_rect; }
    const engine::graphics::Camera2D& camera() const { return view_camera; }

    std::optional<int> selected_body() const { return body_selection; }
    std::optional<int> selected_joint() const { return joint_selection; }
    void select_body(int id) { body_selection = id; }
    void select_joint(int id) { joint_selection = id; }
    engine::physics::DebugLayers debug_layers() const { return layers; }
    void set_debug_layers(engine::physics::DebugLayers new_layers) { layers = new_layers; }

private:
    void pick_body(const engine::physics::PhysicsWorld& world, engine::graphics::Point2 pixel);

    engine::graphics::Camera2D view_camera;
    engine::graphics::Viewport view_rect{0, 0, 0};
    std::uint64_t world_revision = 0;
    float pixel_scale_x = 1;
    float pixel_scale_y = 1;
    bool dragging = false;
    std::optional<int> body_selection;
    std::optional<int> joint_selection;
    engine::physics::DebugLayers layers;
    mutable_array_sequence<engine::physics::DebugArrow> debug_arrows;
};

}  // namespace balance::ui

#endif // SCENE_VIEWPORT_HPP
