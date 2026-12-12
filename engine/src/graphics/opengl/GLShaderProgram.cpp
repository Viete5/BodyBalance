#include "graphics/opengl/GLShaderProgram.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace engine::graphics::opengl {

namespace {

std::string get_file_contents(const char* filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        throw std::runtime_error(std::string("Failed to open shader: ") + filename);
    }
    std::ostringstream contents;
    contents << file.rdbuf();
    if (file.bad()) {
        throw std::runtime_error(std::string("Failed to read shader: ") + filename);
    }
    return contents.str();
}

} // namespace

GLShader::GLShader(const char *vertex_file, const char *fragment_file) {
    std::string vertex_code = get_file_contents(vertex_file);
    std::string fragment_code = get_file_contents(fragment_file);

    const char *vertex_source = vertex_code.c_str();
    const char *fragment_source = fragment_code.c_str();

    unsigned int vertex_shader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertex_shader, 1, &vertex_source, nullptr);
    glCompileShader(vertex_shader);
    int success;
    char info_log[512];
    glGetShaderiv(vertex_shader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        glGetShaderInfoLog(vertex_shader, 512, nullptr, info_log);
        glDeleteShader(vertex_shader);
        throw std::runtime_error(std::string("Vertex shader ") + vertex_file + ": " + info_log);
    }

    unsigned int fragment_shader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragment_shader, 1, &fragment_source, nullptr);
    glCompileShader(fragment_shader);
    glGetShaderiv(fragment_shader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        glGetShaderInfoLog(fragment_shader, 512, nullptr, info_log);
        glDeleteShader(vertex_shader);
        glDeleteShader(fragment_shader);
        throw std::runtime_error(std::string("Fragment shader ") + fragment_file + ": " + info_log);
    }

    id = glCreateProgram();
    glAttachShader(id, vertex_shader);
    glAttachShader(id, fragment_shader);
    glLinkProgram(id);
    glGetProgramiv(id, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(id, 512, nullptr, info_log);
        glDeleteShader(vertex_shader);
        glDeleteShader(fragment_shader);
        glDeleteProgram(id);
        throw std::runtime_error(std::string("Shader linking failed (") + vertex_file +
                                 ", " + fragment_file + "): " + info_log);
    }
    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);
}

GLShader::GLShader(GLShader&& other) noexcept
    : id(other.id) {
    other.id = 0;
}

GLShader& GLShader::operator=(GLShader&& other) noexcept {
    if (&other == this) {
        return *this;
    }

    if (id != 0) {
        glDeleteProgram(id);
    }

    id = other.id;
    other.id = 0;

    return *this;
}

GLShader::~GLShader() {
    if (id != 0) {
        glDeleteProgram(id);
    }
}

void GLShader::set_uniform4f(const char* name, float v0, float v1, float v2, float v3) const{
    int location = glGetUniformLocation(id, name);
    glUniform4f(location, v0, v1, v2, v3);
}

void GLShader::activate() const{
    glUseProgram(id);
}

} // namespace engine::graphics::opengl
