#include "graphics/opengl/GLShaderProgram.hpp"

#include <fstream>
#include <limits>
#include <string>

namespace engine::graphics::opengl {
namespace {

struct ShaderStage {
    GLuint id;
    explicit ShaderStage(GLenum type) : id(glCreateShader(type)) {}
    ShaderStage(const ShaderStage&) = delete;
    ShaderStage& operator=(const ShaderStage&) = delete;
    ~ShaderStage() {
        if (id) glDeleteShader(id);
    }
};

std::expected<std::string, std::string> read_source(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return std::unexpected("Не удалось открыть шейдер " + path.string());
    }
    const auto length = file.tellg();
    if (length <= 0 || length > std::numeric_limits<GLint>::max()) {
        return std::unexpected("Некорректный размер шейдера " + path.string());
    }
    std::string source(static_cast<std::size_t>(length), '\0');
    if (!file.seekg(0).read(source.data(), length)) {
        return std::unexpected("Не удалось прочитать шейдер " + path.string());
    }
    return source;
}

std::expected<void, std::string> compile(const ShaderStage& stage, const std::string& code,
                                            const std::filesystem::path& path) {
    if (!stage.id) {
        return std::unexpected("Не удалось создать шейдер " + path.string() +
                               " (OpenGL " + std::to_string(glGetError()) + ")");
    }
    const char* source = code.data();
    const auto length = static_cast<GLint>(code.size());
    glShaderSource(stage.id, 1, &source, &length);
    glCompileShader(stage.id);
    GLint success = 0;
    glGetShaderiv(stage.id, GL_COMPILE_STATUS, &success);
    if (!success) {
        GLint size = 0;
        glGetShaderiv(stage.id, GL_INFO_LOG_LENGTH, &size);
        std::string log(size, '\0');
        glGetShaderInfoLog(stage.id, size, nullptr, log.data());
        return std::unexpected("Ошибка компиляции шейдера " + path.string() + ": " + log);
    }
    return {};
}

} // namespace

std::expected<void, std::string>
GLShader::initialize(const std::filesystem::path& vertex, const std::filesystem::path& fragment) {
    if (id) return std::unexpected(std::string("Шейдерная программа уже создана"));
    auto vertex_code = read_source(vertex);
    if (!vertex_code) return std::unexpected(vertex_code.error());
    auto fragment_code = read_source(fragment);
    if (!fragment_code) return std::unexpected(fragment_code.error());

    ShaderStage vs(GL_VERTEX_SHADER);
    auto compiled = compile(vs, *vertex_code, vertex);
    if (!compiled) return std::unexpected(compiled.error());
    ShaderStage fs(GL_FRAGMENT_SHADER);
    compiled = compile(fs, *fragment_code, fragment);
    if (!compiled) return std::unexpected(compiled.error());

    id = glCreateProgram();
    if (!id) {
        return std::unexpected("Ошибка создания шейдерной программы (OpenGL " + std::to_string(glGetError()) + ")");
    }
    glAttachShader(id, vs.id);
    glAttachShader(id, fs.id);
    glLinkProgram(id);
    GLint success = 0;
    glGetProgramiv(id, GL_LINK_STATUS, &success);
    if (!success) {
        GLint size = 0;
        glGetProgramiv(id, GL_INFO_LOG_LENGTH, &size);
        std::string log(size, '\0');
        glGetProgramInfoLog(id, size, nullptr, log.data());
        reset();
        return std::unexpected("Ошибка линковки шейдерной программы " + vertex.string() + " + " +
                               fragment.string() + ": " + log);
    }
    glDetachShader(id, vs.id);
    glDetachShader(id, fs.id);
    return {};
}

GLShader::~GLShader() {
    reset();
}

void GLShader::reset() noexcept {
    if (id) {
        glDeleteProgram(id);
        id = 0;
    }
}

std::expected<void, std::string> GLShader::set_uniform4f(const char* name, float v0, float v1, float v2, float v3) const {
    if (!name || !*name) {
        return std::unexpected(std::string("Не задано имя параметра шейдера"));
    }
    const int location = glGetUniformLocation(id, name);
    if (location < 0) {
        return std::unexpected(std::string("Нет параметра шейдера ") + name);
    }
    glUniform4f(location, v0, v1, v2, v3);
    if (auto error = glGetError(); error != GL_NO_ERROR) {
        return std::unexpected(std::string("Ошибка установки параметра ") + name +
                               " (OpenGL " + std::to_string(error) + ")");
    }
    return {};
}

void GLShader::activate() const {
    glUseProgram(id);
}

} // namespace engine::graphics::opengl
