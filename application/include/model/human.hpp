#ifndef HUMAN_HPP
#define HUMAN_HPP

#include "physics/physics_world.hpp"

#include <Graph/UndirectedGraph.hpp>

namespace balance::model {

enum class BodyPartType {
    Head, Torso, LeftUpperArm, LeftForearm, RightUpperArm, RightForearm,
    LeftThigh, LeftShin, LeftFoot, RightThigh, RightShin, RightFoot
};

enum class JointType {
    Neck, LeftShoulder, LeftElbow, RightShoulder, RightElbow,
    LeftHip, LeftKnee, LeftAnkle, RightHip, RightKnee, RightAnkle
};

struct BodyPart {
    float width, height, mass, angle;
};

struct Joint {
    JointType type;
    BodyPartType parent, child;
    b2Vec2 parent_anchor, child_anchor;
    float lower, upper, torque;
};

struct Motor {
    engine::physics::JointId id;
    float rest_angle;
};

class Human final {
public:
    static std::expected<Human, std::string> create(engine::physics::PhysicsWorld& world);

    const UndirectedGraph<BodyPartType, Joint>& graph() const { return anatomy; }
    const BodyPart& part(BodyPartType type) const { return parts.get(type); }
    engine::physics::BodyId body_id(BodyPartType type) const { return bodies.get(type); }
    const Motor& motor(JointType type) const { return joints.get(type); }
    engine::physics::JointId joint_id(JointType type) const { return motor(type).id; }

private:
    Human();
    std::expected<void, std::string> build(engine::physics::PhysicsWorld& world);

    UndirectedGraph<BodyPartType, Joint> anatomy;
    Dictionary<BodyPartType, BodyPart> parts;
    Dictionary<BodyPartType, engine::physics::BodyId> bodies;
    Dictionary<JointType, Motor> joints;
};

}  // namespace balance::model

#endif // HUMAN_HPP
