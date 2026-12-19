#ifndef BALANCE_CONTROLLER_HPP
#define BALANCE_CONTROLLER_HPP

#include "control/balance_analyzer.hpp"
#include "control/joint_controller.hpp"
#include "physics/physics_world.hpp"

#include <memory>

namespace balance::control {

struct SearchConfig {
    int max_depth = 2;
    int step_ticks = 18;
    int beam_width = 3;
};

struct RolloutResult {
    BalanceState state;
    float mean_effort = 0.f;
    int survived_ticks = 0;
    float min_xcom_margin = 0.f;
    std::shared_ptr<engine::physics::PhysicsWorld> world;
};

struct DecisionResult {
    Action action = Action::Stand;
    int evaluated_nodes = 0;
    double elapsed_ms = 0.0;
    float best_cost = 0.f;
};

class Predictor final {
public:
    static constexpr int horizon = 24;

    static std::expected<RolloutResult, std::string> rollout(
        const engine::physics::PhysicsWorld& world, const model::Human& human,
        engine::physics::BodyId platform_id, Action action, int ticks,
        float platform_target_angle = 0.f);

    static std::expected<BalanceState, std::string> predict(
        const engine::physics::PhysicsWorld& world, const model::Human& human,
        engine::physics::BodyId platform_id, Action action,
        float platform_target_angle = 0.f);
};

class BalanceController final {
public:
    static constexpr int decision_interval = 12;

    static float step_safety_cost(const BalanceState& state, float mean_effort);

    static float evaluate_cost(
        const BalanceState& state, float mean_effort, Action action, Action previous_action);

    static std::expected<DecisionResult, std::string> choose(
        const engine::physics::PhysicsWorld& world, const model::Human& human,
        engine::physics::BodyId platform_id, Action previous_action = Action::Stand,
        float platform_target_angle = 0.f, SearchConfig config = {});
};

}  // namespace balance::control

#endif // BALANCE_CONTROLLER_HPP
