#include "control/joint_controller.hpp"

#include <algorithm>

namespace balance::control {

std::expected<void, std::string> JointController::apply(
    engine::physics::PhysicsWorld& world, const model::Human& human, Action action) {
    using Axis = model::JointType;
    float lean = 0.f, bend = 0.f, arms = 0.f, shift = 0.f, slope = 0.f;
    float left_extra_bend = 0.f, right_extra_bend = 0.f;
    float gain = 12.f;
    float max_speed = 4.5f;
    switch (action) {
        case Action::Stand:
            gain = 10.f;
            max_speed = 3.2f;
            break;
        case Action::LeanLeft:
            lean = -0.18f;
            gain = 16.f;
            max_speed = 6.0f;
            break;
        case Action::LeanRight:
            lean = 0.18f;
            gain = 16.f;
            max_speed = 6.0f;
            break;
        case Action::Squat:
            bend = 0.22f;
            break;
        case Action::DeepSquat:
            bend = 0.42f;
            gain = 16.f;
            max_speed = 6.0f;
            break;
        case Action::ArmsLeft:
            arms = -0.65f;
            gain = 16.f;
            max_speed = 6.0f;
            break;
        case Action::ArmsRight:
            arms = 0.65f;
            gain = 16.f;
            max_speed = 6.0f;
            break;
        case Action::ShiftLeft:
            shift = -0.09f;
            break;
        case Action::ShiftRight:
            shift = 0.09f;
            break;
        case Action::SlopeLeft:
            // Левый край платформы выше: стопы повернуты по часовой стрелке, левая нога согнута для компенсации высоты.
            slope = -0.15f;
            bend = 0.04f;
            left_extra_bend = 0.24f;
            break;
        case Action::SlopeRight:
            // Правый край платформы выше: стопы повернуты против часовой стрелки, правая нога согнута для компенсации высоты.
            slope = 0.15f;
            bend = 0.04f;
            right_extra_bend = 0.24f;
            break;
        case Action::CounterLeft:
            lean = -0.32f;
            bend = 0.28f;
            arms = -1.0f;
            shift = -0.14f;
            gain = 16.f;
            max_speed = 6.0f;
            break;
        case Action::CounterRight:
            lean = 0.32f;
            bend = 0.28f;
            arms = 1.0f;
            shift = 0.14f;
            gain = 16.f;
            max_speed = 6.0f;
            break;
    }

    // Все цели — отклонения от исходной стойки.
    // Сумма отклонений ankle + knee + hip задаёт наклон корпуса относительно стоп.
    const float left_bend = bend + left_extra_bend;
    const float right_bend = bend + right_extra_bend;
    struct Target { Axis axis; float offset; };
    const Target targets[] = {
        {Axis::Neck, lean},
        {Axis::LeftShoulder, arms},
        {Axis::RightShoulder, arms},
        {Axis::LeftElbow, 0.f},
        {Axis::RightElbow, 0.f},
        {Axis::LeftHip, lean + left_bend - shift},
        {Axis::RightHip, lean + right_bend - shift},
        {Axis::LeftKnee, -2.f * left_bend},
        {Axis::RightKnee, -2.f * right_bend},
        {Axis::LeftAnkle, slope + left_bend + shift},
        {Axis::RightAnkle, slope + right_bend + shift}
    };
    for (const auto& target : targets) {
        auto motor = human.motor(target.axis);
        if (!motor) return std::unexpected(motor.error());
        auto joint = world.joint((*motor)->id);
        if (!joint) return std::unexpected(joint.error());
        drive(**joint, (*motor)->rest_angle + target.offset, gain, max_speed);
    }
    return {};
}

void JointController::drive(b2RevoluteJoint& joint, float target, float gain, float max_speed) {
    target = std::clamp(target, joint.GetLowerLimit(), joint.GetUpperLimit());
    // Мотор Box2D сам ограничивает момент и отслеживает заданную скорость.
    const float speed = gain * (target - joint.GetJointAngle());
    joint.EnableMotor(true);
    joint.SetMotorSpeed(std::clamp(speed, -max_speed, max_speed));
}

}  // namespace balance::control
