#include "control/balance_analyzer.hpp"

#include <algorithm>
#include <cmath>

namespace balance::control {

std::expected<BalanceState, std::string> BalanceAnalyzer::analyze(
    const engine::physics::PhysicsWorld& world, const model::Human& human) {
    using Part = model::BodyPartType;
    BalanceState state;
    float mass = 0;
    const auto& vertices = human.graph().get_vertices();
    auto left = world.body(human.body_id(Part::LeftFoot));
    auto right = world.body(human.body_id(Part::RightFoot));
    if (!left) return std::unexpected(left.error());
    if (!right) return std::unexpected(right.error());
    for (int i = 0; i < vertices.get_length(); ++i) {
        auto body = world.body(human.body_id(vertices[i]));
        if (!body) return std::unexpected(body.error());
        const float m = (*body)->GetMass();
        mass += m;
        state.center += m * (*body)->GetWorldCenter();
        state.velocity += m * (*body)->GetLinearVelocity();
        if (vertices[i] == Part::Torso) {
            state.torso_angle = (*body)->GetAngle();
            state.fallen = (*body)->GetPosition().y < 0.60f || std::abs(state.torso_angle) > 1.25f;
        }
    }
    state.center *= 1 / mass;
    state.velocity *= 1 / mass;

    // В мире MVP единственное статическое тело — горизонтальный пол.
    const auto points = world.contact_points();
    for (int i = 0; i < points.get_length(); ++i) {
        const auto& p = points[i];
        const bool floor_a = p.body_a->GetType() == b2_staticBody;
        if (!floor_a && p.body_b->GetType() != b2_staticBody) continue;
        const auto* part = floor_a ? p.body_b : p.body_a;
        if (part != *left && part != *right) {
            state.fallen = true;
            continue;
        }
        if ((floor_a ? p.normal.y : -p.normal.y) < 0.5f) continue;
        if (!state.supported()) state.left = state.right = p.position.x;
        state.contacts.append(p.position);
        state.left = std::min(state.left, p.position.x);
        state.right = std::max(state.right, p.position.x);
    }
    if (state.supported()) {
        state.margin = std::min(state.center.x - state.left, state.right - state.center.x);
    }
    return state;
}

}  // namespace balance::control
