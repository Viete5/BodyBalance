#include "physics/physics_renderer.hpp"
#include "physics/contacts.hpp"
#include "physics/physics_world.hpp"

#include <array>

namespace engine::physics {
namespace {

graphics::Point2 point(b2Vec2 value) { return {value.x, value.y}; }
graphics::Color tint(const b2Color& color) { return {color.r, color.g, color.b, color.a}; }

class Box2DDebugDraw final : public b2Draw {
public:
    explicit Box2DDebugDraw(graphics::Renderer2D& renderer) : renderer(renderer) {}

    void DrawPolygon(const b2Vec2* vertices, int32 count, const b2Color& color) override {
        polygon(vertices, count, color, false);
    }
    void DrawSolidPolygon(const b2Vec2* vertices, int32 count, const b2Color& color) override {
        polygon(vertices, count, color, true);
    }
    void DrawCircle(const b2Vec2& center, float radius, const b2Color& color) override {
        renderer.circle(point(center), radius, tint(color));
    }
    void DrawSolidCircle(const b2Vec2& center, float radius, const b2Vec2& axis,
                         const b2Color& color) override {
        renderer.circle(point(center), radius, tint(color), true);
        DrawSegment(center, center + radius * axis, color);
    }
    void DrawSegment(const b2Vec2& a, const b2Vec2& b, const b2Color& color) override {
        renderer.line(point(a), point(b), tint(color));
    }
    void DrawTransform(const b2Transform& transform) override {
        DrawPoint(transform.p, 5, {1, 0.83f, 0.31f});
        DrawSegment(transform.p, transform.p + 0.24f * transform.q.GetXAxis(), {0.96f, 0.39f, 0.27f});
        DrawSegment(transform.p, transform.p + 0.24f * transform.q.GetYAxis(), {0.40f, 0.89f, 0.60f});
    }
    void DrawPoint(const b2Vec2& position, float size, const b2Color& color) override {
        renderer.point(point(position), size, tint(color));
    }
private:
    void polygon(const b2Vec2* vertices, int32 count, const b2Color& color, bool filled) {
        std::array<graphics::Point2, b2_maxPolygonVertices> corners;
        for (int32 i = 0; i < count; ++i) {
            corners[i] = point(vertices[i]);
        }
        renderer.polygon({corners.data(), static_cast<std::size_t>(count)}, tint(color), filled);
    }
    graphics::Renderer2D& renderer;
};

}  // namespace

PhysicsRenderer::PhysicsRenderer(const std::filesystem::path& vertex, const std::filesystem::path& fragment)
    : renderer(vertex, fragment) {}

void PhysicsRenderer::clear_frame(int width, int height) const {
    renderer.clear_frame(width, height);
}

void PhysicsRenderer::draw(PhysicsWorld& world, const graphics::Camera2D& camera,
                           graphics::Viewport viewport, const WorldView& view) {
    renderer.grid(camera, viewport);
    uint32 flags = b2Draw::e_shapeBit;
    if (view.layers.joints) flags |= b2Draw::e_jointBit;
    if (view.layers.centers) flags |= b2Draw::e_centerOfMassBit;
    Box2DDebugDraw debug(renderer);
    debug.SetFlags(flags);
    world.debug_draw(debug);

    if (view.layers.contacts) {
        const auto contacts = contact_points(world.native());
        for (int i = 0; i < contacts.get_length(); ++i) {
            const auto& contact = contacts[i];
            constexpr graphics::Color orange{0.97f, 0.53f, 0.27f};
            renderer.point(point(contact.position), 6, orange);
            renderer.line(point(contact.position), point(contact.position + 0.16f * contact.normal), orange);
        }
    }
    if (view.layers.velocities) {
        for (BodyId id = 0; id < world.body_count(); ++id) {
            const auto& body = world.body(id);
            const auto center = body.GetWorldCenter();
            renderer.arrow(point(center), point(center + 0.25f * body.GetLinearVelocity()),
                            {0.34f, 0.81f, 1.0f});
        }
    }
    if (view.layers.arrows) {
        for (const auto& arrow : view.arrows) {
            renderer.arrow(point(arrow.from), point(arrow.to), {0.99f, 0.63f, 0.26f});
        }
    }
    if (view.selected_body) {
        renderer.circle(point(world.body(*view.selected_body).GetWorldCenter()), 0.13f, {0.42f, 0.89f, 1.0f});
    }
    renderer.flush(camera, viewport);
}

}  // namespace engine::physics
