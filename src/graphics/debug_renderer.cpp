#include "debug_renderer.hpp"
#include "opengl.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <stdexcept>
#include <string>

namespace balance {
namespace {

constexpr char vertex_source[] = R"GLSL(#version 330 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec4 color;
layout(location = 2) in float pointSize;
uniform vec4 camera;
out vec4 vertexColor;
void main() {
    gl_Position = vec4((position - camera.xy) * camera.zw, 0.0, 1.0);
    gl_PointSize = pointSize;
    vertexColor = color;
}
)GLSL";

constexpr char fragment_source[] = R"GLSL(#version 330 core
in vec4 vertexColor;
out vec4 pixel;
void main() {
    pixel = vertexColor;
}
)GLSL";

GLuint compile_shader(GLenum stage, const char* source) {
    GLuint shader = glCreateShader(stage);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024]{};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        glDeleteShader(shader);
        throw std::runtime_error(std::string("OpenGL shader compilation: ") + log);
    }
    return shader;
}

GLuint make_program() {
    const GLuint vertex = compile_shader(GL_VERTEX_SHADER, vertex_source);
    GLuint fragment;
    try {
        fragment = compile_shader(GL_FRAGMENT_SHADER, fragment_source);
    } catch (...) {
        glDeleteShader(vertex);
        throw;
    }
    GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024]{};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        glDeleteProgram(program);
        throw std::runtime_error(std::string("OpenGL shader link: ") + log);
    }
    return program;
}

std::array<b2Vec2, 40> circle_points(b2Vec2 center, float radius) {
    std::array<b2Vec2, 40> result;
    for (std::size_t i = 0; i < result.size(); ++i) {
        const float angle = 2 * std::numbers::pi_v<float> * i / result.size();
        result[i] = center + radius * b2Vec2{std::cos(angle), std::sin(angle)};
    }
    return result;
}

}  // namespace

float Camera::half_width(Viewport viewport) const {
    return half_height * static_cast<float>(viewport.width) / viewport.height;
}

b2Vec2 Camera::world_at(float framebuffer_x, float framebuffer_y, Viewport viewport) const {
    const float x = 2 * (framebuffer_x - viewport.x) / viewport.width - 1;
    const float y = 1 - 2 * framebuffer_y / viewport.height;
    return center + b2Vec2{x * half_width(viewport), y * half_height};
}

DebugRenderer::DebugRenderer() : program_(make_program()) {
    camera_location_ = glGetUniformLocation(program_, "camera");
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &buffer_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, buffer_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, x)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, red)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, size)));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

DebugRenderer::~DebugRenderer() {
    glDeleteBuffers(1, &buffer_);
    glDeleteVertexArrays(1, &vao_);
    glDeleteProgram(program_);
}

DebugRenderer::Vertex DebugRenderer::vertex(b2Vec2 point, const b2Color& color, float size) {
    return {point.x, point.y, color.r, color.g, color.b, color.a, size};
}

void DebugRenderer::upload(unsigned mode, std::vector<Vertex>& vertices) {
    if (!vertices.empty()) {
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)),
                     vertices.data(), GL_STREAM_DRAW);
        glDrawArrays(mode, 0, static_cast<GLsizei>(vertices.size()));
        vertices.clear();
    }
}

void DebugRenderer::flush(const Camera& camera, Viewport viewport) {
    glViewport(viewport.x, 0, viewport.width, viewport.height);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_PROGRAM_POINT_SIZE);
    glUseProgram(program_);
    glUniform4f(camera_location_, camera.center.x, camera.center.y,
                1 / camera.half_width(viewport), 1 / camera.half_height);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, buffer_);
    upload(GL_TRIANGLES, triangles_);
    upload(GL_LINES, lines_);
    upload(GL_POINTS, points_);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUseProgram(0);
    glDisable(GL_PROGRAM_POINT_SIZE);
}

void DebugRenderer::grid(const Camera& camera, Viewport viewport) {
    const float dx = camera.half_width(viewport);
    const float dy = camera.half_height;
    const float left = camera.center.x - dx;
    const float right = camera.center.x + dx;
    const float bottom = camera.center.y - dy;
    const float top = camera.center.y + dy;
    const float increment = std::exp2(std::ceil(std::log2(std::max(dx, dy) / 9.0f)));
    const int first_x = static_cast<int>(std::ceil(left / increment));
    const int last_x = static_cast<int>(std::floor(right / increment));
    const int first_y = static_cast<int>(std::ceil(bottom / increment));
    const int last_y = static_cast<int>(std::floor(top / increment));
    const b2Color grid_color{0.20f, 0.26f, 0.33f, 0.48f};
    const b2Color axis_color{0.32f, 0.40f, 0.49f, 0.65f};
    for (int i = first_x; i <= last_x; ++i) {
        const float x = i * increment;
        DrawSegment({x, bottom}, {x, top}, i == 0 ? axis_color : grid_color);
    }
    for (int i = first_y; i <= last_y; ++i) {
        const float y = i * increment;
        DrawSegment({left, y}, {right, y}, i == 0 ? axis_color : grid_color);
    }
}

void DebugRenderer::arrow(b2Vec2 from, b2Vec2 to, const b2Color& color) {
    b2Vec2 direction = to - from;
    const float length = direction.Normalize();
    if (length <= 0.015f) {
        return;
    }
    const b2Vec2 side{-direction.y, direction.x};
    const float head = std::min(length * 0.35f, 0.18f);
    DrawSegment(from, to, color);
    DrawSegment(to, to - head * direction + 0.45f * head * side, color);
    DrawSegment(to, to - head * direction - 0.45f * head * side, color);
}

void DebugRenderer::DrawPolygon(const b2Vec2* vertices, int32 count, const b2Color& color) {
    for (int32 i = 0; i < count; ++i) {
        DrawSegment(vertices[i], vertices[(i + 1) % count], color);
    }
}

void DebugRenderer::DrawSolidPolygon(const b2Vec2* vertices, int32 count, const b2Color& color) {
    const b2Color fill(color.r, color.g, color.b, 0.34f);
    for (int32 i = 1; i + 1 < count; ++i) {
        triangles_.push_back(vertex(vertices[0], fill));
        triangles_.push_back(vertex(vertices[i], fill));
        triangles_.push_back(vertex(vertices[i + 1], fill));
    }
    DrawPolygon(vertices, count, color);
}

void DebugRenderer::DrawCircle(const b2Vec2& center, float radius, const b2Color& color) {
    const auto ring = circle_points(center, radius);
    DrawPolygon(ring.data(), static_cast<int32>(ring.size()), color);
}

void DebugRenderer::DrawSolidCircle(const b2Vec2& center, float radius, const b2Vec2& axis,
                                    const b2Color& color) {
    const auto ring = circle_points(center, radius);
    DrawSolidPolygon(ring.data(), static_cast<int32>(ring.size()), color);
    DrawSegment(center, center + radius * axis, color);
}

void DebugRenderer::DrawSegment(const b2Vec2& start, const b2Vec2& end, const b2Color& color) {
    lines_.push_back(vertex(start, color));
    lines_.push_back(vertex(end, color));
}

void DebugRenderer::DrawTransform(const b2Transform& transform) {
    DrawPoint(transform.p, 5, {1, 0.83f, 0.31f});
    DrawSegment(transform.p, transform.p + 0.24f * transform.q.GetXAxis(), {0.96f, 0.39f, 0.27f});
    DrawSegment(transform.p, transform.p + 0.24f * transform.q.GetYAxis(), {0.40f, 0.89f, 0.60f});
}

void DebugRenderer::DrawPoint(const b2Vec2& origin, float size, const b2Color& color) {
    points_.push_back(vertex(origin, color, size));
}

}  // namespace balance
