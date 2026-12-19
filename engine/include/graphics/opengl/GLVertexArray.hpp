#ifndef VAO_HPP
#define VAO_HPP

#include "graphics/opengl/opengl.hpp"
#include "GLVertexBuffer.hpp"

#include <expected>
#include <string>

namespace engine::graphics::opengl {

class VAO {
public:
    VAO() = default;
    std::expected<void, std::string> initialize();
    void reset() noexcept;
    VAO(const VAO&) = delete;
    VAO& operator=(const VAO&) = delete;
    ~VAO();

    void link_attrib(VBO& VBO, unsigned int layout, unsigned int numComponents, GLenum type, GLsizei stride, const void* offset) const;
    void bind() const;
    void unbind() const;

private:
    unsigned int id = 0;
};

} // namespace engine::graphics::opengl

#endif //VAO_HPP
