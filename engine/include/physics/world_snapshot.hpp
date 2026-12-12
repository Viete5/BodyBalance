#ifndef WORLD_SNAPSHOT_HPP
#define WORLD_SNAPSHOT_HPP

#include "physics/physics_world.hpp"

#include <memory>
#include <variant>

namespace engine::physics {

class WorldSnapshot {
public:
    WorldSnapshot(const WorldSnapshot&) = default;
    WorldSnapshot& operator=(const WorldSnapshot&) = default;

    // Снимок делается между физическими шагами, после очистки сил.
    static WorldSnapshot capture(const PhysicsWorld& world);
    // Новый мир сохраняет идентификаторы тел и суставов.
    std::unique_ptr<PhysicsWorld> restore() const;

private:
    WorldSnapshot() = default;

    using Shape = std::variant<b2CircleShape, b2PolygonShape, b2EdgeShape>;

    struct FixtureState {
        Shape shape;
        b2FixtureDef material;
    };

    struct BodyState {
        b2BodyDef definition;
        b2MassData mass{};
        mutable_array_sequence<FixtureState> fixtures;
    };

    struct RevoluteState {
        BodyId body_a = 0;
        BodyId body_b = 0;
        b2RevoluteJointDef definition;
    };

    WorldSettings world_settings;
    std::uint64_t tick_count = 0;
    mutable_array_sequence<BodyState> bodies;
    mutable_array_sequence<RevoluteState> joints;
};

}  // namespace engine::physics

#endif // WORLD_SNAPSHOT_HPP
