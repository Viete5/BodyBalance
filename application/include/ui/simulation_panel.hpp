#ifndef SIMULATION_PANEL_HPP
#define SIMULATION_PANEL_HPP

#include "ui/inspector.hpp"

namespace balance::ui {

class SceneViewport;

class SimulationPanel final {
public:
    void draw(simulation::Simulation& simulation, SceneViewport& viewport, float width, float height);

private:
    Inspector inspector;
};

}  // namespace balance::ui

#endif // SIMULATION_PANEL_HPP
