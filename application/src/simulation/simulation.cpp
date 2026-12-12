#include "simulation/simulation.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace balance::simulation {

Simulation::Simulation(const engine::physics::WorldSettings& settings) {
    restart(settings);
}

void Simulation::restart() {
    restart(world().settings());
}

void Simulation::restart(engine::physics::WorldSettings settings) {
    auto next = std::make_unique<engine::physics::PhysicsWorld>(settings);
    b2BodyDef platform;
    platform.position.Set(0, -0.18f);
    b2FixtureDef surface;
    surface.friction = 0.6f;
    const auto platform_id = next->add_box(platform, {8, 0.18f}, surface);

    b2BodyDef probe;
    probe.type = b2_dynamicBody;
    probe.position.Set(0, 3.4f);
    probe.angle = 0.15f;
    b2FixtureDef material;
    material.density = 1;
    material.friction = 0.6f;
    const auto probe_id = next->add_box(probe, {0.5f, 0.45f}, material);

    // Заменяем мир после создания обоих тел и сбрасываем состояние предыдущего запуска.
    live_world = std::move(next);
    support_body = platform_id;
    probe_body = probe_id;
    remaining_time = 0;
    external_effects.clear();
    step_requested = false;
    ++world_revision;
}

engine::physics::PhysicsWorld& Simulation::world() { return *live_world; }
const engine::physics::PhysicsWorld& Simulation::world() const { return *live_world; }

void Simulation::set_running(bool running) {
    is_running = running;
    if (running) {
        step_requested = false;
    }
}

void Simulation::request_step() {
    if (!is_running) {
        step_requested = true;
    }
}

void Simulation::set_speed(double speed) {
    if (!std::isfinite(speed) || speed <= 0 || speed > 4) {
        throw std::invalid_argument("Simulation speed must be in (0, 4]");
    }
    playback_speed = speed;
}

int Simulation::consume_time(double elapsed_seconds) {
    if (!std::isfinite(elapsed_seconds) || elapsed_seconds <= 0) {
        return 0;
    }
    constexpr double max_ticks_per_frame = 8;
    const double dt = world().settings().step_seconds;
    // Сохраняем дробный остаток времени и отбрасываем шаги сверх лимита кадра.
    remaining_time += std::min(elapsed_seconds, 0.25) * playback_speed;
    const double due = std::floor(remaining_time / dt + 1e-10);
    remaining_time = std::max(0.0, remaining_time - due * dt);
    return static_cast<int>(std::min(due, max_ticks_per_frame));
}

void Simulation::advance(double elapsed_seconds) {
    const int steps = is_running ? consume_time(elapsed_seconds) : (step_requested ? 1 : 0);
    step_requested = false;
    for (int i = 0; i < steps; ++i) {
        external_effects.apply_before_step(world());
        world().step();
    }
}

EffectId Simulation::schedule(const EffectCommand& command) {
    return external_effects.schedule(world(), command);
}

bool Simulation::cancel_effect(EffectId id) { return external_effects.cancel(id); }
void Simulation::clear_effects() { external_effects.clear(); }

}  // namespace balance::simulation
