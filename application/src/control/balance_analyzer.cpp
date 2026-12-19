#include "control/balance_analyzer.hpp"

#include <algorithm>
#include <cmath>

namespace balance::control {

std::expected<void, std::string> drive_platform(
    engine::physics::PhysicsWorld& world, engine::physics::BodyId platform_id, float target_angle) {
    if (!std::isfinite(target_angle)) {
        return std::unexpected("Некорректный целевой угол платформы");
    }
    auto body = world.body(platform_id);
    if (!body) return std::unexpected(body.error());
    const float error = std::clamp(target_angle, -max_platform_angle, max_platform_angle)
                        - (*body)->GetAngle();
    constexpr float gain = 6.f;
    const float omega = std::abs(error) < 1e-4f
        ? 0.f
        : std::clamp(gain * error, -max_platform_angular_speed, max_platform_angular_speed);
    (*body)->SetAngularVelocity(omega);
    return {};
}

std::expected<BalanceState, std::string> BalanceAnalyzer::analyze(
    const engine::physics::PhysicsWorld& world, const model::Human& human,
    engine::physics::BodyId platform_id, float platform_half_height) {
    using Part = model::BodyPartType;
    if (!std::isfinite(platform_half_height) || platform_half_height < 0.f) {
        return std::unexpected("Некорректная полувысота платформы");
    }
    auto platform_ref = world.body(platform_id);
    if (!platform_ref) return std::unexpected(platform_ref.error());
    const b2Body* platform = *platform_ref;

    auto left_id = human.body_id(Part::LeftFoot);
    auto right_id = human.body_id(Part::RightFoot);
    if (!left_id) return std::unexpected(left_id.error());
    if (!right_id) return std::unexpected(right_id.error());
    auto left_foot = world.body(*left_id);
    auto right_foot = world.body(*right_id);
    if (!left_foot) return std::unexpected(left_foot.error());
    if (!right_foot) return std::unexpected(right_foot.error());

    BalanceState state;
    float mass = 0.f;
    const auto& vertices = human.graph().get_vertices();
    for (int i = 0; i < vertices.get_length(); ++i) {
        const Part type = vertices.at_unchecked(i);
        auto id = human.body_id(type);
        if (!id) return std::unexpected(id.error());
        auto body = world.body(*id);
        if (!body) return std::unexpected(body.error());
        const float m = (*body)->GetMass();
        mass += m;
        state.center += m * (*body)->GetWorldCenter();
        state.velocity += m * (*body)->GetLinearVelocity();
        if (type == Part::Torso) {
            state.torso_angle = (*body)->GetAngle();
            state.torso_angular_velocity = (*body)->GetAngularVelocity();
            const b2Vec2 torso_local = platform->GetLocalPoint((*body)->GetPosition());
            const float torso_height = torso_local.y - platform_half_height;
            state.fallen = torso_height < 0.48f || std::abs(state.torso_angle) > 1.25f;
        }
    }
    if (mass <= 0.f) {
        return std::unexpected("Масса модели должна быть положительной");
    }
    state.center *= 1.f / mass;
    state.velocity *= 1.f / mass;

    const b2Vec2 up = platform->GetWorldVector({0.f, 1.f});
    const b2Vec2 right = platform->GetWorldVector({1.f, 0.f});
    const b2Vec2 top_center = platform->GetWorldPoint({0.f, platform_half_height});
    if (std::abs(right.x) > 1e-4f) {
        const float s = (state.center.x - top_center.x) / right.x;
        state.center_projection = top_center + s * right;
    } else {
        state.center_projection = {state.center.x, top_center.y};
    }
    state.com_height = state.center.y - state.center_projection.y;

    const auto points = world.contact_points();
    for (int i = 0; i < points.get_length(); ++i) {
        const auto& p = points.at_unchecked(i);
        const bool platform_a = p.body_a == platform;
        if (!platform_a && p.body_b != platform) continue;
        const auto* part = platform_a ? p.body_b : p.body_a;
        if (part != *left_foot && part != *right_foot) {
            state.fallen = true;
            continue;
        }
        // ContactPoint::normal направлена от body_a к body_b; переводим к направлению от платформы к стопе.
        const b2Vec2 normal = platform_a ? p.normal : -p.normal;
        if (b2Dot(normal, up) < 0.5f) continue;

        if (part == *left_foot) state.left_foot_contact = true;
        if (part == *right_foot) state.right_foot_contact = true;

        if (!state.supported()) {
            state.left = state.right = p.position.x;
            state.support_left = state.support_right = p.position;
        } else {
            if (p.position.x < state.left) {
                state.left = p.position.x;
                state.support_left = p.position;
            }
            if (p.position.x > state.right) {
                state.right = p.position.x;
                state.support_right = p.position;
            }
        }
        state.contacts.append(p.position);
    }

    const float g = std::abs(world.settings().gravity.y);
    const float h = std::max(0.25f, state.com_height);
    const float omega0 = g > 1e-4f ? std::sqrt(g / h) : 0.f;
    state.xcom_x = omega0 > 1e-4f ? (state.center.x + state.velocity.x / omega0) : state.center.x;
    if (state.supported()) {
        state.margin = std::min(state.center.x - state.left, state.right - state.center.x);
        state.xcom_margin = std::min(state.xcom_x - state.left, state.right - state.xcom_x);
    }
    return state;
}

}  // namespace balance::control
