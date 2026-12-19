#include "graphics/camera2d.hpp"

#include <algorithm>
#include <cmath>

namespace engine::graphics {

Camera2D::Camera2D(Point2 position, float half_height)
    : position(position), half_height(std::clamp(half_height, 0.65f, 120.0f)) {}

float Camera2D::get_half_width(Viewport viewport) const {
    return half_height * static_cast<float>(viewport.width) / viewport.height;
}

std::array<float, 4> Camera2D::get_projection(Viewport viewport) const {
    return {position.x, position.y, 1 / get_half_width(viewport), 1 / half_height};
}

Point2 Camera2D::world_at(Point2 pixel, Viewport viewport) const {
    const float x = 2 * (pixel.x - viewport.x) / viewport.width - 1;
    const float y = 1 - 2 * pixel.y / viewport.height;
    return {position.x + x * get_half_width(viewport), position.y + y * half_height};
}

void Camera2D::pan(Point2 pixel_delta, Viewport viewport) {
    const float units_per_pixel = 2 * half_height / viewport.height;
    position.x = std::clamp(position.x - pixel_delta.x * units_per_pixel, -10000.0f, 10000.0f);
    position.y = std::clamp(position.y + pixel_delta.y * units_per_pixel, -10000.0f, 10000.0f);
}

void Camera2D::zoom_at(float wheel_delta, Point2 pixel, Viewport viewport) {
    const Point2 before = world_at(pixel, viewport);
    half_height = std::clamp(half_height * std::pow(0.84f, wheel_delta), 0.65f, 120.0f);
    const Point2 after = world_at(pixel, viewport);
    position.x += before.x - after.x;
    position.y += before.y - after.y;
}

}  // namespace engine::graphics
