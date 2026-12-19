#include "graphics/opengl/GLVertexArray.hpp"

namespace engine::graphics::opengl {

std::expected<void, std::string> VAO::initialize() {
    if (id) return std::unexpected(std::string("VAO уже создан"));
    glGenVertexArrays(1, &id);
    const auto error = glGetError();
    if (!id || error != GL_NO_ERROR) {
        reset();
        return std::unexpected("Не удалось создать VAO (OpenGL " + std::to_string(error) + ")");
    }
    return {};
}

VAO::~VAO() {
    reset();
}

void VAO::reset() noexcept {
    if (id) {
        glDeleteVertexArrays(1, &id);
        id = 0;
    }
}

void VAO::link_attrib(VBO& VBO, unsigned int layout, unsigned int numComponents, GLenum type, GLsizei stride, const void* offset) const{
    VBO.bind();
    glVertexAttribPointer(layout, numComponents, type, GL_FALSE, stride, offset);
    glEnableVertexAttribArray(layout);
    VBO.unbind();
}

void VAO::bind() const {
    glBindVertexArray(id);
}

void VAO::unbind() const{
    glBindVertexArray(0);
}

} // namespace engine::graphics::opengl
