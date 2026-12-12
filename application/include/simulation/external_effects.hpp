#ifndef EXTERNAL_EFFECTS_HPP
#define EXTERNAL_EFFECTS_HPP

#include "physics/physics_world.hpp"

#include <cstdint>
#include <optional>
#include <span>

namespace balance::simulation {

using EffectId = std::uint64_t;

enum class EffectKind { force, linear_impulse, torque, angular_impulse };

struct EffectCommand {
    engine::physics::BodyId body = -1;
    EffectKind kind = EffectKind::force;
    b2Vec2 vector{0, 0};
    float moment = 0;
    std::optional<b2Vec2> local_point;
    double duration_seconds = 0;
};

struct AppliedVector {
    EffectId id = 0;
    EffectKind kind = EffectKind::force;
    b2Vec2 point{0, 0};
    b2Vec2 vector{0, 0};
    double time = 0;
};

class ExternalEffects final {
public:
    EffectId schedule(const engine::physics::PhysicsWorld& world, const EffectCommand& command);
    bool cancel(EffectId id);
    void clear();
    void apply_before_step(engine::physics::PhysicsWorld& world);

    int pending_count() const { return effect_count; }
    // Представление действительно до следующего физического шага, очистки или уничтожения объекта.
    std::span<const AppliedVector> recent_vectors() const;

private:
    struct Pending {
        EffectId id = 0;
        EffectCommand command;
        double remaining = 0;
    };

    void record_vector(const AppliedVector& vector);

    // Активные записи занимают начало последовательностей в порядке добавления. Остальное место используем повторно.
    mutable_array_sequence<Pending> pending;
    mutable_array_sequence<AppliedVector> vectors;
    int effect_count = 0;
    int visible_count = 0;
    EffectId next_id = 1;
};

}  // namespace balance::simulation

#endif // EXTERNAL_EFFECTS_HPP
