#ifndef EBO_HPP
#define EBO_HPP

#include "graphics/opengl/opengl.hpp"

#include <cstddef>
#include <expected>
#include <string>

namespace engine::graphics::opengl {

class EBO {
public:
    EBO() = default;
    std::expected<void, std::string> initialize();
    void reset() noexcept;
    EBO(const EBO&) = delete;
    EBO& operator=(const EBO&) = delete;
    ~EBO();

    void bind() const;
    std::expected<void, std::string> set_data(const void* indices, std::size_t size, GLenum usage = GL_STATIC_DRAW) const;

private:
    unsigned int id = 0;
};

} // namespace engine::graphics::opengl

#endif //EBO_HPP
