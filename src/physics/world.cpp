#include "balance/world.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace balance {

PhysicsWorld::PhysicsWorld(b2Vec2 gravity) : world_(gravity) {
    if (!gravity.IsValid()) {
        throw std::invalid_argument("Gravity must be finite");
    }
}

BodyId PhysicsWorld::add_body(const b2BodyDef& definition) {
    const BodyId id = bodies_.get_length();
    bodies_.append(nullptr);
    bodies_[id] = world_.CreateBody(&definition);
    return id;
}

JointId PhysicsWorld::add_revolute(const b2RevoluteJointDef& definition) {
    if (!definition.bodyA || !definition.bodyB ||
        definition.bodyA == definition.bodyB ||
        definition.bodyA->GetWorld() != &world_ || definition.bodyB->GetWorld() != &world_) {
        throw std::invalid_argument("Revolute joint requires distinct bodies in this world");
    }
    const JointId id = joints_.get_length();
    joints_.append(nullptr);
    joints_[id] = static_cast<b2RevoluteJoint*>(world_.CreateJoint(&definition));
    return id;
}

b2Body& PhysicsWorld::body(BodyId id) { return *bodies_[id]; }
const b2Body& PhysicsWorld::body(BodyId id) const { return *bodies_[id]; }
b2RevoluteJoint& PhysicsWorld::joint(JointId id) { return *joints_[id]; }
const b2RevoluteJoint& PhysicsWorld::joint(JointId id) const { return *joints_[id]; }
int PhysicsWorld::body_count() const { return bodies_.get_length(); }
int PhysicsWorld::joint_count() const { return joints_.get_length(); }

BodyId PhysicsWorld::id_of(const b2Body* body) const {
    for (BodyId id = 0; id < body_count(); ++id) {
        if (bodies_[id] == body) {
            return id;
        }
    }
    throw std::logic_error("Body was not created by PhysicsWorld");
}

void PhysicsWorld::step() {
    world_.Step(static_cast<float>(step_seconds), 8, 3);
    ++ticks_;
}

void PhysicsWorld::set_gravity(b2Vec2 gravity) {
    if (!gravity.IsValid()) {
        throw std::invalid_argument("Gravity must be finite");
    }
    world_.SetGravity(gravity);
    for (BodyId id = 0; id < body_count(); ++id) {
        if (body(id).GetType() == b2_dynamicBody) {
            body(id).SetAwake(true);
        }
    }
}

void PhysicsWorld::set_warm_starting(bool enabled) {
    world_.SetWarmStarting(enabled);
}

mutable_array_sequence<ContactPoint> PhysicsWorld::contacts() const {
    mutable_array_sequence<ContactPoint> result;
    for (const b2Contact* contact = world_.GetContactList(); contact; contact = contact->GetNext()) {
        const b2Manifold& manifold = *contact->GetManifold();
        if (!contact->IsEnabled() || !contact->IsTouching() || manifold.pointCount == 0) {
            continue;
        }
        b2WorldManifold world_manifold;
        contact->GetWorldManifold(&world_manifold);
        for (int i = 0; i < manifold.pointCount; ++i) {
            result.append({
                contact->GetFixtureA()->GetBody(), contact->GetFixtureB()->GetBody(),
                world_manifold.points[i], world_manifold.normal, world_manifold.separations[i],
                manifold.points[i].normalImpulse, manifold.points[i].tangentImpulse,
            });
        }
    }
    return result;
}

void PhysicsWorld::debug_draw(b2Draw& draw) {
    world_.SetDebugDraw(&draw);
    try {
        world_.DebugDraw();
    } catch (...) {
        world_.SetDebugDraw(nullptr);
        throw;
    }
    world_.SetDebugDraw(nullptr);
}

int FrameClock::consume(double elapsed_seconds, double speed) {
    constexpr int max_ticks_per_frame = 8;
    if (!std::isfinite(elapsed_seconds) || !std::isfinite(speed) ||
        elapsed_seconds <= 0 || speed <= 0) {
        return 0;
    }
    remainder_ += std::min(elapsed_seconds, 0.25) * std::min(speed, 4.0);
    const int due = static_cast<int>(std::floor(
        (remainder_ + 1e-10) / PhysicsWorld::step_seconds));
    remainder_ = std::max(0.0, remainder_ - due * PhysicsWorld::step_seconds);
    return std::min(due, max_ticks_per_frame);
}

}  // namespace balance
