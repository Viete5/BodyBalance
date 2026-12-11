#include "balance/snapshot.hpp"

#include <stdexcept>

namespace balance {

WorldSnapshot PhysicsWorld::save() const {
    if (world_.GetBodyCount() != body_count() || world_.GetJointCount() != joint_count()) {
        throw std::logic_error("Checkpoint topology must be created through PhysicsWorld");
    }
    WorldSnapshot snapshot;
    snapshot.gravity_ = world_.GetGravity();
    snapshot.ticks_ = ticks_;
    snapshot.warm_starting_ = world_.GetWarmStarting();
    snapshot.allow_sleep_ = world_.GetAllowSleeping();
    snapshot.continuous_ = world_.GetContinuousPhysics();

    for (BodyId id = 0; id < body_count(); ++id) {
        const b2Body& source = body(id);
        WorldSnapshot::BodyState state;
        auto& def = state.definition;
        def.type = source.GetType();
        def.position = source.GetPosition();
        def.angle = source.GetAngle();
        def.linearVelocity = source.GetLinearVelocity();
        def.angularVelocity = source.GetAngularVelocity();
        def.linearDamping = source.GetLinearDamping();
        def.angularDamping = source.GetAngularDamping();
        def.allowSleep = source.IsSleepingAllowed();
        def.awake = source.IsAwake();
        def.fixedRotation = source.IsFixedRotation();
        def.bullet = source.IsBullet();
        def.enabled = source.IsEnabled();
        def.gravityScale = source.GetGravityScale();
        source.GetMassData(&state.mass);

        for (const b2Fixture* fixture = source.GetFixtureList(); fixture; fixture = fixture->GetNext()) {
            WorldSnapshot::FixtureState saved;
            switch (fixture->GetType()) {
                case b2Shape::e_circle:
                    saved.shape = *static_cast<const b2CircleShape*>(fixture->GetShape());
                    break;
                case b2Shape::e_polygon:
                    saved.shape = *static_cast<const b2PolygonShape*>(fixture->GetShape());
                    break;
                case b2Shape::e_edge:
                    saved.shape = *static_cast<const b2EdgeShape*>(fixture->GetShape());
                    break;
                default:
                    throw std::invalid_argument("This fixture shape is unsupported by checkpoints");
            }
            saved.material.density = fixture->GetDensity();
            saved.material.friction = fixture->GetFriction();
            saved.material.restitution = fixture->GetRestitution();
            saved.material.restitutionThreshold = fixture->GetRestitutionThreshold();
            saved.material.isSensor = fixture->IsSensor();
            saved.material.filter = fixture->GetFilterData();
            state.fixtures.append(saved);
        }
        snapshot.bodies_.append(state);
    }

    for (JointId id = 0; id < joint_count(); ++id) {
        // Box2D 2.4 exposes GetBodyA/GetBodyB only on non-const joints.
        b2RevoluteJoint& source = *joints_[id];
        WorldSnapshot::RevoluteState state;
        state.body_a = id_of(source.GetBodyA());
        state.body_b = id_of(source.GetBodyB());
        auto& def = state.definition;
        def.localAnchorA = source.GetLocalAnchorA();
        def.localAnchorB = source.GetLocalAnchorB();
        def.referenceAngle = source.GetReferenceAngle();
        def.collideConnected = source.GetCollideConnected();
        def.enableLimit = source.IsLimitEnabled();
        def.lowerAngle = source.GetLowerLimit();
        def.upperAngle = source.GetUpperLimit();
        def.enableMotor = source.IsMotorEnabled();
        def.motorSpeed = source.GetMotorSpeed();
        def.maxMotorTorque = source.GetMaxMotorTorque();
        snapshot.joints_.append(state);
    }
    return snapshot;
}

std::unique_ptr<PhysicsWorld> PhysicsWorld::restore(const WorldSnapshot& snapshot) {
    auto restored = std::make_unique<PhysicsWorld>(snapshot.gravity_);
    restored->world_.SetAllowSleeping(snapshot.allow_sleep_);
    restored->world_.SetWarmStarting(snapshot.warm_starting_);
    restored->world_.SetContinuousPhysics(snapshot.continuous_);
    restored->ticks_ = snapshot.ticks_;

    for (BodyId id = 0; id < snapshot.bodies_.get_length(); ++id) {
        const auto& state = snapshot.bodies_[id];
        auto def = state.definition;
        // Restore velocity after fixtures and mass so their CoM shifts cannot alter it.
        def.linearVelocity.SetZero();
        def.angularVelocity = 0;
        def.awake = true;
        b2Body& body = restored->body(restored->add_body(def));

        // Box2D inserts at the head of the fixture list. Reverse enumeration
        // here to reproduce the original order.
        for (int i = state.fixtures.get_length() - 1; i >= 0; --i) {
            const auto& fixture = state.fixtures[i];
            b2FixtureDef material = fixture.material;
            std::visit([&](const auto& shape) {
                material.shape = &shape;
                body.CreateFixture(&material);
            }, fixture.shape);
        }
        if (def.type == b2_dynamicBody) {
            body.SetMassData(&state.mass);
        }
    }

    for (JointId id = 0; id < snapshot.joints_.get_length(); ++id) {
        const auto& state = snapshot.joints_[id];
        auto def = state.definition;
        def.bodyA = &restored->body(state.body_a);
        def.bodyB = &restored->body(state.body_b);
        restored->add_revolute(def);
    }
    for (BodyId id = 0; id < snapshot.bodies_.get_length(); ++id) {
        const b2BodyDef& def = snapshot.bodies_[id].definition;
        b2Body& body = restored->body(id);
        body.SetLinearVelocity(def.linearVelocity);
        body.SetAngularVelocity(def.angularVelocity);
        body.SetAwake(def.awake);
    }
    return restored;
}

}  // namespace balance
