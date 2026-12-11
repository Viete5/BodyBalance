#pragma once

#include <Sequence/mutable_array_sequence.h>
#include <box2d/box2d.h>
#include <cstdint>
#include <memory>

namespace balance {

using BodyId = int;
using JointId = int;

struct ContactPoint {
    const b2Body* body_a = nullptr;
    const b2Body* body_b = nullptr;
    b2Vec2 position{0, 0};
    b2Vec2 normal{0, 0};  // From body A toward body B.
    float separation = 0;
    float normal_impulse = 0;
    float tangent_impulse = 0;
};

class WorldSnapshot;

class PhysicsWorld {
public:
    static constexpr double step_seconds = 1.0 / 60.0;

    explicit PhysicsWorld(b2Vec2 gravity = {0, -9.81f});
    PhysicsWorld(const PhysicsWorld&) = delete;
    PhysicsWorld& operator=(const PhysicsWorld&) = delete;

    // IDs and borrowed Box2D objects are valid until this world is destroyed.
    // Create topology here. Use the native body, fixture, and joint APIs to edit it.
    BodyId add_body(const b2BodyDef& definition);
    JointId add_revolute(const b2RevoluteJointDef& definition);
    b2Body& body(BodyId id);
    const b2Body& body(BodyId id) const;
    b2RevoluteJoint& joint(JointId id);
    const b2RevoluteJoint& joint(JointId id) const;
    int body_count() const;
    int joint_count() const;

    void step();
    std::uint64_t ticks() const { return ticks_; }
    double time() const { return static_cast<double>(ticks_) * step_seconds; }
    void set_gravity(b2Vec2 gravity);
    void set_warm_starting(bool enabled);

    mutable_array_sequence<ContactPoint> contacts() const;
    const b2World& native() const { return world_; }
    void debug_draw(b2Draw& draw);

    // Checkpoint between ticks, after Step has cleared forces. Supports circles,
    // polygons, edges and revolute joints. IDs are preserved in the restored world.
    WorldSnapshot save() const;
    static std::unique_ptr<PhysicsWorld> restore(const WorldSnapshot& snapshot);

private:
    BodyId id_of(const b2Body* body) const;

    b2World world_;
    mutable_array_sequence<b2Body*> bodies_;
    mutable_array_sequence<b2RevoluteJoint*> joints_;
    std::uint64_t ticks_ = 0;
};

// Converts wall time to fixed ticks. A long stall drops excess whole ticks to
// bound work per rendered frame. It never changes the physics timestep.
class FrameClock {
public:
    int consume(double elapsed_seconds, double speed = 1.0);
    void reset() { remainder_ = 0; }

private:
    double remainder_ = 0;
};

}  // namespace balance
