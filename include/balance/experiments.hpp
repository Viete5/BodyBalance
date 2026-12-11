#pragma once

#include "balance/world.hpp"

#include <array>

namespace balance {

enum class Scene { falling, slope, pendulum, motor, limits, platform, branches };

inline constexpr std::array scene_names{
    "Falling bodies", "Inclined surface", "Pendulum", "Motorized pendulum",
    "Joint limits", "Moving platform", "Independent worlds",
};

class Experiment {
public:
    explicit Experiment(Scene scene = Scene::falling);
    void restart(Scene scene);
    void step();

    Scene scene() const { return scene_; }
    int world_count() const { return worlds_[1] ? 2 : 1; }
    PhysicsWorld& world(int index);
    const PhysicsWorld& world(int index) const;

private:
    Scene scene_;
    std::array<std::unique_ptr<PhysicsWorld>, 2> worlds_;
};

}  // namespace balance
