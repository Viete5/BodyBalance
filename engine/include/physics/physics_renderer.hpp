#ifndef PHYSICS_RENDERER_HPP
#define PHYSICS_RENDERER_HPP

#include "graphics/renderer2d.hpp"
#include "physics/physics_world.hpp"

#include <optional>
#include <span>

namespace engine::physics {

struct DebugLayers {
    bool joints = true;
    bool centers = true;
    bool contacts = true;
    bool velocities = true;
    bool arrows = true;
};

struct DebugArrow {
    b2Vec2 from{0, 0};
    b2Vec2 to{0, 0};
};

struct WorldView {
    DebugLayers layers;
    std::optional<BodyId> selected_body;
    std::span<const DebugArrow> arrows;
};

class PhysicsRenderer final {
public:
    PhysicsRenderer(const std::filesystem::path& vertex, const std::filesystem::path& fragment);

    void clear_frame(int width, int height) const;
    void draw(PhysicsWorld& world, const graphics::Camera2D& camera,
              graphics::Viewport viewport, const WorldView& view);

private:
    graphics::Renderer2D renderer;
};

}  // namespace engine::physics

#endif // PHYSICS_RENDERER_HPP
