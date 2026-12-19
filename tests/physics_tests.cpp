#include "control/balance_controller.hpp"
#include "control/joint_controller.hpp"
#include "control/balance_analyzer.hpp"
#include "simulation/simulation.hpp"
#include "results.hpp"
#include "physics/physics_world.hpp"
#include "graphics/camera2d.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using namespace engine::physics;
using balance::simulation::Simulation;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

void near(double actual, double expected, double tolerance, std::string_view message) {
    if (!(std::abs(actual - expected) <= tolerance)) {
        throw std::runtime_error(std::string(message) + " (got " + std::to_string(actual) +
                                 ", expected " + std::to_string(expected) + ")");
    }
}

using test::must;
using test::expect_error;

template<typename World>
auto& body_at(World& world, BodyId id) {
    return *must(world.body(id));
}

template<typename World>
auto& joint_at(World& world, JointId id) {
    return *must(world.joint(id));
}

BodyId make_box(PhysicsWorld& world, b2BodyType type, b2Vec2 position,
                b2Vec2 half_extent = {0.5f, 0.5f}, float angle = 0) {
    b2BodyDef definition;
    definition.type = type;
    definition.position = position;
    definition.angle = angle;
    definition.allowSleep = false;
    const auto id = must(world.add_body(definition));
    b2PolygonShape shape;
    shape.SetAsBox(half_extent.x, half_extent.y);
    body_at(world, id).CreateFixture(&shape, 1.0f);
    return id;
}

void run_ticks(PhysicsWorld& world, int count) {
    for (int i = 0; i < count; ++i) {
        world.step();
    }
}

void test_world() {
    auto first_owner = must(PhysicsWorld::create({.gravity = {0, -6}}));
    auto& first = *first_owner;
    auto second_owner = must(PhysicsWorld::create({.gravity = {0, 0}}));
    auto& second = *second_owner;
    auto a = make_box(first, b2_dynamicBody, {0, 5});
    auto b = make_box(second, b2_dynamicBody, {0, 5});
    run_ticks(first, 120);
    near(first.time(), 1, 1e-12, "one simulated second at 120 Hz");
    near(body_at(first, a).GetLinearVelocity().y, -6, 3e-5, "gravity integrated");
    near(body_at(second, b).GetPosition().y, 5, 1e-8, "separate worlds");
    require(second.ticks() == 0, "stepping one world leaves the other clock alone");
    must(second.set_gravity({0, -3}));
    second.step();
    near(body_at(second, b).GetLinearVelocity().y, -0.025, 1e-5, "runtime gravity");

    for (double step : {0.0, -0.01, 1e-50, std::numeric_limits<double>::infinity(),
                        std::numeric_limits<double>::quiet_NaN()}) {
        expect_error(PhysicsWorld::create({.step_seconds = step}), "Недопустимый шаг физики", "invalid timestep");
    }
    expect_error(PhysicsWorld::create({.velocity_iterations = 0}),
                 "Число итераций должно быть положительным", "invalid velocity iterations");
    expect_error(PhysicsWorld::create({.position_iterations = -1}),
                 "Число итераций должно быть положительным", "invalid position iterations");
    expect_error(PhysicsWorld::create({.gravity = {0, std::numeric_limits<float>::quiet_NaN()}}),
                 "Некорректная гравитация", "invalid gravity");

    expect_error(second.set_gravity({NAN, 1}), "Некорректная гравитация", "invalid runtime gravity");
    near(second.native().GetGravity().y, -3, 0, "gravity unchanged after failure");
    expect_error(second.joint(-1), "Неизвестный сустав -1", "invalid joint ID");
    const auto custom = WorldSettings{
        .step_seconds = 0.01, .velocity_iterations = 12, .position_iterations = 5,
        .gravity = {2, -3}, .allow_sleep = false, .warm_starting = false, .continuous_physics = false,
    };
    auto source_owner = must(PhysicsWorld::create(custom));
    auto& source = *source_owner;
    const auto tracked = make_box(source, b2_dynamicBody, {0, 5});
    run_ticks(source, 7);
    auto restored = must(source.copy());
    require(restored->ticks() == 7, "snapshot restores elapsed tick count");
    near(restored->time(), 0.07, 1e-12, "snapshot restores custom elapsed time");
    near(restored->settings().step_seconds, 0.01, 1e-12, "snapshot restores timestep");
    near(restored->inverse_step(), 100, 1e-5, "motor torque uses inverse solver step");
    require(restored->settings().velocity_iterations == 12 && restored->settings().position_iterations == 5,
            "snapshot restores solver iterations");
    require(!restored->native().GetAllowSleeping() && !restored->native().GetWarmStarting() &&
            !restored->native().GetContinuousPhysics(), "snapshot restores native world flags");
    near(restored->native().GetGravity().x, 2, 1e-6, "snapshot restores gravity");
    restored->step();
    near(restored->time(), 0.08, 1e-12, "restored world advances by custom timestep");
    near(body_at(*restored, tracked).GetLinearVelocity().x, 0.16, 1e-5, "restored world uses custom gravity");
}

void test_bodies() {
    auto world_owner = must(PhysicsWorld::create({.gravity = {0, 0}}));
    auto& world = *world_owner;
    const auto body_id = make_box(world, b2_dynamicBody, {2, 4}, {1, 0.5f}, 0.3f);
    b2Body& body = body_at(world, body_id);
    near(body.GetMass(), 2, 1e-6, "shape density defines mass");
    near(body.GetWorldCenter().x, 2, 1e-6, "center of mass");
    near(body.GetAngle(), 0.3, 1e-6, "initial angle");
    require(body.GetInertia() > 0, "dynamic moment of inertia");

    b2CircleShape circle;
    circle.m_p.Set(0.2f, 0.1f);
    circle.m_radius = 0.15f;
    b2FixtureDef fixture;
    fixture.shape = &circle;
    fixture.friction = 0.72f;
    fixture.restitution = 0.37f;
    fixture.filter.maskBits = 0;
    body.CreateFixture(&fixture);
    b2MassData mass;
    mass.mass = 4;
    mass.center.Set(0.2f, 0);
    mass.I = 2.5f;
    body.SetMassData(&mass);
    near(body.GetMass(), 4, 1e-6, "manual mass");
    body.ApplyForceToCenter({24, 0}, true);
    world.step();
    near(body.GetLinearVelocity().x, 0.05, 1e-5, "force at center");
    body.ApplyLinearImpulseToCenter({4, 0}, true);
    body.ApplyTorque(12, true);
    world.step();
    near(body.GetLinearVelocity().x, 1.05, 1e-5, "impulse and force auto clear");
    require(body.GetAngularVelocity() > 0, "external torque");

    b2Body& platform = body_at(world, make_box(world, b2_kinematicBody, {0, -3}));
    platform.SetLinearVelocity({2, 0});
    world.step();
    near(platform.GetPosition().x, 2 * world.settings().step_seconds, 1e-6, "kinematic motion");

    const auto copy = must(world.copy());
    const b2Body& restored = body_at(*copy, body_id);
    require(restored.GetFixtureList()->GetType() == b2Shape::e_circle, "fixture order restored");
    near(restored.GetFixtureList()->GetFriction(), 0.72, 1e-6, "fixture friction restored");
    near(restored.GetFixtureList()->GetRestitution(), 0.37, 1e-6, "restitution restored");
    require(restored.GetFixtureList()->GetFilterData().maskBits == 0, "fixture filter restored");
    near(restored.GetMass(), 4, 1e-6, "overridden mass restored");
    near(restored.GetInertia(), 2.5, 1e-6, "overridden inertia restored");
    near(restored.GetLocalCenter().x, 0.2, 1e-6, "off-center mass restored");
    near(restored.GetLinearVelocity().x, body.GetLinearVelocity().x, 1e-6,
         "velocity restored after setting custom mass");

    b2BodyDef invalid_body;
    invalid_body.angularDamping = -1;
    expect_error(world.add_body(invalid_body), "Некорректные параметры тела", "negative damping rejected");
    expect_error(world.add_box(b2BodyDef{}, {0, 1}),
                 "Некорректная геометрия или материал", "zero box half extent rejected");
    expect_error(world.body(-1), "Неизвестное тело", "invalid body ID rejected");
    require(world.body_count() == 2, "invalid definitions do not insert bodies");
}

struct LockedWorldCheck final : b2ContactListener {
    explicit LockedWorldCheck(Simulation& simulation) : simulation(simulation) {}

    void BeginContact(b2Contact*) override {
        auto& world = simulation.world();
        auto snapshot = world.copy();
        auto body = world.add_body({});
        auto reset = simulation.restart();
        auto step = simulation.advance(0);
        rejected = !snapshot && snapshot.error().contains("Копирование доступно только между шагами") &&
                   !body && body.error().contains("Нельзя добавить тело во время шага") &&
                   !reset && reset.error().contains("Перезапуск доступен только между шагами") &&
                   !step && step.error().contains("Физический шаг уже выполняется");
    }

    Simulation& simulation;
    bool rejected = false;
};

void test_contacts() {
    Simulation simulation;
    must(simulation.initialize());
    LockedWorldCheck check(simulation);
    auto* native = body_at(simulation.world(), simulation.platform_id()).GetWorld();
    native->SetContactListener(&check);
    run_ticks(simulation.world(), 10);
    native->SetContactListener(nullptr);
    require(check.rejected, "locked world rejects snapshots, creation, restart and recursive step");
    must(simulation.world().copy());

    PhysicsWorld world;
    auto floor = make_box(world, b2_staticBody, {0, -0.2f}, {6, 0.2f});
    auto solid = make_box(world, b2_dynamicBody, {-2, 2});
    auto filtered = make_box(world, b2_dynamicBody, {2, 2});
    b2Filter filter;
    filter.maskBits = 0;
    body_at(world, filtered).GetFixtureList()->SetFilterData(filter);
    run_ticks(world, 180);
    require(body_at(world, filtered).GetPosition().y < -5.0f, "filtered body passes through ground");
    const auto points = world.contact_points();
    require(points.get_length() > 0, "ground has contact points");
    for (int i = 0; i < points.get_length(); ++i) {
        const auto& point = points.at_unchecked(i);
        require((point.body_a == &body_at(world, floor) && point.body_b == &body_at(world, solid)) ||
                (point.body_b == &body_at(world, floor) && point.body_a == &body_at(world, solid)),
                "contact references the correct pair");
        near(std::abs(point.normal.y), 1, 1e-3, "world-space normal");
        require(point.normal_impulse > 0, "normal impulse available");
    }
}

struct Pendulum {
    BodyId mount;
    JointId joint;
};

Pendulum make_pendulum(PhysicsWorld& world, bool limits) {
    const b2Vec2 pivot{0, 4.55f};
    const auto mount = make_box(world, b2_staticBody, pivot, {0.25f, 0.20f});
    const auto rod = make_box(world, b2_dynamicBody, pivot + b2Vec2{0, -1.5f}, {0.14f, 1.50f});
    auto& link = body_at(world, rod);
    b2CircleShape bob;
    bob.m_p.Set(0, -1.36f);
    bob.m_radius = 0.33f;
    link.CreateFixture(&bob, 2.0f);
    link.SetAngularDamping(0.06f);

    b2RevoluteJointDef joint;
    joint.Initialize(&body_at(world, mount), &link, pivot);
    joint.enableMotor = true;
    joint.motorSpeed = 1.6f;
    joint.maxMotorTorque = 24;
    joint.enableLimit = limits;
    joint.lowerAngle = -0.55f;
    joint.upperAngle = 0.55f;
    return {mount, must(world.add_revolute(joint))};
}

void test_joints() {
    PhysicsWorld world;
    const auto pendulum = make_pendulum(world, true);
    auto& joint = joint_at(world, pendulum.joint);
    require(joint.IsMotorEnabled() && joint.IsLimitEnabled(), "motor and angular limits active");
    for (int i = 0; i < 360; ++i) {
        world.step();
        require(std::abs(joint.GetMotorTorque(world.inverse_step())) <= joint.GetMaxMotorTorque() + 1e-4,
                "measured torque respects the motor limit");
    }
    near(joint.GetJointAngle(), joint.GetUpperLimit(), 0.045, "upper joint limit reached");
    require((joint.GetAnchorA() - joint.GetAnchorB()).Length() < 0.01f, "anchors stay joined");
    joint.SetMotorSpeed(-1.6f);
    joint.SetMaxMotorTorque(21);
    run_ticks(world, 360);
    near(joint.GetJointAngle(), joint.GetLowerLimit(), 0.045, "lower joint limit reached");
    require(std::isfinite(joint.GetJointSpeed()), "joint speed available");
    require(std::abs(joint.GetMotorTorque(world.inverse_step())) > 0, "actual motor torque available");
    joint.EnableMotor(false);
    world.step();
    near(joint.GetMotorTorque(world.inverse_step()), 0, 1e-6, "disabled motor has zero actuator torque");

    PhysicsWorld other;
    auto external = make_box(other, b2_dynamicBody, {0, 0});
    b2RevoluteJointDef invalid;
    invalid.bodyA = &body_at(world, pendulum.mount);
    invalid.bodyB = &body_at(other, external);
    expect_error(world.add_revolute(invalid),
                 "Сустав требует два разных тела одного мира", "cross-world joint rejected");
    invalid.bodyB = joint.GetBodyB();
    invalid.enableLimit = true;
    invalid.lowerAngle = 1;
    invalid.upperAngle = 0;
    expect_error(world.add_revolute(invalid), "Некорректные параметры сустава", "inverted angular limits rejected");
    require(world.joint_count() == 1, "invalid definitions do not insert joints");
}

void test_platform() {
    PhysicsWorld world;
    const auto ground = make_box(world, b2_staticBody, {0, -0.5f}, {8, 0.2f});
    const auto platform = make_box(world, b2_kinematicBody, {-3.5f, 1.1f}, {2.1f, 0.20f});
    const auto cargo = make_box(world, b2_dynamicBody, {-3.9f, 1.76f}, {0.38f, 0.43f});
    body_at(world, platform).GetFixtureList()->SetFriction(0.6f);
    body_at(world, cargo).GetFixtureList()->SetFriction(0.6f);
    body_at(world, platform).SetLinearVelocity({1.6f, 0});
    run_ticks(world, 120);
    near(body_at(world, ground).GetPosition().x, 0, 1e-7, "ground stays static");
    require(body_at(world, platform).GetPosition().x > -2.5f, "platform moves");
    require(body_at(world, cargo).GetPosition().x > -3.1f, "platform carries the cargo");
}

void test_camera() {
    engine::graphics::Camera2D camera;
    const engine::graphics::Viewport view{300, 1400, 800};
    const auto center = camera.world_at({1000, 400}, view);
    near(center.x, 0, 1e-6, "viewport offset is applied");
    near(center.y, 2.45, 1e-6, "center projects to the center of the viewport");
    const engine::graphics::Point2 pixel{720, 210};
    const auto anchor = camera.world_at(pixel, view);
    camera.zoom_at(2, pixel, view);
    const auto after_zoom = camera.world_at(pixel, view);
    near(after_zoom.x, anchor.x, 1e-6, "wheel zoom is anchored horizontally");
    near(after_zoom.y, anchor.y, 1e-6, "wheel zoom is anchored vertically");
    camera.pan({35, -20}, view);
    const auto after_pan = camera.world_at({pixel.x + 35, pixel.y - 20}, view);
    near(after_pan.x, anchor.x, 1e-6, "drag tracks the world point horizontally");
    near(after_pan.y, anchor.y, 1e-6, "drag tracks the world point vertically");
}

struct Error {
    float position = 0;
    float angle = 0;
    float velocity = 0;
    float angular_velocity = 0;
    float motor_torque = 0;
};

void compare(const PhysicsWorld& first, const PhysicsWorld& second, Error& maximum) {
    for (BodyId id = 0; id < first.body_count(); ++id) {
        const auto& a = body_at(first, id);
        const auto& b = body_at(second, id);
        maximum.position = std::max(maximum.position, (a.GetPosition() - b.GetPosition()).Length());
        maximum.angle = std::max(maximum.angle, std::abs(a.GetAngle() - b.GetAngle()));
        maximum.velocity = std::max(maximum.velocity, (a.GetLinearVelocity() - b.GetLinearVelocity()).Length());
        maximum.angular_velocity = std::max(maximum.angular_velocity,
                                            std::abs(a.GetAngularVelocity() - b.GetAngularVelocity()));
    }
    for (JointId id = 0; id < first.joint_count(); ++id) {
        const float a = joint_at(first, id).GetMotorTorque(first.inverse_step());
        const float b = joint_at(second, id).GetMotorTorque(second.inverse_step());
        maximum.motor_torque = std::max(maximum.motor_torque, std::abs(a - b));
    }
}

BodyId add_stack(PhysicsWorld& world) {
    make_box(world, b2_staticBody, {0, -0.25f}, {10, 0.25f});
    for (int i = 0; i < 3; ++i) {
        make_box(world, b2_dynamicBody, {0.025f * i, 0.51f + i * 1.02f});
    }
    return make_box(world, b2_dynamicBody, {0.075f, 0.51f + 3 * 1.02f});
}

template <typename Commands>
Error replay(std::string_view label, PhysicsWorld& source, Commands commands, bool expect_contact) {
    auto restored = must(source.copy());
    auto sibling = must(source.copy());
    require(source.ticks() == restored->ticks(), "checkpoint restores tick index");
    Error initial;
    compare(source, *restored, initial);
    near(initial.position, 0, 1e-6, "saved position restored");
    near(initial.angle, 0, 1e-6, "saved angle restored");
    near(initial.velocity, 0, 1e-6, "saved velocity restored");
    near(initial.angular_velocity, 0, 1e-6, "saved angular velocity restored");
    const int original_contacts = source.contact_points().get_length();
    const int restored_contacts = restored->contact_points().get_length();
    if (expect_contact) {
        require(original_contacts > 0 && restored_contacts == 0, "contact cache is rebuilt on Step");
    }

    Error maximum;
    Error peer_error;
    Error first_tick;
    const int steps = static_cast<int>(std::lround(2 / source.settings().step_seconds));
    for (int i = 0; i < steps; ++i) {
        for (PhysicsWorld* world : {&source, restored.get(), sibling.get()}) {
            commands(*world, i);
            world->step();
        }
        compare(source, *restored, maximum);
        compare(*restored, *sibling, peer_error);
        if (i == 0) {
            first_tick = maximum;
        }
    }
    near(peer_error.position, 0, 1e-7, "identical checkpoint restores respond identically");
    near(peer_error.angle, 0, 1e-7, "identical checkpoint restores reproduce rotation");
    near(peer_error.velocity, 0, 1e-7, "identical checkpoint restores reproduce velocity");
    near(peer_error.angular_velocity, 0, 1e-7, "identical restores reproduce angular velocity");
    near(peer_error.motor_torque, 0, 1e-7, "identical restores reproduce motor torque");
    std::cout << std::scientific << std::setprecision(6) << label
              << " contact points " << original_contacts << " -> " << restored_contacts
              << ", first position error " << first_tick.position << " m"
              << ", max position/angle/speed/angular speed/motor torque "
              << maximum.position << " m / " << maximum.angle << " rad / "
              << maximum.velocity << " m/s / " << maximum.angular_velocity << " rad/s / "
              << maximum.motor_torque << " N*m"
              << ", peer position/angle error " << peer_error.position << " m / "
              << peer_error.angle << " rad\n";
    return maximum;
}

void test_independence() {
    Simulation simulation;
    must(simulation.initialize());
    const auto ground = simulation.platform_id();
    const auto torso = must(simulation.human().body_id(balance::model::BodyPartType::Torso));
    auto& world = simulation.world();
    require(world.body_count() == 13 && world.joint_count() == 11 && body_at(world, ground).GetType() == b2_kinematicBody &&
            body_at(world, torso).GetType() == b2_dynamicBody, "main scene has a floor and a human");
    const auto initial = body_at(world, torso).GetPosition();
    run_ticks(world, 240);
    const auto contacts = world.contact_points();
    require(contacts.get_length() > 0, "human touches the main scene floor");
    require(body_at(world, torso).GetPosition().y < initial.y, "torso falls toward the floor");

    const auto live_velocity = body_at(world, torso).GetLinearVelocity();
    auto left = must(world.copy());
    auto right = must(world.copy());
    near(body_at(*left, torso).GetPosition().x, body_at(*right, torso).GetPosition().x, 1e-7,
         "independent branches start at the same pose");
    auto control = must(world.copy());
    control->step();
    const float baseline = body_at(*control, torso).GetLinearVelocity().x;
    body_at(*left, torso).ApplyLinearImpulseToCenter({-12, 0}, true);
    body_at(*right, torso).ApplyLinearImpulseToCenter({12, 0}, true);
    left->step();
    right->step();
    require(body_at(*left, torso).GetLinearVelocity().x < baseline &&
            body_at(*right, torso).GetLinearVelocity().x > baseline,
            "independent worlds respond to different commands");
    require(world.ticks() == 240, "branches do not advance the main world");
    near((body_at(world, torso).GetLinearVelocity() - live_velocity).Length(), 0, 1e-7,
         "branch inputs leave the live body untouched");

    must(simulation.restart());
    run_ticks(*control, 12);
    require(control->ticks() == 253 && body_at(*control, torso).GetPosition().IsValid() &&
            control->contact_points().get_length() > 0, "copy survives destruction of source world");
    require(simulation.world().ticks() == 0, "restart resets physical time");
    const auto rebuilt = must(simulation.human().body_id(balance::model::BodyPartType::Torso));
    near(body_at(simulation.world(), rebuilt).GetPosition().y, initial.y, 1e-6, "restart rebuilds the scene");
}

using Part = balance::model::BodyPartType;
using Axis = balance::model::JointType;


void test_skeleton() {
    Simulation simulation;
    must(simulation.initialize());
    const auto& human = simulation.human();
    const auto& graph = human.graph();
    require(graph.get_vertex_count() == 12 && graph.get_edge_count() == 11 && graph.is_tree(),
            "connected acyclic anatomy");
    auto path = must(graph.find_path(Part::Torso, Part::LeftFoot));
    require(path.get_length() == 4 && path.at_unchecked(0) == Part::Torso && path.at_unchecked(1) == Part::LeftThigh &&
            path.at_unchecked(2) == Part::LeftShin && path.at_unchecked(3) == Part::LeftFoot, "left leg chain");
    require(must(graph.get_degree(Part::Torso)) == 5, "torso branches");
    const auto& vertices = graph.get_vertices();
    mutable_array_sequence<JointId> seen;
    for (int i = 0; i < vertices.get_length(); ++i) {
        auto neighbors = must(graph.get_neighbors(vertices.at_unchecked(i)));
        for (int j = 0; j < neighbors.get_length(); ++j) {
            const auto& edge = neighbors.at_unchecked(j).weight;
            if (edge.parent != vertices.at_unchecked(i)) continue;
            const auto id = must(human.joint_id(edge.type));
            auto& joint = joint_at(simulation.world(), id);
            require(must(graph.get_edge_weight(edge.child, edge.parent)).type == edge.type, "undirected identity");
            require(joint.GetBodyA() == &body_at(simulation.world(), must(human.body_id(edge.parent))) &&
                    joint.GetBodyB() == &body_at(simulation.world(), must(human.body_id(edge.child))), "joint orientation");
            require(!joint.IsMotorEnabled() && joint.IsLimitEnabled() && !joint.GetCollideConnected(),
                    "passive constrained joint");
            near((joint.GetAnchorA() - joint.GetAnchorB()).Length(), 0, 1e-6, "coincident anchors");
            require(joint.GetJointAngle() >= edge.lower && joint.GetJointAngle() <= edge.upper, "initial limits");
            near(joint.GetMaxMotorTorque(), edge.torque, 0, "torque cap");
            for (int k = 0; k < seen.get_length(); ++k) require(seen.at_unchecked(k) != id, "unique joints");
            seen.append(id);
        }
    }
    require(seen.get_length() == 11, "one joint per edge");
    for (auto knee : {Axis::LeftKnee, Axis::RightKnee}) {
        auto& joint = joint_at(simulation.world(), must(human.joint_id(knee)));
        require(joint.GetJointAngle() < 0 && joint.GetUpperLimit() == 0, "negative knee flexion");
    }
    for (auto elbow : {Axis::LeftElbow, Axis::RightElbow}) {
        auto& joint = joint_at(simulation.world(), must(human.joint_id(elbow)));
        require(joint.GetJointAngle() > 0 && joint.GetLowerLimit() == 0, "positive elbow flexion");
    }
}

void test_human() {
    Simulation simulation;
    must(simulation.initialize());
    const auto& person = simulation.human();
    const auto& vertices = person.graph().get_vertices();
    double total = 0;
    for (int i = 0; i < vertices.get_length(); ++i) {
        const auto type = vertices.at_unchecked(i);
        const auto& part = *must(person.part(type));
        const auto& body = body_at(simulation.world(), must(person.body_id(type)));
        require(body.GetMass() > 0 && body.GetInertia() > 0 && part.width > 0 && part.height > 0 &&
                body.GetPosition().IsValid() && body.GetWorldCenter().IsValid() &&
                body.GetLinearVelocity().Length() == 0 && body.GetAngularVelocity() == 0, "valid initial body");
        near(body.GetMass(), part.mass, 1e-5, "shape mass");
        total += body.GetMass();
        const auto* fixture = body.GetFixtureList();
        require(fixture->GetFilterData().groupIndex < 0 && !fixture->GetNext(), "one filtered shape");
        require(type == Part::Head ? fixture->GetType() == b2Shape::e_circle :
                fixture->GetType() == b2Shape::e_polygon &&
                static_cast<const b2PolygonShape*>(fixture->GetShape())->m_count == 4, "simple shapes");
        const float gap = fixture->GetAABB(0).lowerBound.y - b2_polygonRadius;
        require(gap >= -1e-5, "clear of platform");
        if (type == Part::LeftFoot || type == Part::RightFoot) require(gap < 0.001f, "soles on floor");
    }
    near(total, 75, 1e-4, "total mass");
}

void test_passive() {
    Simulation simulation;
    must(simulation.initialize());
    auto& world = simulation.world();
    const auto& human = simulation.human();
    const auto& head = body_at(world, must(human.body_id(Part::Head)));
    const auto initial = head.GetPosition();
    bool left = false, right = false, other = false;
    float gap = 0, violation = 0;
    for (int i = 0; i < 480; ++i) {
        world.step();
        for (auto* contact = world.native().GetContactList(); contact; contact = contact->GetNext()) {
            if (!contact->IsTouching()) continue;
            const auto* a = contact->GetFixtureA()->GetBody();
            const auto* b = contact->GetFixtureB()->GetBody();
            const auto* floor = &body_at(world, simulation.platform_id());
            require(a == floor || b == floor, "no self collision");
            const auto* touching = a == floor ? b : a;
            if (touching == &body_at(world, must(human.body_id(Part::LeftFoot)))) left = true;
            else if (touching == &body_at(world, must(human.body_id(Part::RightFoot)))) right = true;
            else other = true;
        }
        for (JointId j = 0; j < world.joint_count(); ++j) {
            const auto& joint = joint_at(world, j);
            const float angle = joint.GetJointAngle();
            require(std::isfinite(angle) && joint.GetAnchorB().IsValid(), "finite joint");
            gap = std::max(gap, (joint.GetAnchorA() - joint.GetAnchorB()).Length());
            violation = std::max({violation, angle - joint.GetUpperLimit(), joint.GetLowerLimit() - angle});
        }
    }
    std::cout << "max gap " << gap << " m, limit excess " << violation << " rad, head height "
              << head.GetPosition().y << std::endl;
    require(left && right && other && head.GetPosition().y < initial.y / 2, "passive fall and floor contacts");
    require(gap < 0.01f && violation < 0.09f, "bounded solver error");
    PhysicsWorld free;
    const auto crate = make_box(free, b2_dynamicBody, {0, -0.046f}, {0.5f, 0.05f});
    auto person = must(balance::model::Human::create(free));
    free.step();
    const auto contacts = free.contact_points();
    require(contacts.get_length() > 0 && (contacts.at_unchecked(0).body_a == &body_at(free, crate) ||
            contacts.at_unchecked(0).body_b == &body_at(free, crate)), "external object contacts");
    const auto torso = must(person.body_id(Part::Torso));
    const auto thigh = must(person.body_id(Part::LeftThigh));
    auto control = must(free.copy());
    body_at(free, torso).ApplyLinearImpulseToCenter({10, 0}, true);
    free.step();
    control->step();
    require(body_at(free, thigh).GetLinearVelocity().x > body_at(*control, thigh).GetLinearVelocity().x + 0.01f,
            "torso impulse reaches thigh");
}

void test_human_replay() {
    auto settings = Simulation::default_settings();
    settings.warm_starting = true;
    Simulation simulation;
    must(simulation.initialize(settings));
    auto& world = simulation.world();
    const auto& human = simulation.human();
    const auto elbow = must(human.joint_id(Axis::LeftElbow));
    auto& motor = joint_at(world, elbow);

    motor.EnableMotor(true);
    motor.SetMotorSpeed(1.5f);
    motor.SetMaxMotorTorque(12);
    run_ticks(world, 12);
    require(motor.GetJointSpeed() > 0 && std::abs(motor.GetMotorTorque(world.inverse_step())) > 0 &&
            std::abs(motor.GetMotorTorque(world.inverse_step())) <= 12.001f, "manual elbow motor");
    auto copy = must(world.copy());
    require(copy->body_count() == 13 && copy->joint_count() == 11 && copy->ticks() == 12, "human snapshot topology");
    for (BodyId i = 0; i < world.body_count(); ++i) {
        const auto& a = body_at(world, i);
        const auto& b = body_at(*copy, i);
        near(a.GetMass(), b.GetMass(), 1e-6, "snapshot mass");
        near(a.GetInertia(), b.GetInertia(), 1e-6, "snapshot inertia");
        const auto* first = a.GetFixtureList();
        const auto* second = b.GetFixtureList();
        const auto filters = first->GetFilterData();
        const auto other = second->GetFilterData();
        require(filters.groupIndex == other.groupIndex && filters.categoryBits == other.categoryBits &&
                filters.maskBits == other.maskBits && first->GetType() == second->GetType(), "filters and shapes");
        near(first->GetShape()->m_radius, second->GetShape()->m_radius, 0, "shape radius");
        if (first->GetType() == b2Shape::e_polygon) {
            const auto* x = static_cast<const b2PolygonShape*>(first->GetShape());
            const auto* y = static_cast<const b2PolygonShape*>(second->GetShape());
            require(x->m_count == y->m_count, "polygon size");
            for (int k = 0; k < x->m_count; ++k) {
                near((x->m_vertices[k] - y->m_vertices[k]).Length(), 0, 0, "polygon vertices");
            }
        }
    }
    for (JointId i = 0; i < world.joint_count(); ++i) {
        auto& a = joint_at(world, i);
        auto& b = joint_at(*copy, i);
        for (BodyId id = 0; id < world.body_count(); ++id) {
            require((a.GetBodyA() == &body_at(world, id)) == (b.GetBodyA() == &body_at(*copy, id)) &&
                    (a.GetBodyB() == &body_at(world, id)) == (b.GetBodyB() == &body_at(*copy, id)), "joint endpoints");
        }
        require(a.GetLowerLimit() == b.GetLowerLimit() && a.GetUpperLimit() == b.GetUpperLimit() &&
                a.GetReferenceAngle() == b.GetReferenceAngle() && a.IsLimitEnabled() == b.IsLimitEnabled() &&
                a.IsMotorEnabled() == b.IsMotorEnabled() && a.GetMotorSpeed() == b.GetMotorSpeed() &&
                a.GetMaxMotorTorque() == b.GetMaxMotorTorque(), "restored joint settings");
    }
    joint_at(*copy, elbow).EnableMotor(false);
    require(motor.IsMotorEnabled(), "motor independence");
    replay("human", world, [](PhysicsWorld&, int) {}, true);

    settings.warm_starting = false;
    Simulation cold;
    must(cold.initialize(settings));
    auto& cold_motor = joint_at(cold.world(), must(cold.human().joint_id(Axis::LeftElbow)));
    cold_motor.EnableMotor(true);
    cold_motor.SetMotorSpeed(1.5f);
    cold_motor.SetMaxMotorTorque(12);
    run_ticks(cold.world(), 12);
    replay("human without warm starting", cold.world(), [](PhysicsWorld&, int) {}, true);
}


void test_analysis() {
    using balance::control::BalanceAnalyzer;
    Simulation sim;
    must(sim.initialize());
    auto& world = sim.world();
    const auto& human = sim.human();
    const auto platform = sim.platform_id();
    PhysicsWorld empty;
    expect_error(BalanceAnalyzer::analyze(empty, human, platform), "Неизвестное тело", "foreign world");
    auto start = must(BalanceAnalyzer::analyze(world, human, platform));
    require(!start.supported() && !start.fallen && start.center.y > 0.8f, "no invented initial contacts");
    run_ticks(world, 4);
    auto standing = must(BalanceAnalyzer::analyze(world, human, platform));
    require(standing.contacts.get_length() >= 2 && standing.left < -0.2f && standing.right > 0.2f &&
            standing.margin > 0.2f && standing.left_foot_contact && standing.right_foot_contact &&
            standing.com_height > 0.7f && !standing.fallen, "support from floor contacts");
    near(standing.center_projection.x, standing.center.x, 1e-5, "vertical CoM projection on flat platform");
    near(standing.center_projection.y, 0.0, 1e-5, "flat platform projection height");
    must(sim.push(15));
    auto moving = must(BalanceAnalyzer::analyze(world, human, platform));
    near(moving.velocity.x - standing.velocity.x, 15.0 / 75, 1e-6, "mass-weighted velocity");
    near((moving.center - standing.center).Length(), 0, 1e-7, "impulse does not move center directly");
    require(moving.xcom_x > moving.center.x + 0.05f && moving.xcom_margin < moving.margin,
            "XCoM shifts ahead in push direction");
    run_ticks(world, 480);
    require(must(BalanceAnalyzer::analyze(world, human, platform)).fallen, "fallen torso detected");
}

void test_motor() {
    using balance::control::JointController;
    PhysicsWorld world;
    must(world.set_gravity({0, 0}));
    auto link = make_pendulum(world, true);
    auto& joint = joint_at(world, link.joint);
    const float limit = joint.GetMaxMotorTorque();
    for (int i = 0; i < 120; ++i) {
        JointController::drive(joint, 4.f);
        world.step();
        require(joint.IsMotorEnabled() && std::abs(joint.GetMotorSpeed()) <= 5.f &&
                std::abs(joint.GetMotorTorque(world.inverse_step())) <= limit + 1e-4f, "motor limits");
    }
    near(joint.GetJointAngle(), joint.GetUpperLimit(), 0.02, "unreachable target clamped");
}

void test_actions() {
    using namespace balance::control;
    Simulation sim;
    must(sim.initialize());
    auto& world = sim.world();
    const auto& human = sim.human();
    auto perform = [&](Action action, int ticks) {
        for (int i = 0; i < ticks; ++i) {
            must(JointController::apply(world, human, action));
            world.step();
        }
        return must(BalanceAnalyzer::analyze(world, human, sim.platform_id()));
    };
    auto standing = perform(Action::Stand, 600);
    std::cout << "standing " << standing.center.x << " " << standing.center.y << " "
              << standing.torso_angle << " " << standing.margin << std::endl;
    require(standing.supported() && !standing.fallen && standing.margin > 0.1f, "motorized stance");
    const auto knee = must(human.joint_id(Axis::LeftKnee));
    auto squat = perform(Action::Squat, 40);
    require(squat.center.y < standing.center.y && joint_at(world, knee).GetJointAngle() < -0.3f,
            "squat bends legs and lowers center");
    for (JointId i = 0; i < world.joint_count(); ++i) require(joint_at(world, i).IsMotorEnabled(), "active joints");
}

void test_prediction() {
    using namespace balance::control;
    Simulation sim;
    must(sim.initialize());
    const auto& human = sim.human();
    auto& world = sim.world();
    for (int i = 0; i < 60; ++i) {
        must(JointController::apply(world, human, Action::Stand));
        world.step();
    }
    must(sim.push(18));
    const auto before = must(world.copy());
    const auto lean = must(Predictor::predict(world, human, sim.platform_id(), Action::LeanLeft));
    const auto stand = must(Predictor::predict(world, human, sim.platform_id(), Action::Stand));
    const auto repeat = must(Predictor::predict(world, human, sim.platform_id(), Action::LeanLeft));
    near((lean.center - repeat.center).Length(), 0, 1e-6, "identical forecasts");
    require(std::abs(lean.torso_angle - stand.torso_angle) > 0.02f, "distinct action forecasts");
    Error drift;
    compare(world, *before, drift);
    require(drift.position < 1e-6 && drift.velocity < 1e-6 && world.ticks() == 60, "prediction leaves state intact");
    for (int i = 0; i < Predictor::horizon; ++i) {
        must(JointController::apply(world, human, Action::LeanLeft));
        world.step();
    }
    auto actual = must(BalanceAnalyzer::analyze(world, human, sim.platform_id()));
    std::cout << "forecast center error " << (lean.center - actual.center).Length() << " m\n";
    require((lean.center - actual.center).Length() < 0.01f, "short contact prediction agrees with execution");
}

void test_simulation() {
    for (int fps : {30, 60, 144}) {
        Simulation simulation;
        must(simulation.initialize());
        simulation.set_running(true);
        for (int frame = 0; frame < fps; ++frame) {
            must(simulation.advance(1.0 / fps));
        }
        require(simulation.world().ticks() == 120, "different frame cadences produce 120 ticks per second");
        must(simulation.advance(3.0));
        require(simulation.world().ticks() == 128, "catch-up work is bounded");
        expect_error(simulation.advance(NAN),
                     "Время кадра должно быть конечным и неотрицательным", "nonfinite elapsed time");
        expect_error(simulation.advance(-0.01),
                     "Время кадра должно быть конечным и неотрицательным", "negative elapsed time");
        require(simulation.world().ticks() == 128, "nonfinite elapsed time ignored");
    }

    Simulation simulation;
    expect_error(simulation.initialize({.step_seconds = -1}), "Недопустимый шаг физики", "invalid initial step");
    expect_error(simulation.advance(0), "Симуляция не инициализирована", "step before initialization");
    must(simulation.initialize());
    const double dt = simulation.world().settings().step_seconds;
    must(simulation.advance(dt));
    require(simulation.world().ticks() == 0, "paused time");
    must(simulation.step());
    require(simulation.world().ticks() == 1, "single step");
    expect_error(simulation.initialize({.step_seconds = 0}), "Недопустимый шаг физики", "invalid reset");
    require(simulation.world().ticks() == 1, "failed reset preserves the live world");
    must(simulation.initialize({.step_seconds = 0.02}));
    simulation.set_running(true);
    must(simulation.advance(0.01));
    require(simulation.world().ticks() == 0, "fractional step");
    must(simulation.advance(0.02));
    near(simulation.world().time(), 0.02, 1e-12, "one clock for world and accumulator");
    must(simulation.restart());
    require(!simulation.running() && simulation.world().ticks() == 0, "paused after restart");
    simulation.set_running(true);
    must(simulation.advance(0.01));
    require(simulation.world().ticks() == 0, "restart clears the accumulated fraction");
}

void test_effects() {
    Simulation sim;
    expect_error(sim.push(4), "Симуляция не инициализирована", "no world");
    must(sim.initialize());
    expect_error(sim.push(NAN), "Некорректный импульс", "invalid push");
    must(sim.push(12));
    must(sim.push(-3));
    near(sim.state().velocity.x, 9.0 / 75, 1e-6, "successive impulses add");
    require(sim.world().ticks() == 0, "push does not advance paused time");
    must(sim.step());
    must(sim.restart());
    near(sim.state().velocity.Length(), 0, 0, "restart clears impulses");
    using balance::control::Action;
    require(sim.action() == Action::Stand, "restart clears previous action");
    must(sim.step());
    must(sim.push(-20));
    must(sim.step());
    require(sim.action() != Action::Stand, "push triggers a decision before the next scheduled interval");

    PhysicsWorld free;
    auto& box = body_at(free, make_box(free, b2_dynamicBody, {0, 0}));
    box.ApplyLinearImpulse({1, 0}, {0, 0.5f}, true);
    box.ApplyAngularImpulse(1.f, true);
    free.step();
    near(box.GetAngularVelocity(), 0.5f / box.GetInertia(), 1e-5, "off-center and angular impulses combine");
    near(box.GetLinearVelocity().x, 1.f / box.GetMass(), 1e-5, "linear impulse applied once");
}

void test_recovery() {
    using namespace balance::control;
    Simulation sim;
    must(sim.initialize());
    for (int i = 0; i < 1200; ++i) {
        must(sim.step());
        require(!sim.state().fallen && sim.state().supported() && sim.state().margin > 0.2f,
                "ten seconds of uninterrupted balance");
    }
    for (float impulse : {-20.f, 20.f}) {
        must(sim.restart());
        Simulation fixed;
        must(fixed.initialize());
        // Обе симуляции получают одинаковую историю контактов до момента толчка.
        for (int i = 0; i < 120; ++i) {
            must(sim.step());
            must(fixed.step());
        }
        must(sim.push(impulse));
        must(fixed.push(impulse));
        int last_unstable = 0;
        float min_margin = 1, max_speed = 0, fixed_speed = 0;
        bool reacted = false;
        for (int i = 1; i <= 480; ++i) {
            must(sim.step());
            must(JointController::apply(fixed.world(), fixed.human(), Action::Stand));
            fixed.world().step();
            const auto& b = sim.state();
            require(!b.fallen && b.center.IsValid() && b.velocity.IsValid(), "moderate impulse recovery");
            if (sim.action() != Action::Stand) reacted = true;
            min_margin = std::min(min_margin, b.margin);
            if (!b.supported() || b.margin < 0.1f || std::abs(b.velocity.x) > 0.05f ||
                std::abs(b.torso_angle) > 0.05f) last_unstable = i;
            if (i > 360) {
                max_speed = std::max(max_speed, std::abs(b.velocity.x));
                const auto reference = must(BalanceAnalyzer::analyze(fixed.world(), fixed.human(), fixed.platform_id()));
                fixed_speed = std::max(fixed_speed, std::abs(reference.velocity.x));
            }
        }
        std::cout << "impulse " << impulse << ", min margin " << min_margin
                  << ", settled by " << (last_unstable + 1) / 120.0
                  << " s, final second max |vx| " << max_speed << ", fixed " << fixed_speed << '\n';
        require(reacted && last_unstable < 360 && sim.state().margin > 0.2f, "sustained recovery");
        require(max_speed < fixed_speed, "prediction reduces residual sway");
    }
    must(sim.push(100));
    for (int i = 0; i < 360; ++i) must(sim.step());
    require(sim.state().fallen, "strong impulse can cause a real fall");
    for (int i = 0; i < sim.world().joint_count(); ++i)
        require(!joint_at(sim.world(), i).IsMotorEnabled(), "motors off after fall");
}

void test_platform_tilt() {
    using namespace balance::control;
    Simulation sim;
    expect_error(sim.set_platform_angle(0.1f), "Симуляция не инициализирована", "tilt before init");
    must(sim.initialize());
    expect_error(sim.set_platform_angle(NAN), "Некорректный угол платформы", "NaN tilt rejected");
    expect_error(sim.set_platform_angle(Simulation::max_platform_angle + 0.05f),
                 "Угол платформы выходит за допустимые пределы", "excess tilt rejected");

    for (float target_deg : {8.f, -8.f}) {
        must(sim.restart());
        near(sim.platform_angle(), 0.0, 1e-6, "restart resets platform angle");
        near(sim.target_platform_angle(), 0.0, 1e-6, "restart resets platform target");
        for (int i = 0; i < 60; ++i) must(sim.step());
        const float target = target_deg * b2_pi / 180.f;
        must(sim.set_platform_angle(target));
        near(sim.target_platform_angle(), target, 1e-6, "target angle recorded");
        bool settled_double_support = false;
        float max_settled_angle = 0.f;
        for (int i = 0; i < 420; ++i) {
            must(sim.step());
            require(!sim.state().fallen, "human stays upright on tilted platform");
            if (i >= 300) {
                const auto& st = sim.state();
                max_settled_angle = std::max(max_settled_angle, std::abs(st.torso_angle));
                if (st.left_foot_contact && st.right_foot_contact && st.margin > 0.15f) {
                    settled_double_support = true;
                }
            }
        }
        near(sim.platform_angle(), target, 0.01, "platform reached target angle");
        const auto& s = sim.state();
        const auto& platform = body_at(sim.world(), sim.platform_id());
        const auto& left_foot = body_at(sim.world(), must(sim.human().body_id(Part::LeftFoot)));
        const auto& right_foot = body_at(sim.world(), must(sim.human().body_id(Part::RightFoot)));
        const float lf_clearance = platform.GetLocalPoint(left_foot.GetWorldPoint({0.f, -0.035f})).y
                                   - Simulation::platform_half_height - 2.f * b2_polygonRadius;
        const float rf_clearance = platform.GetLocalPoint(right_foot.GetWorldPoint({0.f, -0.035f})).y
                                   - Simulation::platform_half_height - 2.f * b2_polygonRadius;
        require(s.supported() && settled_double_support && max_settled_angle < 0.08f &&
                lf_clearance < 0.01f && rf_clearance < 0.01f && s.com_height > 0.6f,
                "valid support on tilted platform");
        const b2Vec2 proj_local = platform.GetLocalPoint(s.center_projection);
        near(proj_local.y, Simulation::platform_half_height, 1e-4, "projection lies on tilted top face");
        const float slope = std::tan(sim.platform_angle());
        near((s.support_right.y - s.support_left.y) - slope * (s.support_right.x - s.support_left.x),
             0.0, 0.02, "support endpoints follow tilted surface");
        std::cout << "tilt " << target_deg << " deg: angle " << (sim.platform_angle() * 180.f / b2_pi)
                  << " deg, margin " << s.margin << " m, xcom_margin " << s.xcom_margin << " m\n";
    }

    must(sim.push(100.f));
    for (int i = 0; i < 360; ++i) must(sim.step());
    require(sim.state().fallen, "fall detected on tilted platform");
}

void test_expanded_actions() {
    using namespace balance::control;
    constexpr auto& actions = JointController::all_actions;
    require(actions.size() == 13, "thirteen actions registered");
    for (std::size_t i = 0; i < actions.size(); ++i) {
        for (std::size_t j = i + 1; j < actions.size(); ++j) {
            require(actions[i] != actions[j], "unique actions in list");
        }
    }

    Simulation sim;
    must(sim.initialize());
    auto& world = sim.world();
    const auto& human = sim.human();
    auto settle = [&](Action action, int ticks) {
        for (int i = 0; i < ticks; ++i) {
            must(JointController::apply(world, human, action));
            world.step();
        }
        return must(BalanceAnalyzer::analyze(world, human, sim.platform_id()));
    };

    const auto stand = settle(Action::Stand, 120);
    const auto squat = settle(Action::Squat, 90);
    const auto deep = settle(Action::DeepSquat, 120);
    require(deep.center.y < squat.center.y - 0.03f && squat.center.y < stand.center.y - 0.01f,
            "deep squat lowers CoM below squat");

    auto check_limits = [&](Action action) {
        must(sim.restart());
        auto& w = sim.world();
        const auto& h = sim.human();
        for (int i = 0; i < 40; ++i) {
            must(JointController::apply(w, h, action));
            w.step();
        }
        for (JointId j = 0; j < w.joint_count(); ++j) {
            const auto& joint = joint_at(w, j);
            const float angle = joint.GetJointAngle();
            require(std::isfinite(angle) && angle >= joint.GetLowerLimit() - 0.06f &&
                    angle <= joint.GetUpperLimit() + 0.06f, "action stays within joint limits");
        }
        return must(BalanceAnalyzer::analyze(w, h, sim.platform_id()));
    };

    const auto slope_l = check_limits(Action::SlopeLeft);
    const auto slope_r = check_limits(Action::SlopeRight);
    const auto counter_l = check_limits(Action::CounterLeft);
    const auto counter_r = check_limits(Action::CounterRight);
    require(std::abs(slope_l.center.x - slope_r.center.x) > 0.02f, "slope actions are asymmetric");
    require(std::abs(counter_l.torso_angle - counter_r.torso_angle) > 0.05f, "counter actions oppose each other");
}

void test_double_push() {
    using namespace balance::control;
    Simulation sim;
    must(sim.initialize());
    Simulation fixed;
    must(fixed.initialize());
    for (int i = 0; i < 120; ++i) {
        must(sim.step());
        must(fixed.step());
    }
    must(sim.push(20.f));
    must(fixed.push(20.f));
    int defensive_ticks = 0;
    for (int i = 1; i <= 18; ++i) {
        must(sim.step());
        if (sim.action() != Action::Stand) ++defensive_ticks;
        must(JointController::apply(fixed.world(), fixed.human(), Action::Stand));
        fixed.world().step();
    }
    must(sim.push(15.f));
    must(fixed.push(15.f));
    float max_angle = 0.f;
    float fixed_max_angle = 0.f;
    float max_final_vx = 0.f;
    float fixed_final_vx = 0.f;
    int sim_survived = 0;
    int fixed_survived = 0;
    bool fixed_fallen = false;
    for (int i = 1; i <= 480; ++i) {
        must(sim.step());
        if (sim.action() != Action::Stand) ++defensive_ticks;
        must(JointController::apply(fixed.world(), fixed.human(), Action::Stand));
        fixed.world().step();
        const auto& b = sim.state();
        const auto ref = must(BalanceAnalyzer::analyze(fixed.world(), fixed.human(), fixed.platform_id()));
        if (!b.fallen) ++sim_survived;
        fixed_fallen |= ref.fallen;
        if (!fixed_fallen) ++fixed_survived;
        max_angle = std::max(max_angle, std::abs(b.torso_angle));
        fixed_max_angle = std::max(fixed_max_angle, std::abs(ref.torso_angle));
        if (i > 360) {
            max_final_vx = std::max(max_final_vx, std::abs(b.velocity.x));
            fixed_final_vx = std::max(fixed_final_vx, std::abs(ref.velocity.x));
        }
    }
    std::cout << "double push (+20 then +15 N*s): defensive ticks " << defensive_ticks
              << ", sim fallen=" << sim.state().fallen << " survived=" << sim_survived
              << " max|ang|=" << max_angle << " final|vx|=" << max_final_vx
              << " | fixed fallen=" << fixed_fallen << " survived=" << fixed_survived
              << " max|ang|=" << fixed_max_angle << " final|vx|=" << fixed_final_vx << '\n';
    require(defensive_ticks > 0, "controller actively responds to double push");
    const bool clearly_better =
        (!sim.state().fallen && fixed_fallen) ||
        sim_survived > fixed_survived ||
        (!sim.state().fallen && !fixed_fallen && (max_final_vx < fixed_final_vx || max_angle < fixed_max_angle));
    require(clearly_better, "controller outperforms static stand on double push");
}

void test_search_depth() {
    using namespace balance::control;
    Simulation sim;
    must(sim.initialize());
    expect_error(sim.set_search_depth(0), "Глубина поиска должна быть от 1 до 3", "zero search depth");
    expect_error(sim.set_search_depth(4), "Глубина поиска должна быть от 1 до 3", "excess search depth");
    expect_error(BalanceController::choose(sim.world(), sim.human(), sim.platform_id(), Action::Stand, 0.f,
                                           {.max_depth = 0}), "Глубина поиска должна быть не меньше 1", "bad depth");
    expect_error(BalanceController::choose(sim.world(), sim.human(), sim.platform_id(), Action::Stand, 0.f,
                                           {.step_ticks = 0}), "Длина шага поиска должна быть положительной", "bad ticks");
    expect_error(BalanceController::choose(sim.world(), sim.human(), sim.platform_id(), Action::Stand, 0.f,
                                           {.beam_width = 0}), "Ширина луча поиска должна быть положительной", "bad beam");

    for (int i = 0; i < 60; ++i) must(sim.step());
    must(sim.push(20.f));
    const auto snapshot = must(sim.world().copy());
    const SearchConfig cfg{};
    const auto first = must(BalanceController::choose(
        sim.world(), sim.human(), sim.platform_id(), sim.action(), sim.target_platform_angle(), cfg));
    const auto second = must(BalanceController::choose(
        sim.world(), sim.human(), sim.platform_id(), sim.action(), sim.target_platform_angle(), cfg));
    std::cout << "search depth=" << cfg.max_depth << " step_ticks=" << cfg.step_ticks
              << " beam=" << cfg.beam_width << ": nodes " << first.evaluated_nodes
              << ", elapsed " << first.elapsed_ms << " ms, best_cost " << first.best_cost << '\n';
    require(cfg.step_ticks == 18 && first.evaluated_nodes > static_cast<int>(JointController::all_actions.size()),
            "multi-step search expands beyond depth 1");
    require(first.action == second.action && first.evaluated_nodes == second.evaluated_nodes &&
            std::abs(first.best_cost - second.best_cost) < 1e-6f, "deterministic search");
    Error drift;
    compare(sim.world(), *snapshot, drift);
    require(drift.position < 1e-6 && drift.velocity < 1e-6, "search does not mutate source world");

    // Смена глубины сбрасывает таймер пересмотра решения.
    must(sim.step());
    const int nodes_before = sim.last_decision().evaluated_nodes;
    must(sim.set_search_depth(1));
    must(sim.step());
    require(sim.last_decision().evaluated_nodes == static_cast<int>(JointController::all_actions.size()) &&
            sim.last_decision().evaluated_nodes < nodes_before, "depth change triggers immediate replan");

    // Survival fallback: при падении всех ветвей на глубине 1 выбирается максимально долго выживающее действие.
    must(sim.restart());
    for (int i = 0; i < 60; ++i) must(sim.step());
    must(sim.push(120.f));
    const SearchConfig critical{.max_depth = 1, .step_ticks = 90, .beam_width = 3};
    Action expected_action = Action::Stand;
    int expected_survived = -1;
    float expected_angle = 0.f;
    float expected_height = 0.f;
    for (Action action : JointController::all_actions) {
        const auto roll = must(Predictor::rollout(
            sim.world(), sim.human(), sim.platform_id(), action, critical.step_ticks, sim.target_platform_angle()));
        require(roll.state.fallen, "all branches fall in critical fallback test");
        const float abs_angle = std::abs(roll.state.torso_angle);
        if (expected_survived < 0 ||
            roll.survived_ticks > expected_survived ||
            (roll.survived_ticks == expected_survived && abs_angle < expected_angle) ||
            (roll.survived_ticks == expected_survived && abs_angle == expected_angle &&
             roll.state.com_height > expected_height)) {
            expected_action = action;
            expected_survived = roll.survived_ticks;
            expected_angle = abs_angle;
            expected_height = roll.state.com_height;
        }
    }
    const auto fallback = must(BalanceController::choose(
        sim.world(), sim.human(), sim.platform_id(), sim.action(), sim.target_platform_angle(), critical));
    std::cout << "survival fallback: action=" << static_cast<int>(fallback.action)
              << ", survived_ticks=" << expected_survived
              << ", torso_angle=" << expected_angle
              << ", nodes=" << fallback.evaluated_nodes << '\n';
    require(fallback.action == expected_action, "fallback selects longest-surviving action");
}

void test_replay() {
    const WorldSettings reference{.step_seconds = 1.0 / 60.0};
    auto free_owner = must(PhysicsWorld::create(reference));
    auto& free = *free_owner;
    const auto free_body = make_box(free, b2_dynamicBody, {0, 3});
    run_ticks(free, 12);
    const auto free_error = replay("free", free, [free_body](PhysicsWorld& world, int step) {
        body_at(world, free_body).ApplyForceToCenter({0.7f, 0}, true);
        if (step == 12) {
            body_at(world, free_body).ApplyTorque(1.1f, true);
        }
    }, false);
    near(free_error.position, 0, 1e-6, "free motion reproduces reference");

    auto pendulum_owner = must(PhysicsWorld::create(reference));
    auto& pendulum = *pendulum_owner;
    const auto motor = make_pendulum(pendulum, false).joint;
    run_ticks(pendulum, 35);
    const auto motor_error = replay("motor", pendulum, [motor](PhysicsWorld& world, int step) {
        joint_at(world, motor).SetMotorSpeed(step < 40 ? 1.6f : -0.8f);
    }, false);
    require(motor_error.position < 0.03f, "isolated motor joint replay stays close to reference");

    for (bool warm : {true, false}) {
        auto stack_owner = must(PhysicsWorld::create(reference));
        auto& stack = *stack_owner;
        stack.set_warm_starting(warm);
        const auto top = add_stack(stack);
        run_ticks(stack, 90);
        replay(warm ? "stack warm" : "stack cold", stack, [top](PhysicsWorld& world, int step) {
            if (step < 20) {
                body_at(world, top).ApplyForceToCenter({1.4f, 0.0f}, true);
            }
        }, true);
    }

    auto coupled_owner = must(PhysicsWorld::create(reference));
    auto& coupled = *coupled_owner;
    add_stack(coupled);
    auto mount = make_box(coupled, b2_staticBody, {-1.05f, 4.0f}, {0.15f, 0.15f});
    auto link = make_box(coupled, b2_dynamicBody, {-1.05f, 3.40f}, {0.27f, 0.60f});
    b2RevoluteJointDef joint;
    joint.Initialize(&body_at(coupled, mount), &body_at(coupled, link), {-1.05f, 4.0f});
    joint.enableMotor = true;
    joint.motorSpeed = 0.7f;
    joint.maxMotorTorque = 1.4f;
    const auto coupled_motor = must(coupled.add_revolute(joint));
    run_ticks(coupled, 65);
    replay("motor with contacts", coupled, [coupled_motor](PhysicsWorld& world, int step) {
        joint_at(world, coupled_motor).SetMotorSpeed(step < 60 ? 0.7f : -0.7f);
    }, true);

    PhysicsWorld stack_120;
    const auto top = add_stack(stack_120);
    run_ticks(stack_120, 180);
    replay("stack warm at 120 Hz", stack_120, [top](PhysicsWorld& world, int step) {
        if (step < 40) {
            body_at(world, top).ApplyForceToCenter({1.4f, 0}, true);
        }
    }, true);

    PhysicsWorld untracked;
    auto tracked = must(untracked.add_body({}));
    b2BodyDef extra;
    body_at(untracked, tracked).GetWorld()->CreateBody(&extra);
    expect_error(untracked.copy(), "незарегистрированные тела или суставы", "untracked body");

    PhysicsWorld unsupported;
    auto floor = make_box(unsupported, b2_staticBody, {0, 0});
    const b2Vec2 points[] = {{-1, 0}, {0, 0}, {1, 0}};
    b2ChainShape chain;
    chain.CreateChain(points, 3, {-2, 0}, {2, 0});
    body_at(unsupported, floor).CreateFixture(&chain, 0);
    expect_error(unsupported.copy(), "Неподдерживаемая форма тела",
                 "unsupported snapshot shapes are explicit");
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Pass a CTest test name\n";
        return 2;
    }
    try {
        const std::string_view name = argv[1];
        if (name == "world") test_world();
        else if (name == "bodies") test_bodies();
        else if (name == "contacts") test_contacts();
        else if (name == "joints") test_joints();
        else if (name == "platform") test_platform();
        else if (name == "replay") test_replay();
        else if (name == "independence") test_independence();
        else if (name == "skeleton") test_skeleton();
        else if (name == "human") test_human();
        else if (name == "passive") test_passive();
        else if (name == "human_replay") test_human_replay();
        else if (name == "analysis") test_analysis();
        else if (name == "motor") test_motor();
        else if (name == "actions") test_actions();
        else if (name == "prediction") test_prediction();
        else if (name == "simulation") test_simulation();
        else if (name == "effects") test_effects();
        else if (name == "recovery") test_recovery();
        else if (name == "double_push") test_double_push();
        else if (name == "platform_tilt") test_platform_tilt();
        else if (name == "expanded_actions") test_expanded_actions();
        else if (name == "search_depth") test_search_depth();
        else if (name == "camera") test_camera();
        else {
            std::cerr << "Unknown test\n";
            return 2;
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
