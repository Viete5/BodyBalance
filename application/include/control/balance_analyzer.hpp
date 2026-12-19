#ifndef BALANCE_ANALYZER_HPP
#define BALANCE_ANALYZER_HPP

#include "model/human.hpp"

namespace balance::control {

inline constexpr float default_platform_half_height = 0.18f;
inline constexpr float max_platform_angle = 0.35f;
inline constexpr float max_platform_angular_speed = 0.6f;

std::expected<void, std::string> drive_platform(
    engine::physics::PhysicsWorld& world, engine::physics::BodyId platform_id, float target_angle);

struct BalanceState {
    b2Vec2 center{0, 0};
    b2Vec2 velocity{0, 0};
    mutable_array_sequence<b2Vec2> contacts;
    float left = 0, right = 0;
    b2Vec2 support_left{0, 0};
    b2Vec2 support_right{0, 0};
    b2Vec2 center_projection{0, 0};
    float com_height = 0;
    float margin = 0;
    float xcom_x = 0;
    float xcom_margin = 0;
    float torso_angle = 0;
    float torso_angular_velocity = 0;
    bool left_foot_contact = false;
    bool right_foot_contact = false;
    bool fallen = false;

    bool supported() const { return contacts.get_length() > 0; }
};

class BalanceAnalyzer final {
public:
    static std::expected<BalanceState, std::string> analyze(
        const engine::physics::PhysicsWorld& world, const model::Human& human,
        engine::physics::BodyId platform_id,
        float platform_half_height = default_platform_half_height);
};

}  // namespace balance::control

#endif // BALANCE_ANALYZER_HPP
