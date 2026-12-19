#include "ui/simulation_panel.hpp"

#include <imgui.h>

namespace balance::ui {
namespace {

using namespace engine::graphics;
constexpr Color gold{1.f, 0.75f, 0.24f};
constexpr Color mint{0.20f, 0.90f, 0.67f};

const char* action_name(control::Action action) {
    using enum control::Action;
    switch (action) {
        case Stand: return "Стойка";
        case LeanLeft: return "Наклон влево";
        case LeanRight: return "Наклон вправо";
        case Squat: return "Приседание";
        case ArmsLeft: return "Руки влево";
        case ArmsRight: return "Руки вправо";
        case ShiftLeft: return "Перенос веса влево";
        case ShiftRight: return "Перенос веса вправо";
    }
    return "";
}

Point2 point(b2Vec2 p) { return {p.x, p.y}; }

void draw_body(Renderer2D& renderer, const b2Body& body, Color color) {
    const auto* shape = body.GetFixtureList()->GetShape();
    if (shape->GetType() == b2Shape::e_circle) {
        const auto& circle = *static_cast<const b2CircleShape*>(shape);
        renderer.circle(point(body.GetWorldPoint(circle.m_p)), circle.m_radius, color, true);
    } else if (shape->GetType() == b2Shape::e_polygon) {
        const auto& polygon = *static_cast<const b2PolygonShape*>(shape);
        Point2 corners[b2_maxPolygonVertices];
        for (int i = 0; i < polygon.m_count; ++i) {
            corners[i] = point(body.GetWorldPoint(polygon.m_vertices[i]));
        }
        renderer.polygon({corners, static_cast<std::size_t>(polygon.m_count)}, color, true);
    }
}

}  // namespace

void SimulationPanel::draw_model(Renderer2D& renderer, const simulation::Simulation& simulation) {
    const auto& world = simulation.world().native();
    const auto& state = simulation.state();
    for (auto* body = world.GetBodyList(); body; body = body->GetNext()) {
        const Color color = body->GetType() == b2_staticBody ? Color{0.15f, 0.21f, 0.29f}
                                                            : Color{0.63f, 0.81f, 1.f};
        draw_body(renderer, *body, color);
    }
    for (auto* joint = world.GetJointList(); joint; joint = joint->GetNext()) {
        const auto anchor = point(joint->GetAnchorA());
        renderer.circle(anchor, 0.037f, {0.63f, 0.81f, 1.f}, true);
        renderer.circle(anchor, 0.021f, {0.13f, 0.28f, 0.50f}, true);
    }

    // Опора определяется фактическими контактами, в том числе при отрыве одной стопы.
    if (state.supported()) {
        const Point2 band[] = {{state.left, 0}, {state.right, 0}, {state.right, -0.02f}, {state.left, -0.02f}};
        renderer.polygon(band, mint, true);
        for (int i = 0; i < state.contacts.get_length(); ++i)
            renderer.circle({state.contacts[i].x, 0}, 0.016f, mint, true);
    }
    const auto center = point(state.center);
    for (float y = 0; y < center.y; y += 0.044f)
        renderer.line({center.x, y}, {center.x, y + 0.022f}, gold);
    renderer.circle(center, 0.039f, {0.08f, 0.12f, 0.18f}, true);
    renderer.circle(center, 0.028f, gold, true);
    renderer.circle({center.x, 0}, 0.013f, gold, true);
}

Command SimulationPanel::draw(const simulation::Simulation& simulation) {
    Command command = Command::None;
    const auto& state = simulation.state();
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({width, ImGui::GetIO().DisplaySize.y});
    ImGui::Begin("BodyBalance", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    ImGui::SetWindowFontScale(1.35f);
    ImGui::TextUnformatted("Равновесие");
    ImGui::SetWindowFontScale(1);
    ImGui::TextDisabled("%s   /   %.2f с", simulation.running() ? "Симуляция" : "Пауза", simulation.world().time());
    ImGui::Spacing();
    ImGui::TextDisabled("Действие");
    ImGui::TextUnformatted(state.fallen ? "Падение" : action_name(simulation.action()));
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    const ImVec2 half{(ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2, 34};
    if (ImGui::Button(simulation.running() ? "Пауза" : "Пуск", half)) command = Command::Toggle;
    ImGui::SameLine();
    ImGui::BeginDisabled(simulation.running());
    if (ImGui::Button("Шаг", half)) command = Command::Step;
    ImGui::EndDisabled();
    if (ImGui::Button("Перезапуск", {-1, 32})) command = Command::Restart;
    ImGui::Spacing();
    ImGui::TextDisabled("Толчок в корпус, 20 Н·с");
    if (ImGui::Button("Влево", half)) command = Command::PushLeft;
    ImGui::SameLine();
    if (ImGui::Button("Вправо", half)) command = Command::PushRight;
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::TextColored({gold.r, gold.g, gold.b, 1}, "Центр масс");
    ImGui::TextColored({mint.r, mint.g, mint.b, 1}, "Область опоры");
    if (state.supported()) ImGui::Text("Запас опоры   %+.1f см", 100 * state.margin);
    else ImGui::TextDisabled("Нет контактов стоп");
    ImGui::End();
    return command;
}

}  // namespace balance::ui
