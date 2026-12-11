#pragma once

#include "balance/experiments.hpp"

#include <optional>

namespace balance {

class Controls {
public:
    void draw(Experiment& experiment, FrameClock& clock, float width, float height);
    void tick(Experiment& experiment);
    void select_scene(Experiment& experiment, FrameClock& clock, Scene scene);

    struct VectorOverlay {
        int world;
        BodyId body;
        b2Vec2 displacement;
        std::uint64_t last_tick;
    };

    std::optional<VectorOverlay> vector_overlay() const { return last_vector_; }
    int selected_world = 0;
    BodyId selected_body = 0;
    bool running = false;
    bool step_requested = false;
    bool reset_camera = false;
    bool show_joints = true;
    bool show_centers = true;
    bool show_contacts = true;
    bool show_velocities = true;
    bool show_forces = true;
    float speed = 1;

private:
    enum class Input { force, impulse, torque };
    struct Influence {
        int world;
        BodyId body;
        Input input;
        b2Vec2 vector;
        float torque;
        int ticks;
    };

    JointId selected_joint_ = 0;
    b2Vec2 impact_{18, 4};
    float torque_ = 8;
    int force_ticks_ = 12;
    std::optional<Influence> pending_;
    std::optional<VectorOverlay> last_vector_;

    void inspect_body(PhysicsWorld& world);
    void inspect_joint(PhysicsWorld& world);
};

}  // namespace balance
