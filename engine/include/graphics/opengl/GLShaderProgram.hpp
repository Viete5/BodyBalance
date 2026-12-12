#ifndef GLSHADER_HPP
#define GLSHADER_HPP

#include "graphics/opengl/opengl.hpp"

namespace engine::graphics::opengl {

class GLShader {
public:
    // Принимает пути к вершинному и фрагментному шейдерам.
    GLShader(const char* , const char*);
    GLShader(const GLShader& other) = delete;
    GLShader& operator=(const GLShader& other) = delete;
    GLShader(GLShader&& other) noexcept;
    GLShader& operator=(GLShader&& other) noexcept;
    ~GLShader();

    void set_uniform4f(const char* , float, float, float , float ) const;

    void activate() const;
private:
    unsigned int id = 0;
};

} // namespace engine::graphics::opengl

#endif //SHADER_HPP
