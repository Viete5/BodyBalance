#pragma once

#include <box2d/box2d.h>
#include <vector>

namespace balance {

struct Viewport {
    int x;
    int width;
    int height;
};

struct Camera {
    b2Vec2 center{0, 2.45f};
    float half_height = 4.1f;

    float half_width(Viewport viewport) const;
    b2Vec2 world_at(float framebuffer_x, float framebuffer_y, Viewport viewport) const;
};

class DebugRenderer final : public b2Draw {
public:
    DebugRenderer();
    ~DebugRenderer() override;
    DebugRenderer(const DebugRenderer&) = delete;
    DebugRenderer& operator=(const DebugRenderer&) = delete;

    void grid(const Camera& camera, Viewport viewport);
    void arrow(b2Vec2 from, b2Vec2 to, const b2Color& color);
    void flush(const Camera& camera, Viewport viewport);

    void DrawPolygon(const b2Vec2* vertices, int32 count, const b2Color& color) override;
    void DrawSolidPolygon(const b2Vec2* vertices, int32 count, const b2Color& color) override;
    void DrawCircle(const b2Vec2& center, float radius, const b2Color& color) override;
    void DrawSolidCircle(const b2Vec2& center, float radius, const b2Vec2& axis,
                         const b2Color& color) override;
    void DrawSegment(const b2Vec2& start, const b2Vec2& end, const b2Color& color) override;
    void DrawTransform(const b2Transform& transform) override;
    void DrawPoint(const b2Vec2& origin, float size, const b2Color& color) override;

private:
    struct Vertex {
        float x, y;
        float red, green, blue, alpha;
        float size;
    };

    static Vertex vertex(b2Vec2 point, const b2Color& color, float size = 1);
    void upload(unsigned mode, std::vector<Vertex>& vertices);

    unsigned program_ = 0;
    unsigned vao_ = 0;
    unsigned buffer_ = 0;
    int camera_location_ = -1;
    std::vector<Vertex> triangles_;
    std::vector<Vertex> lines_;
    std::vector<Vertex> points_;
};

}  // namespace balance
