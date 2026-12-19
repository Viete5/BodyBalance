#ifndef APPLICATION_HPP
#define APPLICATION_HPP

#include "platform/input.hpp"
#include "platform/window.hpp"
#include "ui/imgui_session.hpp"
#include "ui/simulation_panel.hpp"

namespace balance {

class Application final {
public:
    std::expected<void, std::string> run(const std::filesystem::path& shaders);

private:
    std::expected<void, std::string> update(ui::Command command, double elapsed);
    std::expected<void, std::string> draw();

    // Обратный порядок разрушения сохраняет контекст до освобождения всех ресурсов.
    engine::platform::Window window;
    engine::platform::Input input;
    ui::ImGuiSession imgui;
    engine::graphics::Renderer2D renderer;
    const engine::graphics::Camera2D initial_camera{{0, 0.82f}, 1.18f};
    engine::graphics::Camera2D camera = initial_camera;
    simulation::Simulation simulation;
};

}  // namespace balance

#endif // APPLICATION_HPP
