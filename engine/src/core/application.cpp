#include "core/application.hpp"

#include "core/log.hpp"
#include "core/paths.hpp"
#include "core/time.hpp"
#include "platform/input.hpp"
#include "platform/window.hpp"
#include "scene/scene.hpp"
#include "ui/imgui_session.hpp"

#include <stdexcept>
#include <utility>

namespace engine::core {

int Application::run(std::unique_ptr<scene::Scene> scene, const ApplicationConfig& config) {
    if (!scene) {
        throw std::invalid_argument("Application requires a scene");
    }
    Logger logger;
    logger.add_sink(std::make_unique<ConsoleSink>());
    Paths paths;
    paths.set_assets_dir(config.assets_dir);

    // Создаём окно первым, чтобы при выходе сцена и ImGui освободили ресурсы до уничтожения контекста OpenGL.
    platform::Window window;
    if (!window.create(config.title.c_str(), config.width, config.height)) {
        throw std::runtime_error("Unable to create the OpenGL window");
    }
    window.set_swap_interval(1);

    platform::Input input;
    input.attach(window.get_window());

    ui::ImGuiSession imgui(window.get_window());
    auto active_scene = std::move(scene);
    active_scene->initialize(paths);

    Time time;
    logger.info(LogCategory::Core, "Application started: " + config.title);
    while (!window.should_close()) {
        // Собираем события и обновляем состояние ввода для текущего кадра.
        time.update();
        input.begin_frame();
        window.poll_events();
        input.update_key_states();
        if (window.should_close()) {
            break;
        }
        if (window.get_framebuffer_width() <= 1 || window.get_framebuffer_height() <= 1 ||
            window.get_width() <= 1 || window.get_height() <= 1) {
            window.wait_events(0.05);
            continue;
        }

        // Сначала учитываем захват ввода интерфейсом, затем обновляем сцену и выводим кадр.
        imgui.begin_frame();
        process_application_input(input, window, imgui.captures_keyboard());
        const engine::scene::FrameContext frame{window, input, time.get_delta_time(), imgui.captures_mouse()};
        active_scene->update(frame);
        active_scene->draw(frame);
        imgui.present();
        window.swap_buffers();
    }

    logger.info(LogCategory::Core, "Application shutting down: " + config.title);
    return 0;
}

void Application::process_application_input(const platform::Input& input, platform::Window& window,
                                            bool keyboard_captured) const {
    if (keyboard_captured) {
        return;
    }
    if (input.is_key_pressed(platform::Key::Escape)) {
        window.set_should_close(true);
    }
    if (input.is_key_pressed(platform::Key::F11)) {
        window.toggle_fullscreen();
    }
}

}  // namespace engine::core
