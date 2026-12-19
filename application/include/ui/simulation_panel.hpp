#ifndef SIMULATION_PANEL_HPP
#define SIMULATION_PANEL_HPP

#include "graphics/renderer2d.hpp"
#include "simulation/simulation.hpp"

namespace balance::ui {

enum class Command {
    None,
    Toggle,
    Step,
    Restart,
    PushLeft,
    PushRight,
    TiltLeft,
    TiltZero,
    TiltRight,
    Depth1,
    Depth2,
    Depth3
};

class SimulationPanel final {
public:
    static constexpr float width = 266;
    static Command draw(const simulation::Simulation& simulation);
    static void draw_model(engine::graphics::Renderer2D& renderer, const simulation::Simulation& simulation);
};

}  // namespace balance::ui

#endif // SIMULATION_PANEL_HPP
