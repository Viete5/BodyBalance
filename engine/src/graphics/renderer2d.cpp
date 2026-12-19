#include "graphics/renderer2d.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace engine::graphics {

std::expected<void, std::string>
Renderer2D::initialize(const std::filesystem::path& vertex_shader, const std::filesystem::path& fragment_shader) {
    if (initialized) return std::unexpected(std::string("Рендерер уже инициализирован"));

    auto result = shader.initialize(vertex_shader, fragment_shader);
    if (result) result = vertex_buffer.initialize();
    if (result) result = index_buffer.initialize();
    if (result) result = vertex_array.initialize();

    if (result) {
        vertex_array.bind();
        vertex_array.link_attrib(vertex_buffer, 0, 2, GL_FLOAT, sizeof(Vertex),
                                 reinterpret_cast<const void*>(offsetof(Vertex, x)));
        vertex_array.link_attrib(vertex_buffer, 1, 4, GL_FLOAT, sizeof(Vertex),
                                 reinterpret_cast<const void*>(offsetof(Vertex, color)));
        index_buffer.bind();
        vertex_array.unbind();
        if (auto error = glGetError(); error != GL_NO_ERROR) {
            result = std::unexpected("Ошибка настройки VAO (OpenGL " + std::to_string(error) + ")");
        }
    }

    if (!result) {
        vertex_array.reset();
        index_buffer.reset();
        vertex_buffer.reset();
        shader.reset();
        return result;
    }
    initialized = true;
    return {};
}

void Renderer2D::clear_frame(int width, int height) const {
    glViewport(0, 0, width, height);
    glClearColor(0.037f, 0.052f, 0.077f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
}

std::expected<void, std::string> Renderer2D::upload_lines() {
    if (!lines.empty()) {
        auto uploaded = vertex_buffer.set_data(lines.data(), lines.size() * sizeof(Vertex), GL_STREAM_DRAW);
        if (!uploaded) return uploaded;
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(lines.size()));
    }
    return {};
}

std::expected<void, std::string> Renderer2D::flush(const Camera2D& camera, Viewport viewport) {
    if (!initialized) return std::unexpected(std::string("Рендерер не инициализирован"));
    glViewport(viewport.x, 0, viewport.width, viewport.height);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    shader.activate();
    const auto projection = camera.get_projection(viewport);
    auto result = shader.set_uniform4f("camera", projection[0], projection[1], projection[2], projection[3]);
    vertex_array.bind();
    // Сначала рисуем заливки, затем поверх них выводим линии.
    if (result && !polygon_indices.empty()) {
        result = vertex_buffer.set_data(polygons.data(), polygons.size() * sizeof(Vertex), GL_STREAM_DRAW);
        if (result) {
            result = index_buffer.set_data(polygon_indices.data(), polygon_indices.size() * sizeof(GLuint), GL_STREAM_DRAW);
        }
        if (result) glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(polygon_indices.size()), GL_UNSIGNED_INT, nullptr);
    }
    if (result) result = upload_lines();

    polygons.clear();
    polygon_indices.clear();
    lines.clear();
    vertex_array.unbind();
    vertex_buffer.unbind();
    glUseProgram(0);
    if (auto error = glGetError(); result && error != GL_NO_ERROR) {
        return std::unexpected("Ошибка отрисовки кадра (OpenGL " + std::to_string(error) + ")");
    }
    return result;
}

void Renderer2D::polygon(std::span<const Point2> corners, Color color, bool filled) {
    if (filled && corners.size() >= 3) {
        const auto first = static_cast<GLuint>(polygons.size());
        for (const Point2 p : corners) {
            polygons.push_back({p.x, p.y, color});
        }
        for (GLuint i = 1; i + 1 < corners.size(); ++i) {
            polygon_indices.insert(polygon_indices.end(), {first, first + i, first + i + 1});
        }
        return;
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
    lines.push_back({a.x, a.y, color});
    lines.push_back({b.x, b.y, color});
}

}  // namespace engine::graphics
