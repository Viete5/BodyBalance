#include "control/balance_controller.hpp"

#include <TreeStructures/PriorityQueue/BinaryHeapStorage.hpp>
#include <TreeStructures/PriorityQueue/PriorityQueue.hpp>

#include <algorithm>
#include <chrono>
#include <utility>

namespace balance::control {
namespace {

struct SearchNode {
    Action first_action = Action::Stand;
    Action last_action = Action::Stand;
    int depth = 0;
    float path_cost = 0.f;
    float priority = 0.f;
    std::shared_ptr<engine::physics::PhysicsWorld> world;

    bool operator==(const SearchNode&) const = default;
};

int compare_node(const SearchNode& a, const SearchNode& b) {
    return (a.priority > b.priority) - (a.priority < b.priority);
}

float square(float x) {
    return x * x;
}

}  // namespace

float BalanceController::evaluate_cost(
    const BalanceState& state, float mean_effort, Action action, Action previous_action) {
    const float com_risk = state.supported() ? std::max(0.f, 0.12f - state.margin) : 0.45f;
    const float xcom_risk = state.supported() ? std::max(0.f, 0.10f - state.xcom_margin) : 0.55f;
    const float single_foot_penalty = (state.left_foot_contact && state.right_foot_contact) ? 0.f : 0.004f;
    const float switch_penalty = action == previous_action ? 0.f : 0.0005f;
    const float neutral_tiebreak = action == Action::Stand ? 0.f : 0.002f;

    return square(state.torso_angle)
           + 0.18f * square(state.torso_angular_velocity)
           + 0.85f * square(state.velocity.x)
           + 0.25f * square(state.velocity.y)
           + 0.5f * square(com_risk)
           + 0.8f * square(xcom_risk)
           + 0.015f * mean_effort
           + single_foot_penalty
           + switch_penalty
           + neutral_tiebreak;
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
        if (result.state.fallen) break;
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
    for (Action action : JointController::all_actions) {
        auto result = Predictor::rollout(
            world, human, platform_id, action, config.step_ticks, platform_target_angle);
        if (!result) return std::unexpected(result.error());
        ++decision.evaluated_nodes;
        if (result->state.fallen) continue;

        const float step_cost = evaluate_cost(result->state, result->mean_effort, action, previous_action);
        auto pushed = current_level.push({
            .first_action = action,
            .last_action = action,
            .depth = 1,
            .path_cost = step_cost,
            .priority = step_cost,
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

                const float step_cost = evaluate_cost(
                    result->state, result->mean_effort, action, parent.last_action);
                const float total_cost = 0.35f * parent.path_cost + step_cost;
                auto pushed = next_level.push({
                    .first_action = parent.first_action,
                    .last_action = action,
                    .depth = depth,
                    .path_cost = total_cost,
                    .priority = total_cost,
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
    }
    const auto end = std::chrono::steady_clock::now();
    decision.elapsed_ms = std::chrono::duration<double, std::milli>(end - start).count();
    return decision;
}

}  // namespace balance::control
