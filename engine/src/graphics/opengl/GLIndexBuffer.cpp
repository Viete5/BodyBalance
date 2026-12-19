#include "graphics/opengl/GLIndexBuffer.hpp"

#include <limits>

namespace engine::graphics::opengl {

std::expected<void, std::string> EBO::initialize() {
    if (id) return std::unexpected(std::string("EBO уже создан"));
    glGenBuffers(1, &id);
    const auto error = glGetError();
    if (!id || error != GL_NO_ERROR) {
        reset();
        return std::unexpected("Не удалось создать EBO (OpenGL " + std::to_string(error) + ")");
    }
    return {};
}

EBO::~EBO() {
    reset();
}

void EBO::reset() noexcept {
    if (id) {
        glDeleteBuffers(1, &id);
        id = 0;
    }
}

void EBO::bind() const{
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, id);
}

std::expected<void, std::string> EBO::set_data(const void* indices, std::size_t size, GLenum usage) const {
    if (size > static_cast<std::size_t>(std::numeric_limits<GLsizeiptr>::max())) {
        return std::unexpected(std::string("Слишком большой буфер"));
    }
    bind();
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(size), indices, usage);
    if (auto error = glGetError(); error != GL_NO_ERROR) {
        return std::unexpected("Ошибка загрузки EBO (OpenGL " + std::to_string(error) + ")");
    }
    return {};
}

} // namespace engine::graphics::opengl
