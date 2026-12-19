#include "model/human.hpp"

#include <algorithm>

namespace balance::model {
namespace {

using namespace engine::physics;
using Part = BodyPartType;
using Axis = JointType;

template<class Key, class Value>
Dictionary<Key, Value> make_dictionary() {
    return Dictionary<Key, Value>(new BinaryTreeDictionaryStorage<Key, Value>(
        new BalancedTree<DictionaryPair<Key, Value>>()));
}

std::expected<BodyId, std::string> create_segment(PhysicsWorld& world, Part type,
                                                  const BodyPart& part, b2Vec2 position) {
    b2BodyDef body;
    body.type = b2_dynamicBody;
    body.position = position;
    body.angle = part.angle;
    b2FixtureDef material;
    material.filter.groupIndex = -1;
    material.friction = 0.9f;
    if (type != Part::Head) {
        material.density = part.mass / (part.width * part.height);
        return world.add_box(body, {part.width / 2, part.height / 2}, material);
    }

    auto id = world.add_body(body);
    if (!id) return std::unexpected(id.error());
    auto head = world.body(*id);
    if (!head) return std::unexpected(head.error());
    b2CircleShape circle;
    circle.m_radius = part.width / 2;
    material.shape = &circle;
    material.density = part.mass / (b2_pi * circle.m_radius * circle.m_radius);
    (*head)->CreateFixture(&material);
    return id;
}

}  // namespace

Human::Human() : parts(make_dictionary<Part, BodyPart>()), bodies(make_dictionary<Part, BodyId>()),
                 joints(make_dictionary<Axis, Motor>()) {
}

std::expected<void, std::string> Human::build(PhysicsWorld& world) {
    auto add = [&](Part type, BodyPart part) -> std::expected<void, std::string> {
        if (!anatomy.add_vertex(type)) return std::unexpected("Повторяющаяся часть тела");
        return parts.add(type, part);
    };
    // Размеры читаются только у сегментов, успешно добавленных выше по коду.
    auto connect = [&](Axis type, Part a, Part b, b2Vec2 anchor, float low, float high, float torque) {
        anatomy.add_edge(a, b, {type, a, b, anchor, {0, (**part(b)).height / 2}, low, high, torque});
    };
    auto bottom = [&](Part type) { return b2Vec2{0, -(**part(type)).height / 2}; };

    if (auto result = add(Part::Torso, {0.12f, 0.60f, 34, 0}); !result) return result;
    if (auto result = add(Part::Head, {0.24f, 0.24f, 5, 0}); !result) return result;
    anatomy.add_edge(Part::Torso, Part::Head, {Axis::Neck, Part::Torso, Part::Head,
        -bottom(Part::Torso), bottom(Part::Head), -0.65f, 0.65f, 35});

    for (bool left : {false, true}) {
        const float side = left ? -1.f : 1.f;
        const Part arm = left ? Part::LeftUpperArm : Part::RightUpperArm;
        const Part forearm = left ? Part::LeftForearm : Part::RightForearm;
        const Part thigh = left ? Part::LeftThigh : Part::RightThigh;
        const Part shin = left ? Part::LeftShin : Part::RightShin;
        const Part foot = left ? Part::LeftFoot : Part::RightFoot;

        if (auto result = add(arm, {0.065f, 0.31f, 2, side * 0.48f - 0.08f}); !result) return result;
        if (auto result = add(forearm, {0.055f, 0.31f, 1.5f, side * 0.48f + 0.08f}); !result) return result;
        if (auto result = add(thigh, {0.09f, 0.42f, 9, side * 0.11f + 0.05f}); !result) return result;
        if (auto result = add(shin, {0.075f, 0.42f, 4, side * 0.11f - 0.05f}); !result) return result;
        if (auto result = add(foot, {0.27f, 0.07f, 1.5f, 0}); !result) return result;

        connect(left ? Axis::LeftShoulder : Axis::RightShoulder, Part::Torso, arm,
                {side * 0.055f, 0.25f}, -1.5f, 2.6f, 75);
        connect(left ? Axis::LeftElbow : Axis::RightElbow, arm, forearm, bottom(arm), 0, 2.4f, 45);
        connect(left ? Axis::LeftHip : Axis::RightHip, Part::Torso, thigh,
                {side * 0.055f, bottom(Part::Torso).y}, -0.8f, 1.9f, 180);
        connect(left ? Axis::LeftKnee : Axis::RightKnee, thigh, shin, bottom(thigh), -2.3f, 0, 160);
        connect(left ? Axis::LeftAnkle : Axis::RightAnkle, shin, foot, bottom(shin), -0.75f, 0.75f, 125);
    }

    return build_bodies(world);
}

std::expected<BodyId, std::string> Human::body_id(BodyPartType type) const {
    auto id = bodies.get(type);
    if (!id) return std::unexpected(id.error());
    return **id;
}

std::expected<JointId, std::string> Human::joint_id(JointType type) const {
    auto found = motor(type);
    if (!found) return std::unexpected(found.error());
    return (*found)->id;
}

std::expected<Human, std::string> Human::create(PhysicsWorld& world) {
    Human human;
    auto built = human.build(world);
    if (!built) return std::unexpected(built.error());
    return human;
}

std::expected<void, std::string> Human::build_bodies(PhysicsWorld& world) {
    if (!anatomy.is_tree() || anatomy.get_vertex_count() != parts.get_size()) {
        return std::unexpected("Нарушена структура скелета");
    }
    auto order = anatomy.bfs(Part::Torso);
    if (!order) return std::unexpected(order.error());
    auto positions = make_dictionary<Part, b2Vec2>();
    if (auto result = positions.add(Part::Torso, {0, 0}); !result) return result;
    mutable_array_sequence<Joint> edges;
    for (int i = 0; i < order->get_length(); ++i) {
        const Part parent = order->at_unchecked(i);
        auto neighbors = anatomy.get_neighbors(parent);
        if (!neighbors) return std::unexpected(neighbors.error());
        for (int j = 0; j < neighbors->get_length(); ++j) {
            const Joint& edge = neighbors->at_unchecked(j).weight;
            if (edge.parent != parent) continue;
            // При обходе от корпуса совмещаем локальные точки сустава один раз.
            auto parent_position = positions.get(parent);
            if (!parent_position) return std::unexpected(parent_position.error());
            auto parent_part = part(parent);
            auto child_part = part(edge.child);
            if (!parent_part) return std::unexpected(parent_part.error());
            if (!child_part) return std::unexpected(child_part.error());
            const auto anchor = **parent_position + b2Mul(b2Rot((*parent_part)->angle), edge.parent_anchor);
            auto result = positions.add(edge.child, anchor - b2Mul(b2Rot((*child_part)->angle), edge.child_anchor));
            if (!result) return result;
            edges.append(edge);
        }
    }
    auto left = positions.get(Part::LeftFoot);
    auto right = positions.get(Part::RightFoot);
    if (!left) return std::unexpected(left.error());
    if (!right) return std::unexpected(right.error());
    auto foot = part(Part::LeftFoot);
    if (!foot) return std::unexpected(foot.error());
    const float sole = std::min((*left)->y, (*right)->y) - (*foot)->height / 2;
    for (int i = 0; i < order->get_length(); ++i) {
        const Part type = order->at_unchecked(i);
        auto location = positions.get(type);
        if (!location) return std::unexpected(location.error());
        const b2Vec2 position = **location + b2Vec2{0, 2 * b2_polygonRadius - sole};
        auto segment = part(type);
        if (!segment) return std::unexpected(segment.error());
        auto id = create_segment(world, type, **segment, position);
        if (!id) return std::unexpected(id.error());
        if (auto result = bodies.add(type, *id); !result) return result;
    }
    for (int i = 0; i < edges.get_length(); ++i) {
        const auto& edge = edges.at_unchecked(i);
        auto parent = body_id(edge.parent);
        auto child = body_id(edge.child);
        if (!parent) return std::unexpected(parent.error());
        if (!child) return std::unexpected(child.error());
        auto a = world.body(*parent);
        auto b = world.body(*child);
        if (!a) return std::unexpected(a.error());
        if (!b) return std::unexpected(b.error());
        b2RevoluteJointDef joint;
        joint.bodyA = *a;
        joint.bodyB = *b;
        joint.localAnchorA = edge.parent_anchor;
        joint.localAnchorB = edge.child_anchor;
        joint.enableLimit = true;
        joint.lowerAngle = edge.lower;
        joint.upperAngle = edge.upper;
        joint.maxMotorTorque = edge.torque;
        auto id = world.add_revolute(joint);
        if (!id) return std::unexpected(id.error());
        auto result = joints.add(edge.type, {*id, (*b)->GetAngle() - (*a)->GetAngle()});
        if (!result) return result;
    }
    return {};
}

}  // namespace balance::model
