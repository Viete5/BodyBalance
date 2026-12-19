#ifndef PHYSICS_WORLD_HPP
#define PHYSICS_WORLD_HPP

#include <Sequence/mutable_array_sequence.h>
#include <box2d/box2d.h>
#include <cstdint>
#include <expected>
#include <memory>
#include <string>

namespace engine::physics {

using BodyId = int;
using JointId = int;

struct WorldSettings {
    double step_seconds = 1.0 / 120.0;
    int velocity_iterations = 8;
    int position_iterations = 3;
    b2Vec2 gravity{0, -9.81f};
    bool allow_sleep = true;
    bool warm_starting = true;
    bool continuous_physics = true;
};

// Указатели действительны, пока тела существуют в исходном мире.
struct ContactPoint {
    const b2Body* body_a = nullptr;
    const b2Body* body_b = nullptr;
    b2Vec2 position{0, 0};
    b2Vec2 normal{0, 0};  // Направлена от тела A к телу B.
    float separation = 0;
    float normal_impulse = 0;
    float tangent_impulse = 0;
};

class PhysicsWorld final {
public:
    PhysicsWorld();
    static std::expected<std::unique_ptr<PhysicsWorld>, std::string>
    create(const WorldSettings& settings);
    PhysicsWorld(const PhysicsWorld&) = delete;
    PhysicsWorld& operator=(const PhysicsWorld&) = delete;

    // Добавляйте тела и суставы через PhysicsWorld, чтобы присвоить им идентификаторы этого мира.
    // Телами, их формами и суставами владеет Box2D.
    std::expected<BodyId, std::string> add_body(const b2BodyDef& definition);
    std::expected<BodyId, std::string> add_box(
        const b2BodyDef& definition, b2Vec2 half_extent, b2FixtureDef material = {});
    std::expected<JointId, std::string> add_revolute(const b2RevoluteJointDef& definition);
    std::expected<b2Body*, std::string> body(BodyId id);
    std::expected<const b2Body*, std::string> body(BodyId id) const;
    std::expected<b2RevoluteJoint*, std::string> joint(JointId id);
    std::expected<const b2RevoluteJoint*, std::string> joint(JointId id) const;
    int body_count() const;
    int joint_count() const;

    mutable_array_sequence<ContactPoint> contact_points() const;
    // Копируем состояние между шагами. Box2D заново рассчитает контакты при первом шаге.
    std::expected<std::unique_ptr<PhysicsWorld>, std::string> copy() const;

    void step();
    const WorldSettings& settings() const { return world_settings; }
    std::uint64_t ticks() const { return tick_count; }
    double time() const { return static_cast<double>(tick_count) * world_settings.step_seconds; }
    float inverse_step() const { return 1.0f / static_cast<float>(world_settings.step_seconds); }
    std::expected<void, std::string> set_gravity(b2Vec2 gravity);
    void set_warm_starting(bool enabled);
    const b2World& native() const { return native_world; }

private:
    explicit PhysicsWorld(const WorldSettings& settings);
    std::expected<BodyId, std::string> id_of(const b2Body* body) const;

    WorldSettings world_settings;
    b2World native_world;
    mutable_array_sequence<b2Body*> bodies;
    mutable_array_sequence<b2RevoluteJoint*> joints;
    std::uint64_t tick_count = 0;
};

}  // namespace engine::physics

#endif // PHYSICS_WORLD_HPP
