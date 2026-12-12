#ifndef INSPECTOR_HPP
#define INSPECTOR_HPP

#include "simulation/external_effects.hpp"

namespace balance::simulation {
class Simulation;
}

namespace balance::ui {

class SceneViewport;

class Inspector final {
public:
    void draw(simulation::Simulation& simulation, SceneViewport& viewport);

private:
    void draw_effects(simulation::Simulation& simulation, engine::physics::BodyId body);
    b2Vec2 linear_vector{18, 4};
    b2Vec2 local_point{0, 0};
    float duration = 0.1f;
    float moment = 8;
    bool use_point = false;
};

}  // namespace balance::ui

#endif // INSPECTOR_HPP
