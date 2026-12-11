#include "balance/experiments.hpp"
#include "balance/snapshot.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using namespace balance;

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
    PhysicsWorld first({0, -6}), second({0, 0});
    auto a = make_box(first, b2_dynamicBody, {0, 5});
    auto b = make_box(second, b2_dynamicBody, {0, 5});
    run_ticks(first, 60);
    near(first.time(), 1, 1e-12, "one simulated second");
    near(first.body(a).GetLinearVelocity().y, -6, 2e-5, "gravity integrated");
    near(second.body(b).GetPosition().y, 5, 1e-8, "separate worlds");
    require(second.ticks() == 0, "stepping one world leaves the other clock alone");
    second.set_gravity({0, -3});
    second.step();
    near(second.body(b).GetLinearVelocity().y, -0.05, 1e-5, "runtime gravity");

    for (int fps : {30, 60, 144}) {
        FrameClock clock;
        int ticks = 0;
        for (int frame = 0; frame < fps; ++frame) {
            ticks += clock.consume(1.0 / fps);
        }
        require(ticks == 60, "frame cadence preserves fixed steps");
        require(clock.consume(3.0) == 8, "catch-up work is bounded");
        clock.reset();
        require(clock.consume(1.0 / 60, 0.5) == 0, "half rate accumulates");
        require(clock.consume(1.0 / 60, 0.5) == 1, "half rate fixed tick");
        require(clock.consume(std::numeric_limits<double>::quiet_NaN()) == 0,
                "invalid frame interval is ignored");
    }
}

void test_bodies() {
    PhysicsWorld world({0, 0});
    b2Body& body = world.body(make_box(world, b2_dynamicBody, {2, 4}, {1, 0.5f}, 0.3f));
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
    near(body.GetLinearVelocity().x, 0.1, 1e-5, "force at center");
    body.ApplyLinearImpulseToCenter({4, 0}, true);
    body.ApplyTorque(12, true);
    world.step();
    near(body.GetLinearVelocity().x, 1.1, 1e-5, "impulse and force auto clear");
    require(body.GetAngularVelocity() > 0, "external torque");

    b2Body& platform = world.body(make_box(world, b2_kinematicBody, {0, -3}));
    platform.SetLinearVelocity({2, 0});
    world.step();
    near(platform.GetPosition().x, 2 * PhysicsWorld::step_seconds, 1e-6, "kinematic motion");

    const auto copy = PhysicsWorld::restore(world.save());
    const b2Body& restored = copy->body(0);
    require(restored.GetFixtureList()->GetType() == b2Shape::e_circle, "fixture order restored");
    near(restored.GetFixtureList()->GetFriction(), 0.72, 1e-6, "fixture friction restored");
    near(restored.GetFixtureList()->GetRestitution(), 0.37, 1e-6, "restitution restored");
    require(restored.GetFixtureList()->GetFilterData().maskBits == 0, "fixture filter restored");
    near(restored.GetMass(), 4, 1e-6, "overridden mass restored");
    near(restored.GetInertia(), 2.5, 1e-6, "overridden inertia restored");
    near(restored.GetLocalCenter().x, 0.2, 1e-6, "off-center mass restored");
    near(restored.GetLinearVelocity().x, body.GetLinearVelocity().x, 1e-6,
         "velocity restored after setting custom mass");
}

void test_contacts() {
    PhysicsWorld world;
    auto floor = make_box(world, b2_staticBody, {0, -0.2f}, {6, 0.2f});
    auto solid = make_box(world, b2_dynamicBody, {-2, 2});
    auto filtered = make_box(world, b2_dynamicBody, {2, 2});
    b2Filter filter;
    filter.maskBits = 0;
    world.body(filtered).GetFixtureList()->SetFilterData(filter);
    run_ticks(world, 90);
    require(world.body(filtered).GetPosition().y < -5.0f, "filtered body passes through ground");
    const auto points = world.contacts();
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

void test_joints() {
    Experiment experiment(Scene::limits);
    auto& world = experiment.world(0);
    auto& joint = world.joint(0);
    require(joint.IsMotorEnabled() && joint.IsLimitEnabled(), "motor and angular limits active");
    for (int i = 0; i < 180; ++i) {
        experiment.step();
        require(std::abs(joint.GetMotorTorque(60.0f)) <= joint.GetMaxMotorTorque() + 1e-4,
                "measured torque respects the motor limit");
    }
    near(joint.GetJointAngle(), joint.GetUpperLimit(), 0.045, "upper joint limit reached");
    require((joint.GetAnchorA() - joint.GetAnchorB()).Length() < 0.01f, "anchors stay joined");
    joint.SetMotorSpeed(-1.6f);
    joint.SetMaxMotorTorque(21);
    run_ticks(world, 180);
    near(joint.GetJointAngle(), joint.GetLowerLimit(), 0.045, "lower joint limit reached");
    require(std::isfinite(joint.GetJointSpeed()), "joint speed available");
    require(std::abs(joint.GetMotorTorque(60.0f)) > 0, "actual motor torque available");
    joint.EnableMotor(false);
    world.step();
    near(joint.GetMotorTorque(60.0f), 0, 1e-6, "disabled motor has zero actuator torque");

    PhysicsWorld other;
    auto external = make_box(other, b2_dynamicBody, {0, 0});
    b2RevoluteJointDef invalid;
    invalid.bodyA = &world.body(0);
    invalid.bodyB = &other.body(external);
    bool rejected = false;
    try {
        world.add_revolute(invalid);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    require(rejected, "cross-world joint rejected");
}

void test_scenes() {
    Experiment experiment;
    for (int i = 0; i < static_cast<int>(scene_names.size()); ++i) {
        experiment.restart(static_cast<Scene>(i));
        require(experiment.world(0).ticks() == 0, "scene restarts the simulation clock");
        for (int tick = 0; tick < 240; ++tick) {
            experiment.step();
        }
        for (int world_index = 0; world_index < experiment.world_count(); ++world_index) {
            const auto& world = experiment.world(world_index);
            require(world.ticks() == 240, "scene steps all independent worlds");
            for (BodyId id = 0; id < world.body_count(); ++id) {
                require(world.body(id).GetPosition().IsValid(), "scene has finite positions");
            }
        }
    }
    experiment.restart(Scene::platform);
    const auto start = experiment.world(0).body(1).GetPosition();
    for (int i = 0; i < 60; ++i) {
        experiment.step();
    }
    require(experiment.world(0).body(1).GetPosition().x > start.x + 1,
            "kinematic platform carries a dynamic body");
    require(experiment.world(0).body(2).GetPosition().x > start.x + 0.4f,
            "cargo moves with the platform");
    experiment.restart(Scene::branches);
    near(experiment.world(0).body(1).GetPosition().x, experiment.world(1).body(1).GetPosition().x,
         1e-6, "branch initial positions");
    require(experiment.world(0).body(1).GetLinearVelocity().x < 0 &&
            experiment.world(1).body(1).GetLinearVelocity().x > 0,
            "opposite impulses in separate worlds");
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
        const float a = first.joint(id).GetMotorTorque(60.0f);
        const float b = second.joint(id).GetMotorTorque(60.0f);
        maximum.motor_torque = std::max(maximum.motor_torque, std::abs(a - b));
    }
}

void add_stack(PhysicsWorld& world) {
    make_box(world, b2_staticBody, {0, -0.25f}, {10, 0.25f});
    for (int i = 0; i < 4; ++i) {
        make_box(world, b2_dynamicBody, {0.025f * i, 0.51f + i * 1.02f});
    }
}

template <typename Commands>
Error replay(std::string_view label, PhysicsWorld& source, Commands commands, bool expect_contact) {
    const auto snapshot = source.save();
    auto restored = PhysicsWorld::restore(snapshot);
    auto sibling = PhysicsWorld::restore(snapshot);
    require(source.ticks() == restored->ticks(), "checkpoint restores tick index");
    Error initial;
    compare(source, *restored, initial);
    near(initial.position, 0, 1e-6, "saved position restored");
    near(initial.angle, 0, 1e-6, "saved angle restored");
    near(initial.velocity, 0, 1e-6, "saved velocity restored");
    near(initial.angular_velocity, 0, 1e-6, "saved angular velocity restored");
    const int original_contacts = source.contacts().get_length();
    const int restored_contacts = restored->contacts().get_length();
    if (expect_contact) {
        require(original_contacts > 0 && restored_contacts == 0, "contact cache is rebuilt on Step");
    }

    Error maximum;
    Error peer_error;
    Error first_tick;
    for (int i = 0; i < 120; ++i) {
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
    PhysicsWorld free;
    make_box(free, b2_dynamicBody, {0, 3});
    run_ticks(free, 12);
    const auto free_error = replay("free", free, [](PhysicsWorld& world, int step) {
        world.body(0).ApplyForceToCenter({0.7f, 0}, true);
        if (step == 12) {
            world.body(0).ApplyTorque(1.1f, true);
        }
    }, false);
    near(free_error.position, 0, 1e-6, "free motion reproduces reference");

    Experiment experiment(Scene::motor);
    auto& pendulum = experiment.world(0);
    run_ticks(pendulum, 35);
    const auto motor_error = replay("motor", pendulum, [](PhysicsWorld& world, int step) {
        world.joint(0).SetMotorSpeed(step < 40 ? 1.6f : -0.8f);
    }, false);
    require(motor_error.position < 0.03f, "isolated motor joint replay stays close to reference");

    for (bool warm : {true, false}) {
        PhysicsWorld stack;
        stack.set_warm_starting(warm);
        add_stack(stack);
        run_ticks(stack, 90);
        replay(warm ? "stack warm" : "stack cold", stack, [](PhysicsWorld& world, int step) {
            if (step < 20) {
                world.body(4).ApplyForceToCenter({1.4f, 0.0f}, true);
            }
        }, true);
    }

    PhysicsWorld coupled;
    add_stack(coupled);
    auto mount = make_box(coupled, b2_staticBody, {-1.05f, 4.0f}, {0.15f, 0.15f});
    auto link = make_box(coupled, b2_dynamicBody, {-1.05f, 3.40f}, {0.27f, 0.60f});
    b2RevoluteJointDef joint;
    joint.Initialize(&coupled.body(mount), &coupled.body(link), {-1.05f, 4.0f});
    joint.enableMotor = true;
    joint.motorSpeed = 0.7f;
    joint.maxMotorTorque = 1.4f;
    coupled.add_revolute(joint);
    run_ticks(coupled, 65);
    replay("motor with contacts", coupled, [](PhysicsWorld& world, int step) {
        world.joint(0).SetMotorSpeed(step < 60 ? 0.7f : -0.7f);
    }, true);

    PhysicsWorld unsupported;
    auto floor = make_box(unsupported, b2_staticBody, {0, 0});
    const b2Vec2 points[] = {{-1, 0}, {0, 0}, {1, 0}};
    b2ChainShape chain;
    chain.CreateChain(points, 3, {-2, 0}, {2, 0});
    unsupported.body(floor).CreateFixture(&chain, 0);
    bool rejected = false;
    try {
        static_cast<void>(unsupported.save());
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
        else if (name == "scenes") test_scenes();
        else if (name == "replay") test_replay();
        else throw std::invalid_argument("Unknown test");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
