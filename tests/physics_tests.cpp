#include "physics/contacts.hpp"
#include "physics/world_snapshot.hpp"
#include "graphics/camera.hpp"
#include "simulation/simulation.hpp"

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
using balance::simulation::EffectCommand;
using balance::simulation::EffectKind;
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

template <typename Exception = std::invalid_argument, typename Action>
void require_throws(Action action, std::string_view message) {
    try {
        action();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error(std::string(message));
}

BodyId make_box(PhysicsWorld& world, b2BodyType type, b2Vec2 position,
                b2Vec2 half_extent = {0.5f, 0.5f}, float angle = 0) {
    b2BodyDef definition;
    definition.type = type;
    definition.position = position;
    definition.angle = angle;
    definition.allowSleep = false;
    const auto id = world.add_body(definition);
    b2PolygonShape shape;
    shape.SetAsBox(half_extent.x, half_extent.y);
    world.body(id).CreateFixture(&shape, 1.0f);
    return id;
}

void run_ticks(PhysicsWorld& world, int count) {
    for (int i = 0; i < count; ++i) {
        world.step();
    }
}

void test_world() {
    PhysicsWorld first({.gravity = {0, -6}}), second({.gravity = {0, 0}});
    auto a = make_box(first, b2_dynamicBody, {0, 5});
    auto b = make_box(second, b2_dynamicBody, {0, 5});
    run_ticks(first, 120);
    near(first.time(), 1, 1e-12, "one simulated second at 120 Hz");
    near(first.body(a).GetLinearVelocity().y, -6, 3e-5, "gravity integrated");
    near(second.body(b).GetPosition().y, 5, 1e-8, "separate worlds");
    require(second.ticks() == 0, "stepping one world leaves the other clock alone");
    second.set_gravity({0, -3});
    second.step();
    near(second.body(b).GetLinearVelocity().y, -0.025, 1e-5, "runtime gravity");

    for (double step : {0.0, -0.01, 1e-50, std::numeric_limits<double>::infinity(),
                        std::numeric_limits<double>::quiet_NaN()}) {
        require_throws([step] { PhysicsWorld invalid({.step_seconds = step}); }, "invalid timestep");
    }
    require_throws([] { PhysicsWorld invalid({.velocity_iterations = 0}); }, "invalid velocity iterations");
    require_throws([] { PhysicsWorld invalid({.position_iterations = -1}); }, "invalid position iterations");
    require_throws([] {
        PhysicsWorld invalid({.gravity = {0, std::numeric_limits<float>::quiet_NaN()}});
    }, "invalid gravity");

    const auto custom = WorldSettings{
        .step_seconds = 0.01, .velocity_iterations = 12, .position_iterations = 5,
        .gravity = {2, -3}, .allow_sleep = false, .warm_starting = false, .continuous_physics = false,
    };
    PhysicsWorld source(custom);
    const auto tracked = make_box(source, b2_dynamicBody, {0, 5});
    run_ticks(source, 7);
    auto restored = WorldSnapshot::capture(source).restore();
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
    near(restored->body(tracked).GetLinearVelocity().x, 0.16, 1e-5, "restored world uses custom gravity");
}

void test_bodies() {
    PhysicsWorld world({.gravity = {0, 0}});
    const auto body_id = make_box(world, b2_dynamicBody, {2, 4}, {1, 0.5f}, 0.3f);
    b2Body& body = world.body(body_id);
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

    b2Body& platform = world.body(make_box(world, b2_kinematicBody, {0, -3}));
    platform.SetLinearVelocity({2, 0});
    world.step();
    near(platform.GetPosition().x, 2 * world.settings().step_seconds, 1e-6, "kinematic motion");

    const auto copy = WorldSnapshot::capture(world).restore();
    const b2Body& restored = copy->body(body_id);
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
    require_throws([&] { world.add_body(invalid_body); }, "negative damping rejected");
    require_throws([&] { world.add_box(b2BodyDef{}, {0, 1}); }, "zero box half extent rejected");
    require_throws<std::out_of_range>([&] { world.body(-1); }, "invalid body ID rejected");
    require(world.body_count() == 2, "invalid definitions do not insert bodies");
}

void test_contacts() {
    PhysicsWorld world;
    auto floor = make_box(world, b2_staticBody, {0, -0.2f}, {6, 0.2f});
    auto solid = make_box(world, b2_dynamicBody, {-2, 2});
    auto filtered = make_box(world, b2_dynamicBody, {2, 2});
    b2Filter filter;
    filter.maskBits = 0;
    world.body(filtered).GetFixtureList()->SetFilterData(filter);
    run_ticks(world, 180);
    require(world.body(filtered).GetPosition().y < -5.0f, "filtered body passes through ground");
    const auto points = contact_points(world.native());
    require(points.get_length() > 0, "ground has contact points");
    for (int i = 0; i < points.get_length(); ++i) {
        const auto& point = points[i];
        require((point.body_a == &world.body(floor) && point.body_b == &world.body(solid)) ||
                (point.body_b == &world.body(floor) && point.body_a == &world.body(solid)),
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
    auto& link = world.body(rod);
    b2CircleShape bob;
    bob.m_p.Set(0, -1.36f);
    bob.m_radius = 0.33f;
    link.CreateFixture(&bob, 2.0f);
    link.SetAngularDamping(0.06f);

    b2RevoluteJointDef joint;
    joint.Initialize(&world.body(mount), &link, pivot);
    joint.enableMotor = true;
    joint.motorSpeed = 1.6f;
    joint.maxMotorTorque = 24;
    joint.enableLimit = limits;
    joint.lowerAngle = -0.55f;
    joint.upperAngle = 0.55f;
    return {mount, world.add_revolute(joint)};
}

void test_joints() {
    PhysicsWorld world;
    const auto pendulum = make_pendulum(world, true);
    auto& joint = world.joint(pendulum.joint);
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
    invalid.bodyA = &world.body(pendulum.mount);
    invalid.bodyB = &other.body(external);
    require_throws([&] { world.add_revolute(invalid); }, "cross-world joint rejected");
    invalid.bodyB = joint.GetBodyB();
    invalid.enableLimit = true;
    invalid.lowerAngle = 1;
    invalid.upperAngle = 0;
    require_throws([&] { world.add_revolute(invalid); }, "inverted angular limits rejected");
    require(world.joint_count() == 1, "invalid definitions do not insert joints");
}

void test_balance_scene() {
    Simulation simulation;
    const auto ground = simulation.platform_id();
    const auto probe = simulation.probe_id();
    auto& world = simulation.world();
    require(world.body_count() == 2 && world.body(ground).GetType() == b2_staticBody &&
            world.body(probe).GetType() == b2_dynamicBody, "main scene has a floor and a probe");
    const auto initial = world.body(probe).GetPosition();
    run_ticks(world, 240);
    const auto contacts = contact_points(world.native());
    require(contacts.get_length() > 0, "probe settles on the main scene floor");
    require(world.body(probe).GetPosition().y < initial.y, "probe falls toward the floor");

    const auto live_velocity = world.body(probe).GetLinearVelocity();
    const auto checkpoint = WorldSnapshot::capture(world);
    auto left = checkpoint.restore();
    auto right = checkpoint.restore();
    near(left->body(probe).GetPosition().x, right->body(probe).GetPosition().x, 1e-7,
         "independent branches start at the same pose");
    left->body(probe).ApplyLinearImpulseToCenter({-3, 0}, true);
    right->body(probe).ApplyLinearImpulseToCenter({3, 0}, true);
    left->step();
    right->step();
    require(left->body(probe).GetLinearVelocity().x < 0 && right->body(probe).GetLinearVelocity().x > 0,
            "independent worlds respond to different commands");
    require(world.ticks() == 240, "branches do not advance the main world");
    near((world.body(probe).GetLinearVelocity() - live_velocity).Length(), 0, 1e-7,
         "branch inputs leave the live body untouched");

    simulation.restart();
    require(simulation.world().ticks() == 0, "restart resets physical time");
    near(simulation.world().body(simulation.probe_id()).GetPosition().y, initial.y, 1e-6, "restart rebuilds the scene");
}

void test_platform() {
    PhysicsWorld world;
    const auto ground = make_box(world, b2_staticBody, {0, -0.5f}, {8, 0.2f});
    const auto platform = make_box(world, b2_kinematicBody, {-3.5f, 1.1f}, {2.1f, 0.20f});
    const auto cargo = make_box(world, b2_dynamicBody, {-3.9f, 1.76f}, {0.38f, 0.43f});
    world.body(platform).GetFixtureList()->SetFriction(0.6f);
    world.body(cargo).GetFixtureList()->SetFriction(0.6f);
    world.body(platform).SetLinearVelocity({1.6f, 0});
    run_ticks(world, 120);
    near(world.body(ground).GetPosition().x, 0, 1e-7, "ground stays static");
    require(world.body(platform).GetPosition().x > -2.5f, "platform moves");
    require(world.body(cargo).GetPosition().x > -3.1f, "platform carries the cargo");
}

void test_simulation() {
    for (int fps : {30, 60, 144}) {
        Simulation simulation;
        simulation.set_running(true);
        for (int frame = 0; frame < fps; ++frame) {
            simulation.advance(1.0 / fps);
        }
        require(simulation.world().ticks() == 120, "different frame cadences produce 120 ticks per second");
        simulation.advance(3.0);
        require(simulation.world().ticks() == 128, "catch-up work is bounded");
        simulation.advance(std::numeric_limits<double>::quiet_NaN());
        require(simulation.world().ticks() == 128, "nonfinite elapsed time ignored");
    }

    Simulation simulation;
    const double dt = simulation.world().settings().step_seconds;
    const auto probe = simulation.probe_id();
    const EffectCommand command{probe, EffectKind::force, {12, 0}, 0, {}, 2 * dt};
    const auto old_effect = simulation.schedule(command);
    simulation.advance(dt);
    require(simulation.world().ticks() == 0 && simulation.effects().pending_count() == 1,
            "paused state keeps time and commands");
    simulation.request_step();
    simulation.advance(1.0);
    require(simulation.world().ticks() == 1, "single step advances exactly one tick");
    require(simulation.world().body(probe).GetLinearVelocity().x > 0, "effect applies before the physics step");

    const auto revision = simulation.revision();
    simulation.request_step();
    require_throws([&] { simulation.restart({.step_seconds = 0}); }, "invalid reset rejected");
    require(simulation.revision() == revision && simulation.world().ticks() == 1 &&
            simulation.effects().pending_count() == 1, "failed reset preserves the live scene");
    simulation.restart({.step_seconds = 0.02});
    simulation.advance(dt);
    require(simulation.world().ticks() == 0 && simulation.revision() > revision &&
            simulation.effects().pending_count() == 0 && simulation.effects().recent_vectors().empty(),
            "restart clears effects, queued step and overlay state");
    auto new_command = command;
    new_command.body = simulation.probe_id();
    const auto new_effect = simulation.schedule(new_command);
    require(!simulation.cancel_effect(old_effect) && simulation.cancel_effect(new_effect),
            "an old effect ID cannot cancel a new effect after restart");

    simulation.set_speed(0.5);
    simulation.set_running(true);
    simulation.advance(0.02);
    require(simulation.world().ticks() == 0, "half rate accumulates");
    simulation.advance(0.02);
    require(simulation.world().ticks() == 1, "world and simulation use the same custom timestep");
    near(simulation.world().time(), 0.02, 1e-12, "physical time uses the new step after restart");
    simulation.advance(0.02);
    simulation.restart();
    simulation.advance(0.02);
    require(simulation.world().ticks() == 0, "restart clears the accumulated fraction");
    require_throws([&] { simulation.set_speed(0); }, "invalid time scale rejected");
}

void test_effects() {
    using balance::simulation::ExternalEffects;
    PhysicsWorld world({.step_seconds = 0.01, .gravity = {0, 0}});
    const auto a = make_box(world, b2_dynamicBody, {-4, 3});
    const auto b = make_box(world, b2_dynamicBody, {4, 3});
    const auto ground = make_box(world, b2_staticBody, {0, 0});
    ExternalEffects effects;
    const auto force = [&](BodyId body, b2Vec2 vector, double seconds) {
        return effects.schedule(world, {body, EffectKind::force, vector, 0, {}, seconds});
    };
    const auto cancelled = force(a, {-100, 0}, 0.06);
    force(a, {8, 0}, 0.025);
    force(a, {4, 0}, 0.02);
    force(b, {0, 10}, 0.01);
    effects.schedule(world, {a, EffectKind::linear_impulse, {1, 0}, 0, b2Vec2{0, 0.5f}, 0});
    effects.schedule(world, {a, EffectKind::torque, {0, 0}, 2, {}, 0.015});
    effects.schedule(world, {a, EffectKind::angular_impulse, {0, 0}, 1, {}, 0});
    require(effects.cancel(cancelled) && !effects.cancel(cancelled), "cancel just one pending effect");
    require(effects.pending_count() == 6, "adding effects preserves earlier entries");
    require_throws([&] { force(ground, {1, 0}, 0.1); }, "static target rejected");
    require_throws([&] { force(a, {1, 0}, 0); }, "invalid force duration rejected");
    require_throws<std::out_of_range>([&] { force(-1, {1, 0}, 0.1); }, "invalid effect body rejected");

    effects.apply_before_step(world);
    world.step();
    near(world.body(a).GetLinearVelocity().x, 1.12, 1e-5, "two forces and an impulse on one body");
    near(world.body(b).GetLinearVelocity().y, 0.10, 1e-5, "force on a second body during the same step");
    const auto vectors = effects.recent_vectors();
    require(vectors.size() == 4, "all concurrent linear debug vectors are retained");
    near(vectors.back().point.y, 3.5, 1e-6, "local application point converted to world coordinates");
    near(world.body(a).GetAngularVelocity(), 0.52 / world.body(a).GetInertia(), 1e-5,
         "off-center impulse, continuous torque and angular impulse are independent");

    for (int i = 0; i < 5; ++i) {
        effects.apply_before_step(world);
        world.step();
    }
    near(world.body(a).GetLinearVelocity().x, 1.28, 1e-5, "partial force tick preserves total impulse");
    near(world.body(a).GetAngularVelocity(), 0.53 / world.body(a).GetInertia(), 1e-5,
         "partial torque tick and one-shot impulses");
    require(effects.pending_count() == 0, "completed effects expire");
    effects.clear();
    require(effects.recent_vectors().empty(), "clearing effects also clears debug data");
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
        const auto& a = first.body(id);
        const auto& b = second.body(id);
        maximum.position = std::max(maximum.position, (a.GetPosition() - b.GetPosition()).Length());
        maximum.angle = std::max(maximum.angle, std::abs(a.GetAngle() - b.GetAngle()));
        maximum.velocity = std::max(maximum.velocity, (a.GetLinearVelocity() - b.GetLinearVelocity()).Length());
        maximum.angular_velocity = std::max(maximum.angular_velocity,
                                            std::abs(a.GetAngularVelocity() - b.GetAngularVelocity()));
    }
    for (JointId id = 0; id < first.joint_count(); ++id) {
        const float a = first.joint(id).GetMotorTorque(first.inverse_step());
        const float b = second.joint(id).GetMotorTorque(second.inverse_step());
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
    const auto snapshot = WorldSnapshot::capture(source);
    auto restored = snapshot.restore();
    auto sibling = snapshot.restore();
    require(source.ticks() == restored->ticks(), "checkpoint restores tick index");
    Error initial;
    compare(source, *restored, initial);
    near(initial.position, 0, 1e-6, "saved position restored");
    near(initial.angle, 0, 1e-6, "saved angle restored");
    near(initial.velocity, 0, 1e-6, "saved velocity restored");
    near(initial.angular_velocity, 0, 1e-6, "saved angular velocity restored");
    const int original_contacts = contact_points(source.native()).get_length();
    const int restored_contacts = contact_points(restored->native()).get_length();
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

void test_replay() {
    const WorldSettings reference{.step_seconds = 1.0 / 60.0};
    PhysicsWorld free(reference);
    const auto free_body = make_box(free, b2_dynamicBody, {0, 3});
    run_ticks(free, 12);
    const auto free_error = replay("free", free, [free_body](PhysicsWorld& world, int step) {
        world.body(free_body).ApplyForceToCenter({0.7f, 0}, true);
        if (step == 12) {
            world.body(free_body).ApplyTorque(1.1f, true);
        }
    }, false);
    near(free_error.position, 0, 1e-6, "free motion reproduces reference");

    PhysicsWorld pendulum(reference);
    const auto motor = make_pendulum(pendulum, false).joint;
    run_ticks(pendulum, 35);
    const auto motor_error = replay("motor", pendulum, [motor](PhysicsWorld& world, int step) {
        world.joint(motor).SetMotorSpeed(step < 40 ? 1.6f : -0.8f);
    }, false);
    require(motor_error.position < 0.03f, "isolated motor joint replay stays close to reference");

    for (bool warm : {true, false}) {
        PhysicsWorld stack(reference);
        stack.set_warm_starting(warm);
        const auto top = add_stack(stack);
        run_ticks(stack, 90);
        replay(warm ? "stack warm" : "stack cold", stack, [top](PhysicsWorld& world, int step) {
            if (step < 20) {
                world.body(top).ApplyForceToCenter({1.4f, 0.0f}, true);
            }
        }, true);
    }

    PhysicsWorld coupled(reference);
    add_stack(coupled);
    auto mount = make_box(coupled, b2_staticBody, {-1.05f, 4.0f}, {0.15f, 0.15f});
    auto link = make_box(coupled, b2_dynamicBody, {-1.05f, 3.40f}, {0.27f, 0.60f});
    b2RevoluteJointDef joint;
    joint.Initialize(&coupled.body(mount), &coupled.body(link), {-1.05f, 4.0f});
    joint.enableMotor = true;
    joint.motorSpeed = 0.7f;
    joint.maxMotorTorque = 1.4f;
    const auto coupled_motor = coupled.add_revolute(joint);
    run_ticks(coupled, 65);
    replay("motor with contacts", coupled, [coupled_motor](PhysicsWorld& world, int step) {
        world.joint(coupled_motor).SetMotorSpeed(step < 60 ? 0.7f : -0.7f);
    }, true);

    PhysicsWorld stack_120;
    const auto top = add_stack(stack_120);
    run_ticks(stack_120, 180);
    replay("stack warm at 120 Hz", stack_120, [top](PhysicsWorld& world, int step) {
        if (step < 40) {
            world.body(top).ApplyForceToCenter({1.4f, 0}, true);
        }
    }, true);

    PhysicsWorld unsupported;
    auto floor = make_box(unsupported, b2_staticBody, {0, 0});
    const b2Vec2 points[] = {{-1, 0}, {0, 0}, {1, 0}};
    b2ChainShape chain;
    chain.CreateChain(points, 3, {-2, 0}, {2, 0});
    unsupported.body(floor).CreateFixture(&chain, 0);
    bool rejected = false;
    try {
        static_cast<void>(WorldSnapshot::capture(unsupported));
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    require(rejected, "unsupported snapshot shapes are explicit");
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
        else if (name == "balance_scene") test_balance_scene();
        else if (name == "platform") test_platform();
        else if (name == "effects") test_effects();
        else if (name == "replay") test_replay();
        else if (name == "simulation") test_simulation();
        else if (name == "camera") test_camera();
        else throw std::invalid_argument("Unknown test");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
