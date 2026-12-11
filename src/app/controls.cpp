#include "controls.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>

namespace balance {
namespace {

const char* body_type(b2BodyType type) {
    switch (type) {
        case b2_staticBody: return "Static";
        case b2_kinematicBody: return "Kinematic";
        case b2_dynamicBody: return "Dynamic";
    }
    return "";
}

void update_material(b2Body& body, b2Fixture& fixture) {
    // Existing contacts cache mixed friction and restitution in Box2D 2.4.
    for (b2ContactEdge* edge = body.GetContactList(); edge; edge = edge->next) {
        if (edge->contact->GetFixtureA() == &fixture || edge->contact->GetFixtureB() == &fixture) {
            edge->contact->ResetFriction();
            edge->contact->ResetRestitution();
            edge->other->SetAwake(true);
        }
    }
    body.SetAwake(true);
}

}  // namespace

void Controls::select_scene(Experiment& experiment, FrameClock& clock, Scene scene) {
    experiment.restart(scene);
    clock.reset();
    selected_world = 0;
    selected_body = experiment.world(0).body_count() - 1;
    selected_joint_ = 0;
    step_requested = false;
    reset_camera = true;
    pending_.reset();
    last_vector_.reset();
}

void Controls::draw(Experiment& experiment, FrameClock& clock, float width, float height) {
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({width, height});
    constexpr auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                           ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("Physics controls", nullptr, flags);
    ImGui::SeparatorText("Simulation");
    int scene = static_cast<int>(experiment.scene());
    ImGui::SetNextItemWidth(-1);
    if (ImGui::Combo("##scene", &scene, scene_names.data(), static_cast<int>(scene_names.size()))) {
        select_scene(experiment, clock, static_cast<Scene>(scene));
    }
    if (ImGui::Button(running ? "Pause" : "Run")) {
        running = !running;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(running);
    if (ImGui::Button("Step")) {
        step_requested = true;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Restart")) {
        select_scene(experiment, clock, experiment.scene());
    }
    ImGui::SliderFloat("Speed", &speed, 0.1f, 2, "%.2fx");
    const auto& clock_world = experiment.world(0);
    ImGui::Text("%.2f s  /  tick %llu", clock_world.time(),
                static_cast<unsigned long long>(clock_world.ticks()));

    ImGui::SeparatorText("Viewport");
    ImGui::Checkbox("Joints", &show_joints);
    ImGui::SameLine();
    ImGui::Checkbox("Centers", &show_centers);
    ImGui::SameLine();
    ImGui::Checkbox("Contacts", &show_contacts);
    ImGui::Checkbox("Velocity", &show_velocities);
    ImGui::SameLine();
    ImGui::Checkbox("Applied vectors", &show_forces);
    if (ImGui::Button("Reset camera")) {
        reset_camera = true;
    }

    if (experiment.world_count() == 2) {
        ImGui::SeparatorText("Independent worlds");
        const bool changed_a = ImGui::RadioButton("A", &selected_world, 0);
        ImGui::SameLine();
        const bool changed_b = ImGui::RadioButton("B", &selected_world, 1);
        if (changed_a || changed_b) {
            selected_body = experiment.world(selected_world).body_count() - 1;
        }
    }
    auto& world = experiment.world(selected_world);
    ImGui::SeparatorText("World");
    const b2Vec2 gravity = world.native().GetGravity();
    float gravity_xy[] = {gravity.x, gravity.y};
    if (ImGui::SliderFloat2("Gravity", gravity_xy, -25, 25, "%.2f m/s^2")) {
        world.set_gravity({gravity_xy[0], gravity_xy[1]});
    }

    inspect_body(world);
    if (world.joint_count() > 0) {
        inspect_joint(world);
    }
    ImGui::End();
}

void Controls::inspect_body(PhysicsWorld& world) {
    ImGui::SeparatorText("Body inspector");
    char label[32];
    std::snprintf(label, sizeof(label), "%d / %s", selected_body, body_type(world.body(selected_body).GetType()));
    if (ImGui::BeginCombo("Body", label)) {
        for (BodyId id = 0; id < world.body_count(); ++id) {
            std::snprintf(label, sizeof(label), "%d / %s", id, body_type(world.body(id).GetType()));
            if (ImGui::Selectable(label, selected_body == id)) {
                selected_body = id;
            }
        }
        ImGui::EndCombo();
    }
    b2Body& body = world.body(selected_body);
    const float angle = body.GetAngle();
    const auto position = body.GetPosition();
    const auto velocity = body.GetLinearVelocity();
    const auto center = body.GetWorldCenter();
    ImGui::Text("Position   (%6.2f, %6.2f) m", position.x, position.y);
    ImGui::Text("Velocity   (%6.2f, %6.2f) m/s", velocity.x, velocity.y);
    ImGui::Text("Center     (%6.2f, %6.2f) m", center.x, center.y);
    ImGui::Text("Angle %.2f rad   Speed %.2f rad/s", angle, body.GetAngularVelocity());
    ImGui::Text("Mass %.2f kg    Inertia %.2f kg m^2", body.GetMass(), body.GetInertia());
    int contact_count = 0;
    for (const b2ContactEdge* edge = body.GetContactList(); edge; edge = edge->next) {
        if (edge->contact->IsEnabled() && edge->contact->IsTouching()) {
            contact_count += edge->contact->GetManifold()->pointCount;
        }
    }
    ImGui::Text("Contact points %d", contact_count);

    if (body.GetType() == b2_kinematicBody) {
        float components[] = {velocity.x, velocity.y};
        if (ImGui::SliderFloat2("Velocity", components, -6, 6, "%.2f m/s")) {
            body.SetLinearVelocity({components[0], components[1]});
        }
        float rotation_speed = body.GetAngularVelocity();
        if (ImGui::SliderFloat("Angular speed", &rotation_speed, -2, 2, "%.2f rad/s")) {
            body.SetAngularVelocity(rotation_speed);
        }
    }

    int index = 0;
    for (b2Fixture* fixture = body.GetFixtureList(); fixture; fixture = fixture->GetNext(), ++index) {
        ImGui::PushID(index);
        ImGui::Text("Fixture %d", index);
        float friction = fixture->GetFriction();
        float restitution = fixture->GetRestitution();
        float density = fixture->GetDensity();
        bool changed = false;
        if (ImGui::SliderFloat("Friction", &friction, 0, 2)) {
            fixture->SetFriction(friction);
            changed = true;
        }
        if (ImGui::SliderFloat("Restitution", &restitution, 0, 1)) {
            fixture->SetRestitution(restitution);
            changed = true;
        }
        if (changed) {
            update_material(body, *fixture);
        }
        if (body.GetType() == b2_dynamicBody &&
            ImGui::SliderFloat("Density", &density, 0.1f, 8, "%.2f kg/m^2")) {
            fixture->SetDensity(density);
            body.ResetMassData();
            body.SetAwake(true);
        }
        ImGui::PopID();
    }

    if (body.GetType() == b2_dynamicBody) {
        ImGui::SeparatorText("External input");
        float vector[] = {impact_.x, impact_.y};
        if (ImGui::InputFloat2("X / Y", vector, "%.2f") &&
            b2IsValid(vector[0]) && b2IsValid(vector[1])) {
            impact_.Set(std::clamp(vector[0], -200.0f, 200.0f),
                        std::clamp(vector[1], -200.0f, 200.0f));
        }
        ImGui::SliderInt("Force ticks", &force_ticks_, 1, 120);
        ImGui::SliderFloat("Torque", &torque_, -30, 30, "%.2f N m");
        if (ImGui::Button("Force (N)")) {
            pending_ = Influence{selected_world, selected_body, Input::force, impact_, 0, force_ticks_};
        }
        ImGui::SameLine();
        if (ImGui::Button("Impulse (N s)")) {
            pending_ = Influence{selected_world, selected_body, Input::impulse, impact_, 0, 1};
        }
        ImGui::SameLine();
        if (ImGui::Button("Torque")) {
            pending_ = Influence{selected_world, selected_body, Input::torque, {0, 0}, torque_, 1};
        }
        if (pending_) {
            ImGui::Text("Input queued for %d tick(s)", pending_->ticks);
        }
    }
}

void Controls::inspect_joint(PhysicsWorld& world) {
    ImGui::SeparatorText("Revolute joint");
    if (world.joint_count() > 1) {
        ImGui::SliderInt("Joint", &selected_joint_, 0, world.joint_count() - 1);
    }
    auto& joint = world.joint(selected_joint_);
    ImGui::Text("Angle %.3f rad", joint.GetJointAngle());
    ImGui::Text("Speed %.3f rad/s", joint.GetJointSpeed());
    ImGui::Text("Motor torque %.3f N m", joint.GetMotorTorque(
                static_cast<float>(1.0 / PhysicsWorld::step_seconds)));
    bool motor = joint.IsMotorEnabled();
    if (ImGui::Checkbox("Motor enabled", &motor)) {
        joint.EnableMotor(motor);
    }
    float motor_speed = joint.GetMotorSpeed();
    if (ImGui::SliderFloat("Motor speed", &motor_speed, -8, 8, "%.2f rad/s")) {
        joint.SetMotorSpeed(motor_speed);
    }
    float max_torque = joint.GetMaxMotorTorque();
    if (ImGui::SliderFloat("Max torque", &max_torque, 0, 80, "%.1f N m")) {
        joint.SetMaxMotorTorque(max_torque);
    }
    bool limits = joint.IsLimitEnabled();
    if (ImGui::Checkbox("Limits enabled", &limits)) {
        joint.EnableLimit(limits);
    }
    float angles[] = {joint.GetLowerLimit(), joint.GetUpperLimit()};
    if (ImGui::SliderFloat2("Limits", angles, -3.1f, 3.1f, "%.2f rad")) {
        const auto [lower, upper] = std::minmax(angles[0], angles[1]);
        joint.SetLimits(lower, upper);
    }
}

void Controls::tick(Experiment& experiment) {
    if (last_vector_ && experiment.world(last_vector_->world).ticks() >= last_vector_->last_tick + 14) {
        last_vector_.reset();
    }
    if (pending_) {
        auto& input = *pending_;
        auto& world = experiment.world(input.world);
        auto& body = world.body(input.body);
        switch (input.input) {
            case Input::force:
                body.ApplyForceToCenter(input.vector, true);
                last_vector_ = VectorOverlay{input.world, input.body, 0.045f * input.vector, world.ticks()};
                break;
            case Input::impulse:
                body.ApplyLinearImpulseToCenter(input.vector, true);
                last_vector_ = VectorOverlay{input.world, input.body, 0.20f * input.vector, world.ticks()};
                break;
            case Input::torque:
                body.ApplyTorque(input.torque, true);
                break;
        }
        if (--input.ticks == 0) {
            pending_.reset();
        }
    }
    experiment.step();
}

}  // namespace balance
