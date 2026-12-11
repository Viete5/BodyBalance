#include "balance/experiments.hpp"
#include "balance/snapshot.hpp"

#include <numbers>
#include <stdexcept>
#include <utility>

namespace balance {
namespace {

b2Body& add_box(PhysicsWorld& world, b2BodyType type, b2Vec2 position, b2Vec2 half_extent,
                float angle = 0, float friction = 0.6f) {
    b2BodyDef body_def;
    body_def.type = type;
    body_def.position = position;
    body_def.angle = angle;
    b2Body& body = world.body(world.add_body(body_def));

    b2PolygonShape shape;
    shape.SetAsBox(half_extent.x, half_extent.y);
    b2FixtureDef fixture;
    fixture.shape = &shape;
    fixture.density = 1.0f;
    fixture.friction = friction;
    body.CreateFixture(&fixture);
    return body;
}

void add_ground(PhysicsWorld& world, float surface_y = 0) {
    add_box(world, b2_staticBody, {0, surface_y - 0.18f}, {8, 0.18f});
}

void add_falling_bodies(PhysicsWorld& world) {
    add_ground(world);
    add_box(world, b2_dynamicBody, {-1.65f, 4.0f}, {0.5f, 0.45f}, 0.28f);
    b2BodyDef def;
    def.type = b2_dynamicBody;
    def.position.Set(1.3f, 5.2f);
    b2CircleShape circle;
    circle.m_radius = 0.48f;
    b2FixtureDef fixture;
    fixture.shape = &circle;
    fixture.density = 1.5f;
    fixture.restitution = 0.45f;
    world.body(world.add_body(def)).CreateFixture(&fixture);
}

void add_slope(PhysicsWorld& world) {
    constexpr float angle = 18 * std::numbers::pi_v<float> / 180;
    const b2Vec2 center{0, 1.5f};
    add_ground(world, -0.5f);
    add_box(world, b2_staticBody, center, {4.5f, 0.18f}, angle, 0.24f);
    const b2Vec2 start = center + b2Mul(b2Rot(angle), b2Vec2{2.8f, 0.61f});
    add_box(world, b2_dynamicBody, start, {0.48f, 0.40f}, angle, 0.24f);
}

void add_pendulum(PhysicsWorld& world, Scene scene) {
    const b2Vec2 pivot{0, 4.55f};
    b2Body& support = add_box(world, b2_staticBody, pivot, {0.25f, 0.20f}, 0);
    const float angle = scene == Scene::pendulum ? 0.78f : 0.0f;
    const b2Vec2 center = pivot + b2Mul(b2Rot(angle), b2Vec2{0, -1.5f});
    b2Body& rod = add_box(world, b2_dynamicBody, center, {0.14f, 1.50f}, angle);
    b2CircleShape bob;
    bob.m_p.Set(0, -1.36f);
    bob.m_radius = 0.33f;
    rod.CreateFixture(&bob, 2.0f);
    rod.SetAngularDamping(0.06f);

    b2RevoluteJointDef joint;
    joint.Initialize(&support, &rod, pivot);
    if (scene == Scene::motor || scene == Scene::limits) {
        joint.enableMotor = true;
        joint.motorSpeed = 1.6f;
        joint.maxMotorTorque = 24.0f;
    }
    if (scene == Scene::limits) {
        joint.enableLimit = true;
        joint.lowerAngle = -0.55f;
        joint.upperAngle = 0.55f;
    }
    world.add_revolute(joint);
}

void add_platform(PhysicsWorld& world) {
    add_ground(world, -0.5f);
    b2Body& platform = add_box(world, b2_kinematicBody, {-3.5f, 1.1f}, {2.1f, 0.20f});
    platform.SetLinearVelocity({1.6f, 0});
    add_box(world, b2_dynamicBody, {-3.9f, 1.76f}, {0.38f, 0.43f});
}

}  // namespace

Experiment::Experiment(Scene scene) {
    restart(scene);
}

void Experiment::restart(Scene scene) {
    std::array<std::unique_ptr<PhysicsWorld>, 2> next;
    next[0] = std::make_unique<PhysicsWorld>();
    PhysicsWorld& world = *next[0];
    switch (scene) {
        case Scene::falling:
            add_falling_bodies(world);
            break;
        case Scene::slope:
            add_slope(world);
            break;
        case Scene::pendulum:
        case Scene::motor:
        case Scene::limits:
            add_pendulum(world, scene);
            break;
        case Scene::platform:
            add_platform(world);
            break;
        case Scene::branches: {
            add_ground(world);
            b2Body& box = add_box(world, b2_dynamicBody, {0, 2.65f}, {0.42f, 0.42f});
            WorldSnapshot start = world.save();
            next[1] = PhysicsWorld::restore(start);
            box.ApplyLinearImpulseToCenter({-2.1f, 0}, true);
            next[1]->body(1).ApplyLinearImpulseToCenter({2.1f, 1.0f}, true);
            break;
        }
        default:
            throw std::invalid_argument("Unknown experiment scene");
    }
    worlds_ = std::move(next);
    scene_ = scene;
}

PhysicsWorld& Experiment::world(int index) {
    return const_cast<PhysicsWorld&>(std::as_const(*this).world(index));
}

const PhysicsWorld& Experiment::world(int index) const {
    if (index < 0 || index >= world_count()) {
        throw std::out_of_range("Experiment world index");
    }
    return *worlds_[index];
}

void Experiment::step() {
    if (scene_ == Scene::platform) {
        b2Body& platform = worlds_[0]->body(1);
        const float x = platform.GetPosition().x;
        b2Vec2 velocity = platform.GetLinearVelocity();
        if ((x >= 4.5f && velocity.x > 0) || (x <= -4.5f && velocity.x < 0)) {
            velocity.x = -velocity.x;
            platform.SetLinearVelocity(velocity);
        }
    }
    for (int i = 0; i < world_count(); ++i) {
        worlds_[i]->step();
    }
}

}  // namespace balance
