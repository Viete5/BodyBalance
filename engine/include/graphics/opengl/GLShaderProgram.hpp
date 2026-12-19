#ifndef GLSHADER_HPP
#define GLSHADER_HPP

#include "graphics/opengl/opengl.hpp"

#include <expected>
#include <filesystem>
#include <string>

namespace engine::graphics::opengl {

class GLShader {
public:
    GLShader() = default;
    // Принимает пути к вершинному и фрагментному шейдерам.
    std::expected<void, std::string>
    initialize(const std::filesystem::path& vertex, const std::filesystem::path& fragment);
    GLShader(const GLShader& other) = delete;
    GLShader& operator=(const GLShader& other) = delete;
    ~GLShader();
    void reset() noexcept;

    std::expected<void, std::string>
    set_uniform4f(const char* name, float x, float y, float z, float w) const;

    void activate() const;
private:
    unsigned int id = 0;
};

} // namespace engine::graphics::opengl

#endif //SHADER_HPP
