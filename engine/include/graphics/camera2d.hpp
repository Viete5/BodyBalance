#ifndef CAMERA2D_HPP
#define CAMERA2D_HPP

#include <array>

namespace engine::graphics {

struct Point2 {
    float x;
    float y;
};

struct Viewport {
    int x;
    int width;
    int height;
};

class Camera2D final {
public:
    explicit Camera2D(Point2 position = {0, 2.45f}, float half_height = 4.1f);

    Point2 get_position() const { return position; }
    float get_half_height() const { return half_height; }
    float get_half_width(Viewport viewport) const;
    std::array<float, 4> get_projection(Viewport viewport) const;
    Point2 world_at(Point2 pixel, Viewport viewport) const;
    // В пиксельных координатах буфера кадра X растёт вправо, Y вниз.
    void pan(Point2 pixel_delta, Viewport viewport);
    void zoom_at(float wheel_delta, Point2 pixel, Viewport viewport);

private:
    Point2 position;
    float half_height;
};

}  // namespace engine::graphics

#endif // CAMERA2D_HPP
