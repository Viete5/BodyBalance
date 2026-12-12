#include "ui/simulation_panel.hpp"
#include "simulation/simulation.hpp"
#include "ui/scene_viewport.hpp"

#include <imgui.h>

namespace balance::ui {
namespace {

void draw_simulation_controls(simulation::Simulation& simulation) {
    if (ImGui::Button(simulation.running() ? "Pause" : "Run")) {
        simulation.set_running(!simulation.running());
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(simulation.running());
    if (ImGui::Button("Step")) {
        simulation.request_step();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Restart")) {
        simulation.restart();
    }
    float speed = static_cast<float>(simulation.speed());
    if (ImGui::SliderFloat("Speed", &speed, 0.1f, 2, "%.2fx")) {
        simulation.set_speed(speed);
    }
    const auto& world = simulation.world();
    ImGui::Text("%.2f s  /  tick %llu  /  %.0f Hz", world.time(),
                static_cast<unsigned long long>(world.ticks()), 1 / world.settings().step_seconds);
}

void draw_view_settings(SceneViewport& viewport) {
    ImGui::SeparatorText("Viewport");
    auto layers = viewport.debug_layers();
    ImGui::Checkbox("Joints", &layers.joints);
    ImGui::SameLine();
    ImGui::Checkbox("Centers", &layers.centers);
    ImGui::SameLine();
    ImGui::Checkbox("Contacts", &layers.contacts);
    ImGui::Checkbox("Velocity", &layers.velocities);
    ImGui::SameLine();
    ImGui::Checkbox("Applied vectors", &layers.arrows);
    viewport.set_debug_layers(layers);
    if (ImGui::Button("Reset camera")) {
        viewport.reset_camera();
    }
}

}  // namespace

void SimulationPanel::draw(simulation::Simulation& simulation, SceneViewport& viewport,
                           float width, float height) {
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({width, height});
    constexpr auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                           ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("BodyBalance controls", nullptr, flags);
    ImGui::SeparatorText("Simulation");
    draw_simulation_controls(simulation);
    viewport.sync_world(simulation.revision());
    draw_view_settings(viewport);

    ImGui::SeparatorText("World");
    auto& world = simulation.world();
    const auto gravity = world.settings().gravity;
    float xy[] = {gravity.x, gravity.y};
    if (ImGui::SliderFloat2("Gravity", xy, -25, 25, "%.2f m/s^2")) {
        world.set_gravity({xy[0], xy[1]});
    }
    inspector.draw(simulation, viewport);
    if (const int active = simulation.effects().pending_count(); active > 0) {
        ImGui::Text("Active effects: %d", active);
        ImGui::SameLine();
        if (ImGui::Button("Clear effects")) {
            simulation.clear_effects();
        }
    }
    ImGui::End();
}

}  // namespace balance::ui
