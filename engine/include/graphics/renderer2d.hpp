#ifndef RENDERER2D_HPP
#define RENDERER2D_HPP

#include "graphics/opengl/GLIndexBuffer.hpp"
#include "graphics/opengl/GLShaderProgram.hpp"
#include "graphics/opengl/GLVertexArray.hpp"
#include "graphics/opengl/GLVertexBuffer.hpp"
#include "graphics/camera.hpp"

#include <filesystem>
#include <span>
#include <vector>

namespace engine::graphics {

struct Color {
    float r, g, b, a = 1;
};

class Renderer2D final {
public:
    Renderer2D(const std::filesystem::path& vertex_shader, const std::filesystem::path& fragment_shader);

    void line(Point2 a, Point2 b, Color color);
    void point(Point2 position, float pixels, Color color);
    void polygon(std::span<const Point2> corners, Color color, bool filled = false);
    void circle(Point2 position, float radius, Color color, bool filled = false);
    void arrow(Point2 from, Point2 to, Color color);
    void grid(const Camera2D& camera, Viewport viewport);
    void flush(const Camera2D& camera, Viewport viewport);
    void clear_frame(int width, int height) const;

private:
    struct Vertex {
        float x, y;
        Color color;
        float size;
    };

    void upload(GLenum mode, std::vector<Vertex>& vertices);

    engine::graphics::opengl::GLShader shader;
    engine::graphics::opengl::VBO vertex_buffer;
    engine::graphics::opengl::EBO index_buffer;
    engine::graphics::opengl::VAO vertex_array;
    std::vector<Vertex> polygons;
    std::vector<GLuint> polygon_indices;
    std::vector<Vertex> lines;
    std::vector<Vertex> points;
};

}  // namespace engine::graphics

#endif // RENDERER2D_HPP
