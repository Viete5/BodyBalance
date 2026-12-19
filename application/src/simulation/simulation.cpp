#include "simulation/simulation.hpp"

#include <algorithm>
#include <cmath>

namespace balance::simulation {

std::expected<void, std::string> Simulation::initialize(engine::physics::WorldSettings settings) {
    if (live_world && world().native().IsLocked()) {
        return std::unexpected("Перезапуск доступен только между шагами");
    }
    auto next = engine::physics::PhysicsWorld::create(settings);
    if (!next) return std::unexpected(next.error());
    b2BodyDef platform;
    platform.position.Set(0, -0.18f);
    b2FixtureDef surface;
    surface.friction = 0.9f;
    const auto floor = (*next)->add_box(platform, {8, 0.18f}, surface);
    if (!floor) return std::unexpected(floor.error());
    auto created = model::Human::create(**next);
    if (!created) return std::unexpected(created.error());

    auto initial = control::BalanceAnalyzer::analyze(**next, *created);
    if (!initial) return std::unexpected(initial.error());

    // Заменяем мир только после успешной сборки всей модели.
    person = std::make_unique<model::Human>(std::move(*created));
    live_world = std::move(*next);
    support_body = *floor;
    balance = *initial;
    ticks_remaining = 0;
    selected = control::Action::Stand;
    remaining_time = 0;
    is_running = false;
    return {};
}

std::expected<void, std::string> Simulation::restart() {
    if (!live_world) return std::unexpected("Симуляция не инициализирована");
    return initialize(world().settings());
}

std::expected<void, std::string> Simulation::push(float impulse) {
    if (!live_world) return std::unexpected("Симуляция не инициализирована");
    if (!std::isfinite(impulse)) return std::unexpected("Некорректный импульс");
    auto torso = world().body(human().body_id(model::BodyPartType::Torso));
    if (!torso) return std::unexpected(torso.error());
    if (world().native().IsLocked()) return std::unexpected("Толчок доступен только между шагами");
    (*torso)->ApplyLinearImpulseToCenter({impulse, 0}, true);
    ticks_remaining = 0;
    return refresh_state();
}

std::expected<void, std::string> Simulation::step() {
    if (!live_world) return std::unexpected("Симуляция не инициализирована");
    if (world().native().IsLocked()) return std::unexpected("Физический шаг уже выполняется");
    if (!balance.fallen && ticks_remaining == 0) {
        auto choice = control::BalanceController::choose(world(), human());
        if (!choice) return std::unexpected(choice.error());
        selected = *choice;
        ticks_remaining = control::BalanceController::decision_interval;
    }
    if (!balance.fallen) {
        auto result = control::JointController::apply(world(), human(), selected);
        if (!result) return result;
        --ticks_remaining;
    }
    world().step();
    return refresh_state();
}

std::expected<void, std::string> Simulation::refresh_state() {
    auto current = control::BalanceAnalyzer::analyze(world(), human());
    if (!current) return std::unexpected(current.error());
    // После падения сохраняем пассивный режим до перезапуска.
    current->fallen |= balance.fallen;
    if (current->fallen && !balance.fallen) {
        for (int i = 0; i < world().joint_count(); ++i) {
            auto joint = world().joint(i);
            if (!joint) return std::unexpected(joint.error());
            (*joint)->EnableMotor(false);
        }
    }
    balance = *current;
    return {};
}

std::expected<void, std::string> Simulation::advance(double elapsed_seconds) {
    if (!live_world) return std::unexpected("Симуляция не инициализирована");
    if (world().native().IsLocked()) return std::unexpected("Физический шаг уже выполняется");
    if (!std::isfinite(elapsed_seconds) || elapsed_seconds < 0) {
        return std::unexpected("Время кадра должно быть конечным и неотрицательным");
    }
    if (!is_running) return {};
    const double dt = world().settings().step_seconds;
    remaining_time += std::min(elapsed_seconds, 0.25);
    const double due = std::floor(remaining_time / dt + 1e-10);
    remaining_time = std::max(0.0, remaining_time - due * dt);
    for (int i = 0; i < std::min(8.0, due); ++i) {
        if (auto result = step(); !result) return result;
    }
    return {};
}

}  // namespace balance::simulation
