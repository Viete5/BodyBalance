#include "physics/physics_world.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

namespace engine::physics {

namespace {

WorldSettings validate_settings(const WorldSettings& settings) {
    constexpr double float_max = std::numeric_limits<float>::max();
    if (!std::isfinite(settings.step_seconds) || settings.step_seconds <= 1.0 / float_max ||
        settings.step_seconds > float_max || settings.velocity_iterations <= 0 ||
        settings.position_iterations <= 0 || !settings.gravity.IsValid()) {
        throw std::invalid_argument("Invalid physics world settings");
    }
    const auto step = static_cast<float>(settings.step_seconds);
    if (!std::isfinite(1.0f / step)) {
        throw std::invalid_argument("Physics step is too small for Box2D");
    }
    return settings;
}

bool nonnegative(float value) {
    return b2IsValid(value) && value >= 0;
}

}  // namespace

PhysicsWorld::PhysicsWorld(const WorldSettings& settings)
    : world_settings(validate_settings(settings)), native_world(world_settings.gravity) {
    native_world.SetAllowSleeping(world_settings.allow_sleep);
    native_world.SetWarmStarting(world_settings.warm_starting);
    native_world.SetContinuousPhysics(world_settings.continuous_physics);
}

BodyId PhysicsWorld::add_body(const b2BodyDef& definition) {
    if (native_world.IsLocked()) {
        throw std::logic_error("Cannot add a body during a physics step");
    }
    if ((definition.type != b2_staticBody && definition.type != b2_kinematicBody &&
         definition.type != b2_dynamicBody) || !definition.position.IsValid() ||
        !definition.linearVelocity.IsValid() || !b2IsValid(definition.angle) ||
        !b2IsValid(definition.angularVelocity) || !b2IsValid(definition.gravityScale) ||
        !nonnegative(definition.linearDamping) || !nonnegative(definition.angularDamping)) {
        throw std::invalid_argument("Invalid body definition");
    }
    const BodyId id = bodies.get_length();
    bodies.append(nullptr);
    bodies[id] = native_world.CreateBody(&definition);
    return id;
}

BodyId PhysicsWorld::add_box(const b2BodyDef& definition, b2Vec2 half_extent, b2FixtureDef material) {
    if (!half_extent.IsValid() || half_extent.x <= 0 || half_extent.y <= 0 ||
        !nonnegative(material.density) || !nonnegative(material.friction) ||
        !nonnegative(material.restitution) || !nonnegative(material.restitutionThreshold)) {
        throw std::invalid_argument("Invalid box geometry or material");
    }
    b2PolygonShape shape;
    shape.SetAsBox(half_extent.x, half_extent.y);
    material.shape = &shape;
    const auto id = add_body(definition);
    body(id).CreateFixture(&material);
    return id;
}

JointId PhysicsWorld::add_revolute(const b2RevoluteJointDef& definition) {
    if (native_world.IsLocked()) {
        throw std::logic_error("Cannot add a joint during a physics step");
    }
    if (!definition.bodyA || !definition.bodyB ||
        definition.bodyA == definition.bodyB ||
        definition.bodyA->GetWorld() != &native_world || definition.bodyB->GetWorld() != &native_world) {
        throw std::invalid_argument("Revolute joint requires distinct bodies in this world");
    }
    if (!definition.localAnchorA.IsValid() || !definition.localAnchorB.IsValid() ||
        !b2IsValid(definition.referenceAngle) || !b2IsValid(definition.lowerAngle) ||
        !b2IsValid(definition.upperAngle) || definition.lowerAngle > definition.upperAngle ||
        !b2IsValid(definition.motorSpeed) || !nonnegative(definition.maxMotorTorque)) {
        throw std::invalid_argument("Invalid revolute joint settings");
    }
    const JointId id = joints.get_length();
    joints.append(nullptr);
    joints[id] = static_cast<b2RevoluteJoint*>(native_world.CreateJoint(&definition));
    return id;
}

b2Body& PhysicsWorld::body(BodyId id) { return *bodies[id]; }
const b2Body& PhysicsWorld::body(BodyId id) const { return *bodies[id]; }
b2RevoluteJoint& PhysicsWorld::joint(JointId id) { return *joints[id]; }
const b2RevoluteJoint& PhysicsWorld::joint(JointId id) const { return *joints[id]; }
int PhysicsWorld::body_count() const { return bodies.get_length(); }
int PhysicsWorld::joint_count() const { return joints.get_length(); }

BodyId PhysicsWorld::id_of(const b2Body* body) const {
    for (BodyId id = 0; id < body_count(); ++id) {
        if (bodies[id] == body) {
            return id;
        }
    }
    throw std::logic_error("Body was not created by PhysicsWorld");
}

void PhysicsWorld::step() {
    native_world.Step(static_cast<float>(world_settings.step_seconds),
                world_settings.velocity_iterations, world_settings.position_iterations);
    ++tick_count;
}

void PhysicsWorld::set_gravity(b2Vec2 gravity) {
    if (!gravity.IsValid()) {
        throw std::invalid_argument("Gravity must be finite");
    }
    world_settings.gravity = gravity;
    native_world.SetGravity(gravity);
    for (BodyId id = 0; id < body_count(); ++id) {
        if (body(id).GetType() == b2_dynamicBody) {
            body(id).SetAwake(true);
        }
    }
}

void PhysicsWorld::set_warm_starting(bool enabled) {
    world_settings.warm_starting = enabled;
    native_world.SetWarmStarting(enabled);
}

void PhysicsWorld::debug_draw(b2Draw& draw) {
    native_world.SetDebugDraw(&draw);
    try {
        native_world.DebugDraw();
    } catch (...) {
        native_world.SetDebugDraw(nullptr);
        throw;
    }
    native_world.SetDebugDraw(nullptr);
}

}  // namespace engine::physics
