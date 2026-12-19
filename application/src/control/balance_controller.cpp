#include "control/balance_controller.hpp"

#include <TreeStructures/PriorityQueue/BinaryHeapStorage.hpp>
#include <TreeStructures/PriorityQueue/PriorityQueue.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace balance::control {
namespace {

// Физические масштабы нормировки по правилу Брайсона (единицы СИ).
constexpr float L_ref = 0.10f;      // м: запас опоры CoM / XCoM
constexpr float theta_ref = 0.35f;  // рад: рабочий наклон корпуса
constexpr float omega_ref = 1.5f;   // рад/с: угловая скорость корпуса
constexpr float vx_ref = 0.50f;     // м/с: горизонтальная скорость ЦМ
constexpr float vy_up_ref = 0.40f;  // м/с: нежелательная скорость вверх

struct CostBreakdown {
    float safety = 0.f;
    float pose = 0.f;
    float action_penalty = 0.f;

    float total() const { return safety + pose + action_penalty; }
};

struct SearchNode {
    Action first_action = Action::Stand;
    Action last_action = Action::Stand;
    int depth = 0;
    float safety_accum = 0.f;
    float priority = 0.f;
    std::shared_ptr<engine::physics::PhysicsWorld> world;

    bool operator==(const SearchNode&) const = default;
};

struct FallbackCandidate {
    Action action = Action::Stand;
    int survived_ticks = -1;
    float abs_torso_angle = 0.f;
    float com_height = 0.f;
    float cost = 0.f;
};

int compare_node(const SearchNode& a, const SearchNode& b) {
    return (a.priority > b.priority) - (a.priority < b.priority);
}

float square(float x) {
    return x * x;
}

float compute_pose_scale(const BalanceState& state) {
    if (!state.supported() || state.xcom_margin <= 0.f) return 0.25f;
    if (state.xcom_margin >= 0.08f) return 1.0f;
    const float t = state.xcom_margin / 0.08f;
    return 0.25f + 0.75f * t;
}

CostBreakdown decompose_cost(
    const BalanceState& state, float mean_effort, Action action, Action previous_action) {
    const float safety = BalanceController::step_safety_cost(state, mean_effort);
    const float pose_scale = compute_pose_scale(state);
    const float vy_up = std::max(0.f, state.velocity.y);
    const float pose = pose_scale * (1.0f * square(state.torso_angle / theta_ref)
                                     + 0.6f * square(state.torso_angular_velocity / omega_ref))
                       + 1.2f * square(state.velocity.x / vx_ref)
                       + 0.4f * square(vy_up / vy_up_ref);
    const float switch_penalty = (action == previous_action) ? 0.f : 0.01f;
    const float neutral_tiebreak = (action == Action::Stand) ? 0.f : (0.02f * pose_scale);
    return {safety, pose, switch_penalty + neutral_tiebreak};
}

bool is_better_fallback(const RolloutResult& candidate, const FallbackCandidate& current) {
    if (candidate.survived_ticks != current.survived_ticks) {
        return candidate.survived_ticks > current.survived_ticks;
    }
    const float abs_angle = std::abs(candidate.state.torso_angle);
    if (abs_angle != current.abs_torso_angle) {
        return abs_angle < current.abs_torso_angle;
    }
    return candidate.state.com_height > current.com_height;
}

// Сглаживает одноточечное дребезжание контактов Box2D на подошвах для оценки риска в планировщике,
// не изменяя фактические контакты и телеметрию в BalanceState.
BalanceState with_functional_support(
    const engine::physics::PhysicsWorld& world, const model::Human& human,
    engine::physics::BodyId platform_id, const BalanceState& state) {
    if (!state.supported()) return state;
    auto platform_ref = world.body(platform_id);
    if (!platform_ref) return state;
    const b2Body* platform = *platform_ref;
    constexpr float clearance_eps = 0.008f;

    float eff_left = state.left;
    float eff_right = state.right;
    bool expanded = false;
    for (auto foot_type : {model::BodyPartType::LeftFoot, model::BodyPartType::RightFoot}) {
        auto id = human.body_id(foot_type);
        auto part = human.part(foot_type);
        if (!id || !part) continue;
        auto foot_ref = world.body(*id);
        if (!foot_ref) continue;
        const b2Body* foot = *foot_ref;
        const float hx = (*part)->width * 0.5f;
        const float hy = (*part)->height * 0.5f;
        for (float sx : {-hx, hx}) {
            const b2Vec2 corner_world = foot->GetWorldPoint({sx, -hy});
            const b2Vec2 corner_local = platform->GetLocalPoint(corner_world);
            const float clearance = corner_local.y - default_platform_half_height - 2.f * b2_polygonRadius;
            if (clearance <= clearance_eps && clearance >= -0.05f) {
                eff_left = std::min(eff_left, corner_world.x);
                eff_right = std::max(eff_right, corner_world.x);
                expanded = true;
            }
        }
    }
    if (!expanded) return state;
    BalanceState eval = state;
    eval.left = eff_left;
    eval.right = eff_right;
    eval.margin = std::min(eval.center.x - eff_left, eff_right - eval.center.x);
    eval.xcom_margin = std::min(eval.xcom_x - eff_left, eff_right - eval.xcom_x);
    return eval;
}

}  // namespace

float BalanceController::step_safety_cost(const BalanceState& state, float mean_effort) {
    const float com_risk = state.supported() ? std::max(0.f, 0.12f - state.margin) : 0.35f;
    const float xcom_risk = state.supported() ? std::max(0.f, 0.10f - state.xcom_margin) : 0.45f;
    const float single_foot_penalty =
        (state.left_foot_contact && state.right_foot_contact) ? 0.f : 0.25f;

    return 6.0f * square(xcom_risk / L_ref)
           + 2.5f * square(com_risk / L_ref)
           + single_foot_penalty
           + 0.15f * mean_effort;
}

float BalanceController::evaluate_cost(
    const BalanceState& state, float mean_effort, Action action, Action previous_action) {
    return decompose_cost(state, mean_effort, action, previous_action).total();
}

std::expected<RolloutResult, std::string> Predictor::rollout(
    const engine::physics::PhysicsWorld& world, const model::Human& human,
    engine::physics::BodyId platform_id, Action action, int ticks,
    float platform_target_angle) {
    if (ticks <= 0) {
        return std::unexpected("Число прогнозных шагов должно быть положительным");
    }
    auto copied = world.copy();
    if (!copied) return std::unexpected(copied.error());
    std::shared_ptr<engine::physics::PhysicsWorld> branch_owner(std::move(*copied));
    auto& branch = *branch_owner;

    RolloutResult result;
    result.world = std::move(branch_owner);
    float effort_sum = 0.f;
    int effort_samples = 0;
    bool has_supported_margin = false;
    const int joint_count = branch.joint_count();
    const float inv_dt = branch.inverse_step();

    for (int i = 0; i < ticks; ++i) {
        auto command = JointController::apply(branch, human, action);
        if (!command) return std::unexpected(command.error());
        auto platform = drive_platform(branch, platform_id, platform_target_angle);
        if (!platform) return std::unexpected(platform.error());
        branch.step();

        for (engine::physics::JointId j = 0; j < joint_count; ++j) {
            auto joint = branch.joint(j);
            if (!joint) return std::unexpected(joint.error());
            const float max_torque = (*joint)->GetMaxMotorTorque();
            if (max_torque > 0.f) {
                const float ratio = (*joint)->GetMotorTorque(inv_dt) / max_torque;
                effort_sum += ratio * ratio;
                ++effort_samples;
            }
        }

        auto state = BalanceAnalyzer::analyze(branch, human, platform_id);
        if (!state) return std::unexpected(state.error());
        result.state = std::move(*state);
        if (result.state.supported()) {
            result.min_xcom_margin = has_supported_margin
                ? std::min(result.min_xcom_margin, result.state.xcom_margin)
                : result.state.xcom_margin;
            has_supported_margin = true;
        }
        if (result.state.fallen) break;
        ++result.survived_ticks;
    }
    result.mean_effort = effort_samples > 0 ? (effort_sum / static_cast<float>(effort_samples)) : 0.f;
    return result;
}

std::expected<BalanceState, std::string> Predictor::predict(
    const engine::physics::PhysicsWorld& world, const model::Human& human,
    engine::physics::BodyId platform_id, Action action, float platform_target_angle) {
    auto result = rollout(world, human, platform_id, action, horizon, platform_target_angle);
    if (!result) return std::unexpected(result.error());
    return std::move(result->state);
}

std::expected<DecisionResult, std::string> BalanceController::choose(
    const engine::physics::PhysicsWorld& world, const model::Human& human,
    engine::physics::BodyId platform_id, Action previous_action,
    float platform_target_angle, SearchConfig config) {
    if (config.max_depth < 1) {
        return std::unexpected("Глубина поиска должна быть не меньше 1");
    }
    if (config.step_ticks < 1) {
        return std::unexpected("Длина шага поиска должна быть положительной");
    }
    if (config.beam_width < 1) {
        return std::unexpected("Ширина луча поиска должна быть положительной");
    }

    const auto start = std::chrono::steady_clock::now();
    DecisionResult decision;
    decision.action = Action::Stand;

    PriorityQueue<SearchNode> current_level(new BinaryHeapStorage<SearchNode>(compare_node));
    FallbackCandidate fallback;
    bool has_fallback = false;

    for (Action action : JointController::all_actions) {
        auto result = Predictor::rollout(
            world, human, platform_id, action, config.step_ticks, platform_target_angle);
        if (!result) return std::unexpected(result.error());
        ++decision.evaluated_nodes;
        if (result->state.fallen) {
            if (!has_fallback || is_better_fallback(*result, fallback)) {
                fallback = {
                    .action = action,
                    .survived_ticks = result->survived_ticks,
                    .abs_torso_angle = std::abs(result->state.torso_angle),
                    .com_height = result->state.com_height,
                    .cost = evaluate_cost(result->state, result->mean_effort, action, previous_action)
                };
                has_fallback = true;
            }
            continue;
        }

        const BalanceState eval_state = with_functional_support(*result->world, human, platform_id, result->state);
        const auto breakdown = decompose_cost(eval_state, result->mean_effort, action, previous_action);
        const float priority = breakdown.safety + 0.5f * breakdown.pose + breakdown.action_penalty;
        auto pushed = current_level.push({
            .first_action = action,
            .last_action = action,
            .depth = 1,
            .safety_accum = breakdown.safety,
            .priority = priority,
            .world = std::move(result->world)
        });
        if (!pushed) return std::unexpected(pushed.error());
    }

    bool has_best = false;
    SearchNode best;
    if (!current_level.empty()) {
        auto top = current_level.top();
        if (!top) return std::unexpected(top.error());
        best = **top;
        has_best = true;
    }

    for (int depth = 2; depth <= config.max_depth && !current_level.empty(); ++depth) {
        PriorityQueue<SearchNode> next_level(new BinaryHeapStorage<SearchNode>(compare_node));
        const auto expand_parent = [&](const SearchNode& parent) -> std::expected<void, std::string> {
            for (Action action : JointController::all_actions) {
                auto result = Predictor::rollout(
                    *parent.world, human, platform_id, action, config.step_ticks, platform_target_angle);
                if (!result) return std::unexpected(result.error());
                ++decision.evaluated_nodes;
                if (result->state.fallen) continue;

                const BalanceState eval_state = with_functional_support(*result->world, human, platform_id, result->state);
                const auto breakdown = decompose_cost(
                    eval_state, result->mean_effort, action, parent.last_action);
                const float safety_accum = 0.4f * parent.safety_accum + breakdown.safety;
                const float priority = safety_accum + breakdown.pose + breakdown.action_penalty;
                auto pushed = next_level.push({
                    .first_action = parent.first_action,
                    .last_action = action,
                    .depth = depth,
                    .safety_accum = safety_accum,
                    .priority = priority,
                    .world = std::move(result->world)
                });
                if (!pushed) return std::unexpected(pushed.error());
            }
            return {};
        };

        bool stand_expanded = false;
        for (int expanded = 0; expanded < config.beam_width && !current_level.empty(); ++expanded) {
            auto popped = current_level.pop();
            if (!popped) return std::unexpected(popped.error());
            if (depth == 2 && popped->first_action == Action::Stand) stand_expanded = true;
            if (auto ok = expand_parent(*popped); !ok) return std::unexpected(ok.error());
        }
        // Не отбрасываем нейтральную стойку в середине короткого переходного шага (например, Squat -> Stand).
        if (depth == 2 && !stand_expanded) {
            while (!current_level.empty()) {
                auto popped = current_level.pop();
                if (!popped) return std::unexpected(popped.error());
                if (popped->first_action == Action::Stand) {
                    if (auto ok = expand_parent(*popped); !ok) return std::unexpected(ok.error());
                    break;
                }
            }
        }

        if (next_level.empty()) break;
        auto top = next_level.top();
        if (!top) return std::unexpected(top.error());
        best = **top;
        has_best = true;
        current_level = std::move(next_level);
    }

    if (has_best) {
        decision.action = best.first_action;
        decision.best_cost = best.priority;
    } else if (has_fallback) {
        decision.action = fallback.action;
        decision.best_cost = fallback.cost;
    }
    const auto end = std::chrono::steady_clock::now();
    decision.elapsed_ms = std::chrono::duration<double, std::milli>(end - start).count();
    return decision;
}

}  // namespace balance::control
