#ifndef JOINT_CONTROLLER_HPP
#define JOINT_CONTROLLER_HPP

#include "model/human.hpp"

#include <array>

namespace balance::control {

enum class Action {
    Stand,
    LeanLeft,
    LeanRight,
    Squat,
    DeepSquat,
    ArmsLeft,
    ArmsRight,
    ShiftLeft,
    ShiftRight,
    SlopeLeft,
    SlopeRight,
    CounterLeft,
    CounterRight
};

class JointController final {
public:
    static constexpr std::array<Action, 13> all_actions = {
        Action::Stand,
        Action::LeanLeft,
        Action::LeanRight,
        Action::Squat,
        Action::DeepSquat,
        Action::ArmsLeft,
        Action::ArmsRight,
        Action::ShiftLeft,
        Action::ShiftRight,
        Action::SlopeLeft,
        Action::SlopeRight,
        Action::CounterLeft,
        Action::CounterRight
    };

    static std::expected<void, std::string> apply(
        engine::physics::PhysicsWorld& world, const model::Human& human, Action action);
    static void drive(b2RevoluteJoint& joint, float target, float gain = 12.f, float max_speed = 5.f);
};

}  // namespace balance::control

#endif // JOINT_CONTROLLER_HPP
