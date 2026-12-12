#include "physics/contacts.hpp"

namespace engine::physics {

mutable_array_sequence<ContactPoint> contact_points(const b2World& world) {
    mutable_array_sequence<ContactPoint> result;
    for (const b2Contact* contact = world.GetContactList(); contact; contact = contact->GetNext()) {
        const b2Manifold& manifold = *contact->GetManifold();
        if (!contact->IsEnabled() || !contact->IsTouching() || manifold.pointCount == 0) {
            continue;
        }
        b2WorldManifold world_manifold;
        contact->GetWorldManifold(&world_manifold);
        for (int i = 0; i < manifold.pointCount; ++i) {
            result.append({
                contact->GetFixtureA()->GetBody(), contact->GetFixtureB()->GetBody(),
                world_manifold.points[i], world_manifold.normal, world_manifold.separations[i],
                manifold.points[i].normalImpulse, manifold.points[i].tangentImpulse,
            });
        }
    }
    return result;
}

int contact_point_count(const b2Body& body) {
    int points = 0;
    for (const b2ContactEdge* edge = body.GetContactList(); edge; edge = edge->next) {
        if (edge->contact->IsEnabled() && edge->contact->IsTouching()) {
            points += edge->contact->GetManifold()->pointCount;
        }
    }
    return points;
}

void refresh_contact_material(b2Fixture& fixture) {
    auto& body = *fixture.GetBody();
    for (b2ContactEdge* edge = body.GetContactList(); edge; edge = edge->next) {
        if (edge->contact->GetFixtureA() == &fixture || edge->contact->GetFixtureB() == &fixture) {
            edge->contact->ResetFriction();
            edge->contact->ResetRestitution();
            edge->other->SetAwake(true);
        }
    }
    body.SetAwake(true);
}

}  // namespace engine::physics
