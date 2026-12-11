#pragma once

#include "balance/world.hpp"

#include <variant>

namespace balance {

class WorldSnapshot {
public:
    WorldSnapshot(const WorldSnapshot&) = default;
    WorldSnapshot& operator=(const WorldSnapshot&) = default;

private:
    friend class PhysicsWorld;
    WorldSnapshot() = default;

    using Shape = std::variant<b2CircleShape, b2PolygonShape, b2EdgeShape>;

    struct FixtureState {
        Shape shape;
        b2FixtureDef material;  // shape and user data are supplied separately.
    };

    struct BodyState {
        b2BodyDef definition;
        b2MassData mass{};
        mutable_array_sequence<FixtureState> fixtures;
    };

    struct RevoluteState {
        BodyId body_a = 0;
        BodyId body_b = 0;
        b2RevoluteJointDef definition;  // Body pointers are assigned on restore.
    };

    b2Vec2 gravity_{0, 0};
    std::uint64_t ticks_ = 0;
    bool allow_sleep_ = true;
    bool warm_starting_ = true;
    bool continuous_ = true;
    mutable_array_sequence<BodyState> bodies_;
    mutable_array_sequence<RevoluteState> joints_;
};

}  // namespace balance
