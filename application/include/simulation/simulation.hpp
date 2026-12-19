#ifndef SIMULATION_HPP
#define SIMULATION_HPP

#include "control/balance_controller.hpp"

namespace balance::simulation {

class Simulation final {
public:
    static engine::physics::WorldSettings default_settings() {
        return {.velocity_iterations = 64, .position_iterations = 12, .allow_sleep = false,
                .continuous_physics = false};
    }

    std::expected<void, std::string> initialize(engine::physics::WorldSettings settings = default_settings());
    std::expected<void, std::string> restart();
    std::expected<void, std::string> push(float impulse);

    std::expected<void, std::string> step();
    std::expected<void, std::string> advance(double elapsed_seconds);
    bool running() const { return is_running; }
    void set_running(bool running) { is_running = running; }
    control::Action action() const { return selected; }
    const control::BalanceState& state() const { return balance; }

    engine::physics::PhysicsWorld& world() { return *live_world; }
    const engine::physics::PhysicsWorld& world() const { return *live_world; }
    const model::Human& human() const { return *person; }
    engine::physics::BodyId platform_id() const { return support_body; }

private:
    std::expected<void, std::string> refresh_state();

    control::Action selected = control::Action::Stand;
    control::BalanceState balance;
    int ticks_remaining = 0;
    bool is_running = false;
    double remaining_time = 0;
    std::unique_ptr<engine::physics::PhysicsWorld> live_world;
    std::unique_ptr<model::Human> person;
    engine::physics::BodyId support_body = -1;
};

}  // namespace balance::simulation

#endif // SIMULATION_HPP
