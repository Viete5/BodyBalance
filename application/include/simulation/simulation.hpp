#ifndef SIMULATION_HPP
#define SIMULATION_HPP

#include "simulation/external_effects.hpp"

#include <memory>

namespace balance::simulation {

class Simulation final {
public:
    explicit Simulation(const engine::physics::WorldSettings& settings = {});
    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;

    void restart();
    void restart(engine::physics::WorldSettings settings);
    engine::physics::PhysicsWorld& world();
    const engine::physics::PhysicsWorld& world() const;
    engine::physics::BodyId platform_id() const { return support_body; }
    engine::physics::BodyId probe_id() const { return probe_body; }
    std::uint64_t revision() const { return world_revision; }

    void advance(double elapsed_seconds);
    void set_running(bool running);
    bool running() const { return is_running; }
    void request_step();
    void set_speed(double speed);
    double speed() const { return playback_speed; }

    EffectId schedule(const EffectCommand& command);
    bool cancel_effect(EffectId id);
    void clear_effects();
    const ExternalEffects& effects() const { return external_effects; }

private:
    int consume_time(double elapsed_seconds);

    std::unique_ptr<engine::physics::PhysicsWorld> live_world;
    engine::physics::BodyId support_body;
    engine::physics::BodyId probe_body;
    ExternalEffects external_effects;
    double remaining_time = 0;
    double playback_speed = 1;
    std::uint64_t world_revision = 0;
    bool is_running = false;
    bool step_requested = false;
};

}  // namespace balance::simulation

#endif // SIMULATION_HPP
