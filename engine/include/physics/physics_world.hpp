#ifndef PHYSICS_WORLD_HPP
#define PHYSICS_WORLD_HPP

#include <Sequence/mutable_array_sequence.h>
#include <box2d/box2d.h>
#include <cstdint>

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

class WorldSnapshot;

class PhysicsWorld final {
public:
    explicit PhysicsWorld(const WorldSettings& settings = {});
    PhysicsWorld(const PhysicsWorld&) = delete;
    PhysicsWorld& operator=(const PhysicsWorld&) = delete;

    // Добавляйте тела и суставы через PhysicsWorld, чтобы присвоить им идентификаторы этого мира.
    // Телами, их формами и суставами владеет Box2D.
    BodyId add_body(const b2BodyDef& definition);
    BodyId add_box(const b2BodyDef& definition, b2Vec2 half_extent, b2FixtureDef material = {});
    JointId add_revolute(const b2RevoluteJointDef& definition);
    b2Body& body(BodyId id);
    const b2Body& body(BodyId id) const;
    b2RevoluteJoint& joint(JointId id);
    const b2RevoluteJoint& joint(JointId id) const;
    int body_count() const;
    int joint_count() const;

    void step();
    const WorldSettings& settings() const { return world_settings; }
    std::uint64_t ticks() const { return tick_count; }
    double time() const { return static_cast<double>(tick_count) * world_settings.step_seconds; }
    float inverse_step() const { return 1.0f / static_cast<float>(world_settings.step_seconds); }
    void set_gravity(b2Vec2 gravity);
    void set_warm_starting(bool enabled);
    const b2World& native() const { return native_world; }
    void debug_draw(b2Draw& draw);

private:
    friend class WorldSnapshot;
    BodyId id_of(const b2Body* body) const;

    WorldSettings world_settings;
    b2World native_world;
    mutable_array_sequence<b2Body*> bodies;
    mutable_array_sequence<b2RevoluteJoint*> joints;
    std::uint64_t tick_count = 0;
};

}  // namespace engine::physics

#endif // PHYSICS_WORLD_HPP
