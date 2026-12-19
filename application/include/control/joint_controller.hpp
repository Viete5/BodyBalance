#ifndef JOINT_CONTROLLER_HPP
#define JOINT_CONTROLLER_HPP

#include "model/human.hpp"

namespace balance::control {

enum class Action { Stand, LeanLeft, LeanRight, Squat, ArmsLeft, ArmsRight, ShiftLeft, ShiftRight };

class JointController final {
public:
    static std::expected<void, std::string> apply(
        engine::physics::PhysicsWorld& world, const model::Human& human, Action action);
    static void drive(b2RevoluteJoint& joint, float target);
};

}  // namespace balance::control

#endif // JOINT_CONTROLLER_HPP
