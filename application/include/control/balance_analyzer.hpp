#ifndef BALANCE_ANALYZER_HPP
#define BALANCE_ANALYZER_HPP

#include "model/human.hpp"

namespace balance::control {

struct BalanceState {
    b2Vec2 center{0, 0};
    b2Vec2 velocity{0, 0};
    mutable_array_sequence<b2Vec2> contacts;
    float left = 0, right = 0;
    float margin = 0;
    float torso_angle = 0;
    bool fallen = false;

    bool supported() const { return contacts.get_length() > 0; }
};

class BalanceAnalyzer final {
public:
    static std::expected<BalanceState, std::string> analyze(
        const engine::physics::PhysicsWorld& world, const model::Human& human);
};

}  // namespace balance::control

#endif // BALANCE_ANALYZER_HPP
