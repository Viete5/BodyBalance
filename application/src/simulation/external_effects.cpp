#include "simulation/external_effects.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace balance::simulation {
namespace {

bool is_continuous(EffectKind kind) {
    return kind == EffectKind::force || kind == EffectKind::torque;
}

bool uses_vector(EffectKind kind) {
    return kind == EffectKind::force || kind == EffectKind::linear_impulse;
}

void apply(b2Body& body, const EffectCommand& command, b2Vec2 point, b2Vec2 vector, float fraction) {
    switch (command.kind) {
        case EffectKind::force:
            body.ApplyForce(vector, point, true);
            break;
        case EffectKind::linear_impulse:
            body.ApplyLinearImpulse(vector, point, true);
            break;
        case EffectKind::torque:
            body.ApplyTorque(fraction * command.moment, true);
            break;
        case EffectKind::angular_impulse:
            body.ApplyAngularImpulse(command.moment, true);
            break;
    }
}

}  // namespace

EffectId ExternalEffects::schedule(const engine::physics::PhysicsWorld& world, const EffectCommand& command) {
    const bool continuous = is_continuous(command.kind);
    const bool linear = uses_vector(command.kind);
    if ((!continuous && !linear && command.kind != EffectKind::angular_impulse) ||
        (linear && !command.vector.IsValid()) || (!linear && !b2IsValid(command.moment)) ||
        (command.local_point && (!linear || !command.local_point->IsValid())) ||
        (continuous && (!std::isfinite(command.duration_seconds) || command.duration_seconds <= 0))) {
        throw std::invalid_argument("Invalid external effect");
    }
    const auto& body = world.body(command.body);
    if (body.GetType() != b2_dynamicBody || !body.IsEnabled()) {
        throw std::invalid_argument("An external effect requires an enabled dynamic body");
    }
    const auto id = next_id;
    const Pending effect{id, command, continuous ? command.duration_seconds : 0};
    if (effect_count == pending.get_length()) {
        pending.append(effect);
    } else {
        pending[effect_count] = effect;
    }
    ++effect_count;
    ++next_id;
    return id;
}

bool ExternalEffects::cancel(EffectId id) {
    for (int i = 0; i < effect_count; ++i) {
        if (pending[i].id == id) {
            --effect_count;
            for (int next = i; next < effect_count; ++next) {
                pending[next] = pending[next + 1];
            }
            return true;
        }
    }
    return false;
}

void ExternalEffects::clear() {
    effect_count = 0;
    visible_count = 0;
}

std::span<const AppliedVector> ExternalEffects::recent_vectors() const {
    if (visible_count == 0) {
        return {};
    }
    return {&vectors[0], static_cast<std::size_t>(visible_count)};
}

void ExternalEffects::record_vector(const AppliedVector& vector) {
    for (int i = 0; i < visible_count; ++i) {
        if (vectors[i].id == vector.id) {
            vectors[i] = vector;
            return;
        }
    }
    if (visible_count == vectors.get_length()) {
        vectors.append(vector);
    } else {
        vectors[visible_count] = vector;
    }
    ++visible_count;
}

void ExternalEffects::apply_before_step(engine::physics::PhysicsWorld& world) {
    const double now = world.time();
    const double dt = world.settings().step_seconds;
    constexpr double display_seconds = 0.23;
    int recent = 0;
    for (int i = 0; i < visible_count; ++i) {
        if (now - vectors[i].time < display_seconds) {
            vectors[recent++] = vectors[i];
        }
    }
    visible_count = recent;

    // Импульсы применяем один раз. Силы и моменты на последнем шаге учитываем пропорционально оставшемуся времени.
    int remaining_count = 0;
    for (int i = 0; i < effect_count; ++i) {
        auto effect = pending[i];
        const auto& command = effect.command;
        auto& body = world.body(command.body);
        const bool continuous = is_continuous(command.kind);
        const auto fraction = continuous ? static_cast<float>(std::min(effect.remaining / dt, 1.0)) : 1.0f;
        const b2Vec2 point = command.local_point ? body.GetWorldPoint(*command.local_point) : body.GetWorldCenter();
        const b2Vec2 vector = fraction * command.vector;
        apply(body, command, point, vector, fraction);
        if (uses_vector(command.kind)) {
            record_vector({effect.id, command.kind, point, vector, now});
        }
        if (continuous && effect.remaining > dt * (1 + 1e-10)) {
            effect.remaining -= dt;
            pending[remaining_count++] = effect;
        }
    }
    effect_count = remaining_count;
}

}  // namespace balance::simulation
