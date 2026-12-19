#ifndef BALANCE_CONTROLLER_HPP
#define BALANCE_CONTROLLER_HPP

#include "control/balance_analyzer.hpp"
#include "control/joint_controller.hpp"
#include "physics/physics_world.hpp"

namespace balance::control {

class Predictor final {
public:
    static constexpr int horizon = 24;
    static std::expected<BalanceState, std::string> predict(
        const engine::physics::PhysicsWorld& world, const model::Human& human, Action action);
};

class BalanceController final {
public:
    static constexpr int decision_interval = 12;
    static std::expected<Action, std::string> choose(
        const engine::physics::PhysicsWorld& world, const model::Human& human);
};

}  // namespace balance::control

#endif // BALANCE_CONTROLLER_HPP
