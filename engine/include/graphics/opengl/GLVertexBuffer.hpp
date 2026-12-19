#ifndef VBO_HPP
#define VBO_HPP

#include "graphics/opengl/opengl.hpp"

#include <cstddef>
#include <expected>
#include <string>

namespace engine::graphics::opengl {

class VBO {
public:
    VBO() = default;
    std::expected<void, std::string> initialize();
    void reset() noexcept;
    VBO(const VBO&) = delete;
    VBO& operator=(const VBO&) = delete;
    ~VBO();

    void bind() const;
    void unbind() const;
    std::expected<void, std::string> set_data(const void* vertices, std::size_t size, GLenum usage = GL_STATIC_DRAW) const;

private:
    unsigned int id = 0;
};

} // namespace engine::graphics::opengl

#endif //VBO_HPP
