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
    platform.type = b2_kinematicBody;
    platform.position.Set(0.f, -platform_half_height);
    b2FixtureDef surface;
    surface.friction = 0.9f;
    const auto floor = (*next)->add_box(platform, {8.f, platform_half_height}, surface);
    if (!floor) return std::unexpected(floor.error());
    auto created = model::Human::create(**next);
    if (!created) return std::unexpected(created.error());

    auto initial = control::BalanceAnalyzer::analyze(**next, *created, *floor, platform_half_height);
    if (!initial) return std::unexpected(initial.error());

    // Заменяем мир только после успешной сборки всей модели.
    person = std::make_unique<model::Human>(std::move(*created));
    live_world = std::move(*next);
    support_body = *floor;
    balance = std::move(*initial);
    platform_target_angle = 0.f;
    last_decision_stats = {};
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
    auto id = human().body_id(model::BodyPartType::Torso);
    if (!id) return std::unexpected(id.error());
    auto torso = world().body(*id);
    if (!torso) return std::unexpected(torso.error());
    if (world().native().IsLocked()) return std::unexpected("Толчок доступен только между шагами");
    (*torso)->ApplyLinearImpulseToCenter({impulse, 0}, true);
    ticks_remaining = 0;
    return refresh_state();
}

std::expected<void, std::string> Simulation::set_platform_angle(float radians) {
    if (!live_world) return std::unexpected("Симуляция не инициализирована");
    if (world().native().IsLocked()) {
        return std::unexpected("Угол платформы можно менять только между шагами");
    }
    if (!std::isfinite(radians)) return std::unexpected("Некорректный угол платформы");
    if (std::abs(radians) > max_platform_angle) {
        return std::unexpected("Угол платформы выходит за допустимые пределы");
    }
    if (std::abs(radians - platform_target_angle) > 1e-6f) {
        platform_target_angle = radians;
        ticks_remaining = 0;
    }
    return {};
}

std::expected<void, std::string> Simulation::set_search_depth(int depth) {
    if (depth < 1 || depth > 3) {
        return std::unexpected("Глубина поиска должна быть от 1 до 3");
    }
    if (planner_config.max_depth != depth) {
        planner_config.max_depth = depth;
        ticks_remaining = 0;
    }
    return {};
}

float Simulation::platform_angle() const {
    if (!live_world) return 0.f;
    auto body = live_world->body(support_body);
    return body ? (*body)->GetAngle() : 0.f;
}

std::expected<void, std::string> Simulation::step() {
    if (!live_world) return std::unexpected("Симуляция не инициализирована");
    if (world().native().IsLocked()) return std::unexpected("Физический шаг уже выполняется");
    if (!balance.fallen && ticks_remaining == 0) {
        auto choice = control::BalanceController::choose(
            world(), human(), support_body, selected, platform_target_angle, planner_config);
        if (!choice) return std::unexpected(choice.error());
        selected = choice->action;
        last_decision_stats = *choice;
        ticks_remaining = control::BalanceController::decision_interval;
    }
    if (!balance.fallen) {
        auto result = control::JointController::apply(world(), human(), selected);
        if (!result) return result;
        --ticks_remaining;
    }
    if (auto drive = control::drive_platform(world(), support_body, platform_target_angle); !drive) {
        return drive;
    }
    world().step();
    return refresh_state();
}

std::expected<void, std::string> Simulation::refresh_state() {
    auto current = control::BalanceAnalyzer::analyze(world(), human(), support_body, platform_half_height);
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
    balance = std::move(*current);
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
