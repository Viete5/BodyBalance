#include "physics/physics_world.hpp"

#include <cmath>
#include <limits>

namespace engine::physics {

namespace {

bool nonnegative(float value) {
    return b2IsValid(value) && value >= 0;
}

}  // namespace

PhysicsWorld::PhysicsWorld() : PhysicsWorld(WorldSettings{}) {}

std::expected<std::unique_ptr<PhysicsWorld>, std::string> PhysicsWorld::create(const WorldSettings& settings) {
    const double dt = settings.step_seconds;
    if (!(dt > 1.0 / std::numeric_limits<float>::max() && dt <= std::numeric_limits<float>::max()) ||
        !std::isfinite(1.0f / static_cast<float>(dt))) {
        return std::unexpected(std::string("Недопустимый шаг физики"));
    }
    if (settings.velocity_iterations <= 0 || settings.position_iterations <= 0) {
        return std::unexpected(std::string("Число итераций должно быть положительным"));
    }
    if (!settings.gravity.IsValid()) {
        return std::unexpected(std::string("Некорректная гравитация"));
    }
    return std::unique_ptr<PhysicsWorld>(new PhysicsWorld(settings));
}

PhysicsWorld::PhysicsWorld(const WorldSettings& settings)
    : world_settings(settings), native_world(world_settings.gravity) {
    native_world.SetAllowSleeping(world_settings.allow_sleep);
    native_world.SetWarmStarting(world_settings.warm_starting);
    native_world.SetContinuousPhysics(world_settings.continuous_physics);
}

std::expected<BodyId, std::string> PhysicsWorld::add_body(const b2BodyDef& definition) {
    if (native_world.IsLocked()) {
        return std::unexpected(std::string("Нельзя добавить тело во время шага"));
    }
    if ((definition.type != b2_staticBody && definition.type != b2_kinematicBody &&
         definition.type != b2_dynamicBody) || !definition.position.IsValid() ||
        !definition.linearVelocity.IsValid() || !b2IsValid(definition.angle) ||
        !b2IsValid(definition.angularVelocity) || !b2IsValid(definition.gravityScale) ||
        !nonnegative(definition.linearDamping) || !nonnegative(definition.angularDamping)) {
        return std::unexpected(std::string("Некорректные параметры тела"));
    }
    const BodyId id = bodies.get_length();
    bodies.append(nullptr);
    bodies.at_unchecked(id) = native_world.CreateBody(&definition);
    return id;
}

std::expected<BodyId, std::string> PhysicsWorld::add_box(const b2BodyDef& definition, b2Vec2 half_extent, b2FixtureDef material) {
    if (!half_extent.IsValid() || half_extent.x <= 0 || half_extent.y <= 0 ||
        !nonnegative(material.density) || !nonnegative(material.friction) ||
        !nonnegative(material.restitution) || !nonnegative(material.restitutionThreshold)) {
        return std::unexpected(std::string("Некорректная геометрия или материал"));
    }
    b2PolygonShape shape;
    shape.SetAsBox(half_extent.x, half_extent.y);
    material.shape = &shape;
    const auto id = add_body(definition);
    if (!id) return std::unexpected(id.error());
    bodies.at_unchecked(*id)->CreateFixture(&material);
    return id;
}

std::expected<JointId, std::string> PhysicsWorld::add_revolute(const b2RevoluteJointDef& definition) {
    if (native_world.IsLocked()) {
        return std::unexpected(std::string("Нельзя создать сустав во время шага"));
    }
    if (!definition.bodyA || !definition.bodyB ||
        definition.bodyA == definition.bodyB ||
        definition.bodyA->GetWorld() != &native_world || definition.bodyB->GetWorld() != &native_world) {
        return std::unexpected(std::string("Сустав требует два разных тела одного мира"));
    }
    if (!definition.localAnchorA.IsValid() || !definition.localAnchorB.IsValid() ||
        !b2IsValid(definition.referenceAngle) || !b2IsValid(definition.lowerAngle) ||
        !b2IsValid(definition.upperAngle) || definition.lowerAngle > definition.upperAngle ||
        !b2IsValid(definition.motorSpeed) || !nonnegative(definition.maxMotorTorque)) {
        return std::unexpected(std::string("Некорректные параметры сустава"));
    }
    const JointId id = joints.get_length();
    joints.append(nullptr);
    joints.at_unchecked(id) = static_cast<b2RevoluteJoint*>(native_world.CreateJoint(&definition));
    return id;
}

std::expected<b2Body*, std::string> PhysicsWorld::body(BodyId id) {
    if (id < 0 || id >= body_count()) {
        return std::unexpected("Неизвестное тело " + std::to_string(id));
    }
    return bodies.at_unchecked(id);
}

std::expected<const b2Body*, std::string> PhysicsWorld::body(BodyId id) const {
    if (id < 0 || id >= body_count()) {
        return std::unexpected("Неизвестное тело " + std::to_string(id));
    }
    return bodies.at_unchecked(id);
}

std::expected<b2RevoluteJoint*, std::string> PhysicsWorld::joint(JointId id) {
    if (id < 0 || id >= joint_count()) {
        return std::unexpected("Неизвестный сустав " + std::to_string(id));
    }
    return joints.at_unchecked(id);
}

std::expected<const b2RevoluteJoint*, std::string> PhysicsWorld::joint(JointId id) const {
    if (id < 0 || id >= joint_count()) {
        return std::unexpected("Неизвестный сустав " + std::to_string(id));
    }
    return joints.at_unchecked(id);
}

int PhysicsWorld::body_count() const { return bodies.get_length(); }
int PhysicsWorld::joint_count() const { return joints.get_length(); }

std::expected<BodyId, std::string> PhysicsWorld::id_of(const b2Body* body) const {
    for (BodyId id = 0; id < body_count(); ++id) {
        if (bodies.at_unchecked(id) == body) {
            return id;
        }
    }
    return std::unexpected(std::string("Тело не зарегистрировано в PhysicsWorld"));
}

mutable_array_sequence<ContactPoint> PhysicsWorld::contact_points() const {
    mutable_array_sequence<ContactPoint> result;
    for (const b2Contact* contact = native_world.GetContactList(); contact; contact = contact->GetNext()) {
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

std::expected<std::unique_ptr<PhysicsWorld>, std::string> PhysicsWorld::copy() const {
    if (native_world.IsLocked()) {
        return std::unexpected("Копирование доступно только между шагами");
    }
    if (native_world.GetBodyCount() != body_count() || native_world.GetJointCount() != joint_count()) {
        return std::unexpected("В мире есть незарегистрированные тела или суставы");
    }
    auto result = create(world_settings);
    if (!result) return std::unexpected(result.error());
    auto& target = **result;
    target.tick_count = tick_count;

    // Порядок регистрации сохраняет локальные идентификаторы тел и суставов.
    mutable_array_sequence<const b2Fixture*> fixtures;
    for (BodyId id = 0; id < body_count(); ++id) {
        const auto& source = *bodies.at_unchecked(id);
        b2BodyDef def;
        def.type = source.GetType();
        def.position = source.GetPosition();
        def.angle = source.GetAngle();
        def.linearDamping = source.GetLinearDamping();
        def.angularDamping = source.GetAngularDamping();
        def.allowSleep = source.IsSleepingAllowed();
        def.fixedRotation = source.IsFixedRotation();
        def.bullet = source.IsBullet();
        def.enabled = source.IsEnabled();
        def.gravityScale = source.GetGravityScale();
        auto created = target.add_body(def);
        if (!created) return std::unexpected(created.error());
        auto& body = *target.bodies.at_unchecked(id);

        // Box2D добавляет формы в начало списка и копирует геометрию в новый мир.
        for (auto* fixture = source.GetFixtureList(); fixture; fixture = fixture->GetNext()) {
            if (fixture->GetType() == b2Shape::e_chain) {
                return std::unexpected("Неподдерживаемая форма тела " + std::to_string(id));
            }
            fixtures.append(fixture);
        }
        while (fixtures.get_length() > 0) {
            auto next_fixture = fixtures.pop();
            if (!next_fixture) return std::unexpected(next_fixture.error());
            const auto* fixture = *next_fixture;
            b2FixtureDef material;
            material.shape = fixture->GetShape();
            material.density = fixture->GetDensity();
            material.friction = fixture->GetFriction();
            material.restitution = fixture->GetRestitution();
            material.restitutionThreshold = fixture->GetRestitutionThreshold();
            material.isSensor = fixture->IsSensor();
            material.filter = fixture->GetFilterData();
            body.CreateFixture(&material);
        }
        if (def.type == b2_dynamicBody) {
            b2MassData mass;
            source.GetMassData(&mass);
            body.SetMassData(&mass);
        }
    }

    for (JointId id = 0; id < joint_count(); ++id) {
        auto& source = *joints.at_unchecked(id);
        auto a = id_of(source.GetBodyA());
        auto b = id_of(source.GetBodyB());
        if (!a) return std::unexpected(a.error());
        if (!b) return std::unexpected(b.error());
        b2RevoluteJointDef def;
        def.bodyA = target.bodies.at_unchecked(*a);
        def.bodyB = target.bodies.at_unchecked(*b);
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
        auto created = target.add_revolute(def);
        if (!created) return std::unexpected(created.error());
    }

    // Сдвиг центра масс при создании форм может менять скорость тела.
    for (BodyId id = 0; id < body_count(); ++id) {
        target.bodies.at_unchecked(id)->SetLinearVelocity(bodies.at_unchecked(id)->GetLinearVelocity());
        target.bodies.at_unchecked(id)->SetAngularVelocity(bodies.at_unchecked(id)->GetAngularVelocity());
        target.bodies.at_unchecked(id)->SetAwake(bodies.at_unchecked(id)->IsAwake());
    }
    return result;
}

void PhysicsWorld::step() {
    native_world.Step(static_cast<float>(world_settings.step_seconds),
                world_settings.velocity_iterations, world_settings.position_iterations);
    ++tick_count;
}

std::expected<void, std::string> PhysicsWorld::set_gravity(b2Vec2 gravity) {
    if (!gravity.IsValid()) {
        return std::unexpected(std::string("Некорректная гравитация"));
    }
    world_settings.gravity = gravity;
    native_world.SetGravity(gravity);
    for (BodyId id = 0; id < body_count(); ++id) {
        if (bodies.at_unchecked(id)->GetType() == b2_dynamicBody) {
            bodies.at_unchecked(id)->SetAwake(true);
        }
    }
    return {};
}

void PhysicsWorld::set_warm_starting(bool enabled) {
    world_settings.warm_starting = enabled;
    native_world.SetWarmStarting(enabled);
}

}  // namespace engine::physics
