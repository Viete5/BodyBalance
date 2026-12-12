#include "ui/inspector.hpp"
#include "physics/contacts.hpp"
#include "simulation/simulation.hpp"
#include "ui/scene_viewport.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>

namespace balance::ui {
namespace {

const char* body_type(b2BodyType type) {
    switch (type) {
        case b2_staticBody: return "Static";
        case b2_kinematicBody: return "Kinematic";
        case b2_dynamicBody: return "Dynamic";
    }
    return "";
}

void draw_body_inspector(engine::physics::PhysicsWorld& world, SceneViewport& viewport) {
    ImGui::SeparatorText("Body inspector");
    auto selection = viewport.selected_body();
    char label[32] = "Select a body";
    if (selection) {
        std::snprintf(label, sizeof(label), "%d / %s", *selection, body_type(world.body(*selection).GetType()));
    }
    if (ImGui::BeginCombo("Body", label)) {
        for (engine::physics::BodyId id = 0; id < world.body_count(); ++id) {
            std::snprintf(label, sizeof(label), "%d / %s", id, body_type(world.body(id).GetType()));
            if (ImGui::Selectable(label, selection == id)) {
                viewport.select_body(id);
                selection = id;
            }
        }
        ImGui::EndCombo();
    }
    if (!selection) {
        return;
    }
    auto& body = world.body(*selection);
    const float angle = body.GetAngle();
    const auto position = body.GetPosition();
    const auto velocity = body.GetLinearVelocity();
    const auto center = body.GetWorldCenter();
    ImGui::Text("Position   (%6.2f, %6.2f) m", position.x, position.y);
    ImGui::Text("Velocity   (%6.2f, %6.2f) m/s", velocity.x, velocity.y);
    ImGui::Text("Center     (%6.2f, %6.2f) m", center.x, center.y);
    ImGui::Text("Angle %.2f rad   Speed %.2f rad/s", angle, body.GetAngularVelocity());
    ImGui::Text("Mass %.2f kg    Inertia %.2f kg m^2", body.GetMass(), body.GetInertia());
    ImGui::Text("Contact points %d", engine::physics::contact_point_count(body));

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
            engine::physics::refresh_contact_material(*fixture);
        }
        if (body.GetType() == b2_dynamicBody &&
            ImGui::SliderFloat("Density", &density, 0.1f, 8, "%.2f kg/m^2")) {
            fixture->SetDensity(density);
            body.ResetMassData();
            body.SetAwake(true);
        }
        ImGui::PopID();
    }
}

void draw_joint_inspector(engine::physics::PhysicsWorld& world, SceneViewport& viewport) {
    ImGui::SeparatorText("Revolute joint");
    auto selection = viewport.selected_joint();
    char label[32] = "Select a joint";
    if (selection) {
        std::snprintf(label, sizeof(label), "Joint %d", *selection);
    }
    if (ImGui::BeginCombo("Joint", label)) {
        for (engine::physics::JointId id = 0; id < world.joint_count(); ++id) {
            std::snprintf(label, sizeof(label), "Joint %d", id);
            if (ImGui::Selectable(label, selection == id)) {
                viewport.select_joint(id);
                selection = id;
            }
        }
        ImGui::EndCombo();
    }
    if (!selection) {
        return;
    }
    auto& joint = world.joint(*selection);
    ImGui::Text("Angle %.3f rad", joint.GetJointAngle());
    ImGui::Text("Speed %.3f rad/s", joint.GetJointSpeed());
    ImGui::Text("Motor torque %.3f N m", joint.GetMotorTorque(world.inverse_step()));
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

void edit_vector(const char* label, b2Vec2& vector) {
    float xy[] = {vector.x, vector.y};
    if (ImGui::InputFloat2(label, xy, "%.2f") && b2IsValid(xy[0]) && b2IsValid(xy[1])) {
        vector.Set(std::clamp(xy[0], -200.0f, 200.0f), std::clamp(xy[1], -200.0f, 200.0f));
    }
}

}  // namespace

void Inspector::draw(simulation::Simulation& simulation, SceneViewport& viewport) {
    auto& world = simulation.world();
    if (world.body_count() > 0) {
        draw_body_inspector(world, viewport);
    }
    if (const auto id = viewport.selected_body()) {
        const auto& body = world.body(*id);
        if (body.GetType() == b2_dynamicBody && body.IsEnabled()) {
            draw_effects(simulation, *id);
        }
    }
    if (world.joint_count() > 0) {
        draw_joint_inspector(world, viewport);
    }
}

void Inspector::draw_effects(simulation::Simulation& simulation, engine::physics::BodyId body) {
    using simulation::EffectKind;
    ImGui::SeparatorText("External input");
    edit_vector("X / Y", linear_vector);
    ImGui::Checkbox("Apply at local point", &use_point);
    if (use_point) {
        edit_vector("Local X / Y (m)", local_point);
    }
    ImGui::SliderFloat("Duration", &duration, 0.01f, 3.0f, "%.2f s");
    ImGui::SliderFloat("Moment", &moment, -30, 30, "%.2f");
    const auto point = use_point ? std::optional(local_point) : std::nullopt;
    if (ImGui::Button("Force (N)")) {
        simulation.schedule({body, EffectKind::force, linear_vector, 0, point, duration});
    }
    ImGui::SameLine();
    if (ImGui::Button("Impulse (N s)")) {
        simulation.schedule({body, EffectKind::linear_impulse, linear_vector, 0, point, 0});
    }
    if (ImGui::Button("Torque (N m)")) {
        simulation.schedule({body, EffectKind::torque, {0, 0}, moment, {}, duration});
    }
    ImGui::SameLine();
    if (ImGui::Button("Angular impulse (N m s)")) {
        simulation.schedule({body, EffectKind::angular_impulse, {0, 0}, moment, {}, 0});
    }
}

}  // namespace balance::ui
