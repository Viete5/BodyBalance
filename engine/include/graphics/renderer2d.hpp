#ifndef RENDERER2D_HPP
#define RENDERER2D_HPP

#include "graphics/opengl/GLIndexBuffer.hpp"
#include "graphics/opengl/GLShaderProgram.hpp"
#include "graphics/opengl/GLVertexArray.hpp"
#include "graphics/opengl/GLVertexBuffer.hpp"
#include "graphics/camera2d.hpp"

#include <expected>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace engine::graphics {

struct Color {
    float r, g, b, a = 1;
};

class Renderer2D final {
public:
    std::expected<void, std::string>
    initialize(const std::filesystem::path& vertex_shader, const std::filesystem::path& fragment_shader);

    void line(Point2 a, Point2 b, Color color);
    void polygon(std::span<const Point2> corners, Color color, bool filled = false);
    void circle(Point2 position, float radius, Color color, bool filled = false);
    std::expected<void, std::string> flush(const Camera2D& camera, Viewport viewport);
    void clear_frame(int width, int height) const;

private:
    struct Vertex {
        float x, y;
        Color color;
    };

    std::expected<void, std::string> upload_lines();

    engine::graphics::opengl::GLShader shader;
    engine::graphics::opengl::VBO vertex_buffer;
    engine::graphics::opengl::EBO index_buffer;
    engine::graphics::opengl::VAO vertex_array;
    std::vector<Vertex> polygons;
    std::vector<GLuint> polygon_indices;
    std::vector<Vertex> lines;
    bool initialized = false;
};

}  // namespace engine::graphics

#endif // RENDERER2D_HPP
