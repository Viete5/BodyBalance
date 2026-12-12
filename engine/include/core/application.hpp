#ifndef APPLICATION_HPP
#define APPLICATION_HPP

#include <filesystem>
#include <memory>
#include <string>

namespace engine::platform {
class Input;
class Window;
}

namespace engine::scene {
class Scene;
}

namespace engine::core {

struct ApplicationConfig {
    std::string title = "2D Engine";
    unsigned int width = 1280;
    unsigned int height = 800;
    std::filesystem::path assets_dir;
};

class Application final {
public:
    int run(std::unique_ptr<scene::Scene> scene, const ApplicationConfig& config);

private:
    void process_application_input(const platform::Input& input, platform::Window& window,
                                   bool keyboard_captured) const;
};

}  // namespace engine::core

#endif // APPLICATION_HPP
