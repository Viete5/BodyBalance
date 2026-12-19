#ifndef SIMULATION_HPP
#define SIMULATION_HPP

#include "control/balance_controller.hpp"

namespace balance::simulation {

class Simulation final {
public:
    static constexpr float platform_half_height = control::default_platform_half_height;
    static constexpr float max_platform_angle = control::max_platform_angle;
    static constexpr float max_platform_angular_speed = control::max_platform_angular_speed;

    static engine::physics::WorldSettings default_settings() {
        return {.velocity_iterations = 64, .position_iterations = 12, .allow_sleep = false,
                .continuous_physics = false};
    }

    std::expected<void, std::string> initialize(engine::physics::WorldSettings settings = default_settings());
    std::expected<void, std::string> restart();
    std::expected<void, std::string> push(float impulse);
    std::expected<void, std::string> set_platform_angle(float radians);
    std::expected<void, std::string> set_search_depth(int depth);

    std::expected<void, std::string> step();
    std::expected<void, std::string> advance(double elapsed_seconds);
    bool running() const { return is_running; }
    void set_running(bool running) { is_running = running; }
    control::Action action() const { return selected; }
    const control::BalanceState& state() const { return balance; }
    float target_platform_angle() const { return platform_target_angle; }
    float platform_angle() const;
    const control::SearchConfig& search_config() const { return planner_config; }
    const control::DecisionResult& last_decision() const { return last_decision_stats; }

    engine::physics::PhysicsWorld& world() { return *live_world; }
    const engine::physics::PhysicsWorld& world() const { return *live_world; }
    const model::Human& human() const { return *person; }
    engine::physics::BodyId platform_id() const { return support_body; }

private:
    std::expected<void, std::string> refresh_state();

    control::Action selected = control::Action::Stand;
    control::BalanceState balance;
    control::SearchConfig planner_config;
    control::DecisionResult last_decision_stats;
    float platform_target_angle = 0.f;
    int ticks_remaining = 0;
    bool is_running = false;
    double remaining_time = 0;
    std::unique_ptr<engine::physics::PhysicsWorld> live_world;
    std::unique_ptr<model::Human> person;
    engine::physics::BodyId support_body = -1;
};

}  // namespace balance::simulation

#endif // SIMULATION_HPP
