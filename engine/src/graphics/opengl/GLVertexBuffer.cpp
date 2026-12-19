#include "graphics/opengl/GLVertexBuffer.hpp"

#include <limits>

namespace engine::graphics::opengl {

std::expected<void, std::string> VBO::initialize() {
    if (id) return std::unexpected(std::string("VBO уже создан"));
    glGenBuffers(1, &id);
    const auto error = glGetError();
    if (!id || error != GL_NO_ERROR) {
        reset();
        return std::unexpected("Не удалось создать VBO (OpenGL " + std::to_string(error) + ")");
    }
    return {};
}

VBO::~VBO() {
    reset();
}

void VBO::reset() noexcept {
    if (id) {
        glDeleteBuffers(1, &id);
        id = 0;
    }
}

void VBO::bind() const{
    glBindBuffer(GL_ARRAY_BUFFER, id);
}

void VBO::unbind() const{
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

std::expected<void, std::string> VBO::set_data(const void* vertices, std::size_t size, GLenum usage) const {
    if (size > static_cast<std::size_t>(std::numeric_limits<GLsizeiptr>::max())) {
        return std::unexpected(std::string("Слишком большой буфер"));
    }
    bind();
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(size), vertices, usage);
    if (auto error = glGetError(); error != GL_NO_ERROR) {
        return std::unexpected("Ошибка загрузки VBO (OpenGL " + std::to_string(error) + ")");
    }
    return {};
}

} // namespace engine::graphics::opengl
