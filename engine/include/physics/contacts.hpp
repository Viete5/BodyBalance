#ifndef CONTACTS_HPP
#define CONTACTS_HPP

#include <Sequence/mutable_array_sequence.h>
#include <box2d/box2d.h>

namespace engine::physics {

// Указатели действительны, пока тела существуют в исходном мире.
struct ContactPoint {
    const b2Body* body_a = nullptr;
    const b2Body* body_b = nullptr;
    b2Vec2 position{0, 0};
    b2Vec2 normal{0, 0};  // Направлена от тела A к телу B.
    float separation = 0;
    float normal_impulse = 0;
    float tangent_impulse = 0;
};

mutable_array_sequence<ContactPoint> contact_points(const b2World& world);
int contact_point_count(const b2Body& body);
void refresh_contact_material(b2Fixture& fixture);

}  // namespace engine::physics

#endif // CONTACTS_HPP
