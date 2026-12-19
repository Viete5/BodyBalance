#include "control/joint_controller.hpp"

#include <algorithm>

namespace balance::control {

std::expected<void, std::string> JointController::apply(
    engine::physics::PhysicsWorld& world, const model::Human& human, Action action) {
    using Axis = model::JointType;
    float lean = 0, bend = 0, arms = 0, shift = 0;
    switch (action) {
        case Action::Stand: break;
        case Action::LeanLeft: lean = -0.18f; break;
        case Action::LeanRight: lean = 0.18f; break;
        case Action::Squat: bend = 0.22f; break;
        case Action::ArmsLeft: arms = -0.65f; break;
        case Action::ArmsRight: arms = 0.65f; break;
        case Action::ShiftLeft: shift = -0.09f; break;
        case Action::ShiftRight: shift = 0.09f; break;
    }

    // Все цели — отклонения от исходной стойки. При приседании стопы остаются горизонтальными.
    const float hip = lean + bend - shift;
    const float ankle = bend + shift;
    struct Target { Axis axis; float offset; };
    const Target targets[] = {
        {Axis::Neck, lean}, {Axis::LeftShoulder, arms}, {Axis::RightShoulder, arms},
        {Axis::LeftElbow, 0}, {Axis::RightElbow, 0}, {Axis::LeftHip, hip}, {Axis::RightHip, hip},
        {Axis::LeftKnee, -2 * bend}, {Axis::RightKnee, -2 * bend},
        {Axis::LeftAnkle, ankle}, {Axis::RightAnkle, ankle}
    };
    for (const auto& target : targets) {
        const auto& motor = human.motor(target.axis);
        auto joint = world.joint(motor.id);
        if (!joint) return std::unexpected(joint.error());
        drive(**joint, motor.rest_angle + target.offset);
    }
    return {};
}

void JointController::drive(b2RevoluteJoint& joint, float target) {
    target = std::clamp(target, joint.GetLowerLimit(), joint.GetUpperLimit());
    // Мотор Box2D сам ограничивает момент и отслеживает заданную скорость.
    const float speed = 16.f * (target - joint.GetJointAngle());
    joint.EnableMotor(true);
    joint.SetMotorSpeed(std::clamp(speed, -5.f, 5.f));
}

}  // namespace balance::control
