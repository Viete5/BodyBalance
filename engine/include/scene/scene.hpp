#ifndef SCENE_HPP
#define SCENE_HPP

namespace engine::core {
class Paths;
}

namespace engine::platform {
class Input;
class Window;
}

namespace engine::scene {

struct FrameContext {
    platform::Window& window;
    const platform::Input& input;
    double elapsed_seconds;
    bool mouse_captured;
};

class Scene {
public:
    virtual ~Scene() = default;

    // Контекст OpenGL остаётся активным при инициализации, отрисовке и уничтожении сцены.
    virtual void initialize(const core::Paths& paths) = 0;
    virtual void update(const FrameContext& frame) = 0;
    virtual void draw(const FrameContext& frame) = 0;

protected:
    Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;
};

}  // namespace engine::scene

#endif // SCENE_HPP
