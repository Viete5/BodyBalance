#include "graphics/renderer2d.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace engine::graphics {

Renderer2D::Renderer2D(const std::filesystem::path& vertex_shader,
                       const std::filesystem::path& fragment_shader)
    : shader(vertex_shader.string().c_str(), fragment_shader.string().c_str()) {
    vertex_array.bind();
    vertex_array.link_attrib(vertex_buffer, 0, 2, GL_FLOAT, sizeof(Vertex),
                        reinterpret_cast<const void*>(offsetof(Vertex, x)));
    vertex_array.link_attrib(vertex_buffer, 1, 4, GL_FLOAT, sizeof(Vertex),
                        reinterpret_cast<const void*>(offsetof(Vertex, color)));
    vertex_array.link_attrib(vertex_buffer, 2, 1, GL_FLOAT, sizeof(Vertex),
                        reinterpret_cast<const void*>(offsetof(Vertex, size)));
    index_buffer.bind();
    vertex_array.unbind();
}

void Renderer2D::clear_frame(int width, int height) const {
    glViewport(0, 0, width, height);
    glClearColor(0.037f, 0.052f, 0.077f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
}

void Renderer2D::upload(GLenum mode, std::vector<Vertex>& vertices) {
    if (!vertices.empty()) {
        vertex_buffer.set_data(vertices.data(), vertices.size() * sizeof(Vertex), GL_STREAM_DRAW);
        glDrawArrays(mode, 0, static_cast<GLsizei>(vertices.size()));
        vertices.clear();
    }
}

void Renderer2D::flush(const Camera2D& camera, Viewport viewport) {
    glViewport(viewport.x, 0, viewport.width, viewport.height);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_PROGRAM_POINT_SIZE);
    shader.activate();
    const auto projection = camera.get_projection(viewport);
    shader.set_uniform4f("camera", projection[0], projection[1], projection[2], projection[3]);
    vertex_array.bind();
    // Сначала рисуем заливки, затем поверх них выводим линии и точки.
    if (!polygon_indices.empty()) {
        vertex_buffer.set_data(polygons.data(), polygons.size() * sizeof(Vertex), GL_STREAM_DRAW);
        index_buffer.set_data(polygon_indices.data(), polygon_indices.size() * sizeof(GLuint), GL_STREAM_DRAW);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(polygon_indices.size()), GL_UNSIGNED_INT, nullptr);
        polygons.clear();
        polygon_indices.clear();
    }
    upload(GL_LINES, lines);
    upload(GL_POINTS, points);
    vertex_array.unbind();
    vertex_buffer.unbind();
    glUseProgram(0);
    glDisable(GL_PROGRAM_POINT_SIZE);
}

void Renderer2D::grid(const Camera2D& camera, Viewport viewport) {
    const float dx = camera.get_half_width(viewport);
    const float dy = camera.get_half_height();
    const Point2 center = camera.get_position();
    const float left = center.x - dx;
    const float right = center.x + dx;
    const float bottom = center.y - dy;
    const float top = center.y + dy;
    const float spacing = std::exp2(std::ceil(std::log2(std::max(dx, dy) / 9.0f)));
    const int first_x = static_cast<int>(std::ceil(left / spacing));
    const int last_x = static_cast<int>(std::floor(right / spacing));
    const int first_y = static_cast<int>(std::ceil(bottom / spacing));
    const int last_y = static_cast<int>(std::floor(top / spacing));
    constexpr Color grid_color{0.20f, 0.26f, 0.33f, 0.48f};
    constexpr Color axis_color{0.32f, 0.40f, 0.49f, 0.65f};
    for (int i = first_x; i <= last_x; ++i) {
        const float x = i * spacing;
        line({x, bottom}, {x, top}, i == 0 ? axis_color : grid_color);
    }
    for (int i = first_y; i <= last_y; ++i) {
        const float y = i * spacing;
        line({left, y}, {right, y}, i == 0 ? axis_color : grid_color);
    }
}

void Renderer2D::arrow(Point2 from, Point2 to, Color color) {
    const float dx = to.x - from.x;
    const float dy = to.y - from.y;
    const float length = std::hypot(dx, dy);
    if (length <= 0.015f) {
        return;
    }
    const float ratio = std::min(length * 0.35f, 0.18f) / length;
    const Point2 tip{to.x - ratio * dx, to.y - ratio * dy};
    const Point2 side{-0.45f * ratio * dy, 0.45f * ratio * dx};
    line(from, to, color);
    line(to, {tip.x + side.x, tip.y + side.y}, color);
    line(to, {tip.x - side.x, tip.y - side.y}, color);
}

void Renderer2D::polygon(std::span<const Point2> corners, Color color, bool filled) {
    if (filled && corners.size() >= 3) {
        const auto first = static_cast<GLuint>(polygons.size());
        Color fill = color;
        fill.a *= 0.34f;
        for (const Point2 p : corners) {
            polygons.push_back({p.x, p.y, fill, 1});
        }
        for (GLuint i = 1; i + 1 < corners.size(); ++i) {
            polygon_indices.insert(polygon_indices.end(), {first, first + i, first + i + 1});
        }
    }
    for (std::size_t i = 0; i < corners.size(); ++i) {
        line(corners[i], corners[(i + 1) % corners.size()], color);
    }
}

void Renderer2D::circle(Point2 center, float radius, Color color, bool filled) {
    std::array<Point2, 40> ring;
    for (std::size_t i = 0; i < ring.size(); ++i) {
        const float angle = 2 * std::numbers::pi_v<float> * i / ring.size();
        ring[i] = {center.x + radius * std::cos(angle), center.y + radius * std::sin(angle)};
    }
    polygon(ring, color, filled);
}

void Renderer2D::line(Point2 a, Point2 b, Color color) {
    lines.push_back({a.x, a.y, color, 1});
    lines.push_back({b.x, b.y, color, 1});
}

void Renderer2D::point(Point2 position, float pixels, Color color) {
    points.push_back({position.x, position.y, color, pixels});
}

}  // namespace engine::graphics
