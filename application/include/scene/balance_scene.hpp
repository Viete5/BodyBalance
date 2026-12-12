#ifndef BALANCE_SCENE_HPP
#define BALANCE_SCENE_HPP

#include "physics/physics_renderer.hpp"
#include "scene/scene.hpp"
#include "simulation/simulation.hpp"
#include "ui/scene_viewport.hpp"
#include "ui/simulation_panel.hpp"

#include <optional>

namespace balance::scene {

class BalanceScene final : public engine::scene::Scene {
public:
    explicit BalanceScene(const engine::physics::WorldSettings& settings = {});

    void initialize(const engine::core::Paths& paths) override;
    void update(const engine::scene::FrameContext& frame) override;
    void draw(const engine::scene::FrameContext& frame) override;

private:
    simulation::Simulation simulation;
    ui::SimulationPanel panel;
    ui::SceneViewport viewport;
    std::optional<engine::physics::PhysicsRenderer> renderer;
};

}  // namespace balance::scene

#endif // BALANCE_SCENE_HPP
