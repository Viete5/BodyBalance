#include "control/balance_controller.hpp"

#include <TreeStructures/PriorityQueue/BinaryHeapStorage.hpp>
#include <TreeStructures/PriorityQueue/PriorityQueue.hpp>
#include <algorithm>

namespace balance::control {
namespace {

struct Candidate {
    Action action;
    float cost;
    bool operator==(const Candidate&) const = default;
};

int compare_cost(const Candidate& a, const Candidate& b) {
    return (a.cost > b.cost) - (a.cost < b.cost);
}

float cost(const BalanceState& state, Action action) {
    const auto square = [](float x) { return x * x; };
    const float risk = state.supported() ? std::max(0.f, 0.12f - state.margin) : 0.45f;
    return square(state.torso_angle) + 0.7f * square(state.velocity.x)
           + 0.25f * square(state.velocity.y) + 0.5f * square(risk)
           + (action == Action::Stand ? 0.f : 0.002f);
}

}  // namespace

std::expected<BalanceState, std::string> Predictor::predict(
    const engine::physics::PhysicsWorld& world, const model::Human& human, Action action) {
    auto restored = world.copy();
    if (!restored) return std::unexpected(restored.error());
    auto& branch = **restored;
    std::expected<BalanceState, std::string> state;
    for (int i = 0; i < horizon; ++i) {
        auto command = JointController::apply(branch, human, action);
        if (!command) return std::unexpected(command.error());
        branch.step();
        state = BalanceAnalyzer::analyze(branch, human);
        if (!state || state->fallen) break;
    }
    return state;
}

std::expected<Action, std::string> BalanceController::choose(
    const engine::physics::PhysicsWorld& world, const model::Human& human) {
    // Каждый прогноз начинается с одной и той же позы в независимой копии мира.
    PriorityQueue<Candidate> queue(new BinaryHeapStorage<Candidate>(compare_cost));
    for (Action action : {Action::Stand, Action::LeanLeft, Action::LeanRight, Action::Squat,
                          Action::ArmsLeft, Action::ArmsRight, Action::ShiftLeft, Action::ShiftRight}) {
        auto state = Predictor::predict(world, human, action);
        if (!state) return std::unexpected(state.error());
        if (!state->fallen) queue.push({action, cost(*state, action)});
    }
    return queue.empty() ? Action::Stand : queue.top().action;
}

}  // namespace balance::control
