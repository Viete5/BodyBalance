#include "physics/world_snapshot.hpp"

#include <stdexcept>

namespace engine::physics {

WorldSnapshot WorldSnapshot::capture(const PhysicsWorld& world) {
    if (world.native_world.IsLocked()) {
        throw std::logic_error("Capture a checkpoint between physics steps");
    }
    if (world.native_world.GetBodyCount() != world.body_count() || world.native_world.GetJointCount() != world.joint_count()) {
        throw std::logic_error("Checkpoint topology must be created through PhysicsWorld");
    }
    WorldSnapshot snapshot;
    snapshot.world_settings = world.settings();
    snapshot.tick_count = world.ticks();

    for (BodyId id = 0; id < world.body_count(); ++id) {
        const b2Body& source = world.body(id);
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
        snapshot.bodies.append(state);
    }

    for (JointId id = 0; id < world.joint_count(); ++id) {
        // В Box2D 2.4 методы GetBodyA и GetBodyB доступны только для неконстантных суставов.
        b2RevoluteJoint& source = *world.joints[id];
        WorldSnapshot::RevoluteState state;
        state.body_a = world.id_of(source.GetBodyA());
        state.body_b = world.id_of(source.GetBodyB());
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
        snapshot.joints.append(state);
    }
    return snapshot;
}

std::unique_ptr<PhysicsWorld> WorldSnapshot::restore() const {
    // В новом мире Box2D заново рассчитает контакты. История работы решателя в снимке не хранится.
    auto restored = std::make_unique<PhysicsWorld>(world_settings);
    restored->tick_count = tick_count;

    for (BodyId id = 0; id < bodies.get_length(); ++id) {
        const auto& state = bodies[id];
        auto def = state.definition;
        // Восстановим скорости после задания форм и массы, чтобы сдвиг центра масс на них не повлиял.
        def.linearVelocity.SetZero();
        def.angularVelocity = 0;
        def.awake = true;
        b2Body& body = restored->body(restored->add_body(def));

        // Box2D добавляет формы в начало списка, поэтому обходим снимок в обратном порядке.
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

    for (JointId id = 0; id < joints.get_length(); ++id) {
        const auto& state = joints[id];
        auto def = state.definition;
        def.bodyA = &restored->body(state.body_a);
        def.bodyB = &restored->body(state.body_b);
        restored->add_revolute(def);
    }
    for (BodyId id = 0; id < bodies.get_length(); ++id) {
        const b2BodyDef& def = bodies[id].definition;
        b2Body& body = restored->body(id);
        body.SetLinearVelocity(def.linearVelocity);
        body.SetAngularVelocity(def.angularVelocity);
        body.SetAwake(def.awake);
    }
    return restored;
}

}  // namespace engine::physics
