#include "controls.hpp"
#include "../graphics/debug_renderer.hpp"
#include "../graphics/opengl.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace balance {
namespace {

constexpr char glsl_version[] = "#version 330 core";

class GlfwSession {
public:
    GlfwSession() {
        glfwSetErrorCallback([](int code, const char* message) {
            std::fprintf(stderr, "GLFW %d: %s\n", code, message);
        });
        if (!glfwInit()) {
            throw std::runtime_error("Unable to initialize GLFW");
        }
    }

    ~GlfwSession() { glfwTerminate(); }
};

auto create_window() {
#ifdef __APPLE__
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
#endif
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    auto window = std::unique_ptr<GLFWwindow, decltype(&glfwDestroyWindow)>(
        glfwCreateWindow(1280, 800, "Body Balance | Physics Lab", nullptr, nullptr), glfwDestroyWindow);
    if (!window) {
        throw std::runtime_error("Unable to create the OpenGL Core Profile context");
    }
    glfwSetWindowSizeLimits(window.get(), 680, 460, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwMakeContextCurrent(window.get());
    return window;
}

class ImGuiSession {
public:
    explicit ImGuiSession(GLFWwindow* window) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::GetIO().IniFilename = nullptr;
        ImGui::StyleColorsDark();
        auto& style = ImGui::GetStyle();
        style.WindowPadding = {15, 13};
        style.ItemSpacing = {7, 7};
        style.FramePadding = {7, 4};
        style.FrameRounding = 4;
        style.Colors[ImGuiCol_WindowBg] = {0.078f, 0.102f, 0.136f, 1};
        style.Colors[ImGuiCol_Border] = {0.19f, 0.25f, 0.33f, 1};

        if (!ImGui_ImplGlfw_InitForOpenGL(window, true)) {
            ImGui::DestroyContext();
            throw std::runtime_error("Unable to initialize the Dear ImGui GLFW backend");
        }
        if (!ImGui_ImplOpenGL3_Init(glsl_version)) {
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext();
            throw std::runtime_error("Unable to initialize the Dear ImGui OpenGL backend");
        }
    }

    ~ImGuiSession() {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
    }
};

struct CanvasLayout {
    CanvasLayout(int width, int height, int logical_width, int logical_height,
                 float sidebar, int count)
        : pixel_scale_x(static_cast<float>(width) / logical_width),
          pixel_scale_y(static_cast<float>(height) / logical_height), count(count) {
        const int area_start = static_cast<int>(std::lround(sidebar * pixel_scale_x));
        const int area_width = width - area_start;
        for (int i = 0; i < count; ++i) {
            const int start = area_start + area_width * i / count;
            const int end = area_start + area_width * (i + 1) / count;
            viewports[i] = {start, end - start, height};
        }
    }

    int hit(float x) const {
        for (int i = 0; i < count; ++i) {
            const auto view = viewports[i];
            if (x >= view.x && x < view.x + view.width) {
                return i;
            }
        }
        return -1;
    }

    float pixel_scale_x;
    float pixel_scale_y;
    int count;
    std::array<Viewport, 2> viewports{};
};

class CanvasInput {
public:
    void update(const CanvasLayout& layout, std::array<Camera, 2>& cameras,
                Experiment& experiment, Controls& controls) {
        const auto& io = ImGui::GetIO();
        const float x = io.MousePos.x * layout.pixel_scale_x;
        const float y = io.MousePos.y * layout.pixel_scale_y;
        const int under_cursor = layout.hit(x);
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
            drag_view_ = -1;
        }
        if (!io.WantCaptureMouse && under_cursor >= 0) {
            auto& camera = cameras[under_cursor];
            const auto viewport = layout.viewports[under_cursor];
            if (io.MouseWheel != 0 && drag_view_ < 0) {
                const b2Vec2 before = camera.world_at(x, y, viewport);
                camera.half_height = std::clamp(
                    camera.half_height * std::pow(0.84f, io.MouseWheel), 0.65f, 120.0f);
                camera.center += before - camera.world_at(x, y, viewport);
            }
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
                drag_view_ = under_cursor;
            }
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                const b2Vec2 point = camera.world_at(x, y, viewport);
                const auto& world = experiment.world(under_cursor);
                for (BodyId id = world.body_count() - 1; id >= 0; --id) {
                    const b2Fixture* fixture = world.body(id).GetFixtureList();
                    for (; fixture; fixture = fixture->GetNext()) {
                        if (fixture->TestPoint(point)) {
                            controls.selected_world = under_cursor;
                            controls.selected_body = id;
                            return;
                        }
                    }
                }
            }
        }
        if (drag_view_ >= 0 && drag_view_ < layout.count) {
            auto& camera = cameras[drag_view_];
            const auto viewport = layout.viewports[drag_view_];
            const float units_per_pixel = 2 * camera.half_height / viewport.height;
            camera.center.x -= io.MouseDelta.x * layout.pixel_scale_x * units_per_pixel;
            camera.center.y += io.MouseDelta.y * layout.pixel_scale_y * units_per_pixel;
            camera.center.x = std::clamp(camera.center.x, -10000.0f, 10000.0f);
            camera.center.y = std::clamp(camera.center.y, -10000.0f, 10000.0f);
        }
    }

    void reset() { drag_view_ = -1; }

private:
    int drag_view_ = -1;
};

void draw_world(DebugRenderer& renderer, PhysicsWorld& world, const Camera& camera,
                Viewport viewport, const Controls& controls, int world_index) {
    renderer.grid(camera, viewport);
    uint32 flags = b2Draw::e_shapeBit;
    if (controls.show_joints) flags |= b2Draw::e_jointBit;
    if (controls.show_centers) flags |= b2Draw::e_centerOfMassBit;
    renderer.SetFlags(flags);
    world.debug_draw(renderer);

    if (controls.show_contacts) {
        const auto contacts = world.contacts();
        for (int i = 0; i < contacts.get_length(); ++i) {
            const auto& point = contacts[i];
            renderer.DrawPoint(point.position, 6, {0.97f, 0.53f, 0.27f});
            renderer.DrawSegment(point.position, point.position + 0.16f * point.normal,
                                 {0.97f, 0.53f, 0.27f});
        }
    }
    if (controls.show_velocities) {
        for (BodyId id = 0; id < world.body_count(); ++id) {
            const auto& body = world.body(id);
            const auto center = body.GetWorldCenter();
            renderer.arrow(center, center + 0.25f * body.GetLinearVelocity(), {0.34f, 0.81f, 1.0f});
        }
    }
    const auto effect = controls.vector_overlay();
    if (controls.show_forces && effect && effect->world == world_index) {
        const auto center = world.body(effect->body).GetWorldCenter();
        renderer.arrow(center, center + effect->displacement, {0.99f, 0.63f, 0.26f});
    }
    if (controls.selected_world == world_index) {
        const auto center = world.body(controls.selected_body).GetWorldCenter();
        renderer.DrawCircle(center, 0.13f, {0.42f, 0.89f, 1.0f});
    }
    renderer.flush(camera, viewport);
}

void label_canvas(Scene scene, const CanvasLayout& layout, float height) {
    ImDrawList* overlay = ImGui::GetForegroundDrawList();
    const float left = layout.viewports[0].x / layout.pixel_scale_x;
    if (layout.count == 2) {
        const float divider = layout.viewports[1].x / layout.pixel_scale_x;
        overlay->AddLine({divider, 0}, {divider, height}, IM_COL32(57, 74, 94, 255));
        overlay->AddText({left + 17, 15}, IM_COL32(215, 228, 244, 255), "World A");
        overlay->AddText({divider + 17, 15}, IM_COL32(215, 228, 244, 255), "World B");
    } else {
        overlay->AddText({left + 17, 15}, IM_COL32(215, 228, 244, 255),
                         scene_names[static_cast<std::size_t>(scene)]);
    }
    overlay->AddText({left + 17, height - 23}, IM_COL32(150, 170, 192, 255),
                     "Click to select   /   Right-drag to pan   /   Scroll to zoom");
}

void verify_canvas(Viewport view) {
    std::vector<unsigned char> pixels(static_cast<std::size_t>(view.width) * view.height * 4);
    glReadPixels(view.x, 0, view.width, view.height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
        const int red = pixels[i];
        const int green = pixels[i + 1];
        const int blue = pixels[i + 2];
        if (red > 145 && red > green + 25 && blue > 125 && std::abs(green - blue) < 14) {
            return;  // A dynamic body's outline is present in the framebuffer.
        }
    }
    throw std::runtime_error("Graphics smoke test: no dynamic body pixels in canvas");
}

int run(bool smoke) {
    GlfwSession glfw;
    auto window = create_window();
    glfwSwapInterval(smoke ? 0 : 1);
    ImGuiSession imgui(window.get());
    DebugRenderer renderer;
    if (smoke) {
        std::printf("OpenGL %s, renderer %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
    }

    Experiment experiment;
    Controls controls;
    FrameClock clock;
    controls.selected_body = experiment.world(0).body_count() - 1;
    std::array<Camera, 2> cameras;
    CanvasInput input;
    double previous_time = glfwGetTime();
    int frame = 0;
    constexpr int frames_per_scene = 5;
    const int smoke_frames = frames_per_scene * static_cast<int>(scene_names.size());

    while (!glfwWindowShouldClose(window.get()) && (!smoke || frame < smoke_frames)) {
        glfwPollEvents();
        const double now = glfwGetTime();
        const double elapsed = now - previous_time;
        previous_time = now;

        if (smoke && frame % frames_per_scene == 0) {
            controls.select_scene(experiment, clock, static_cast<Scene>(frame / frames_per_scene));
            if (experiment.scene() == Scene::limits) {
                glfwSetWindowSize(window.get(), 1100, 710);
            }
        }

        int framebuffer_width, framebuffer_height, width, height;
        glfwGetFramebufferSize(window.get(), &framebuffer_width, &framebuffer_height);
        glfwGetWindowSize(window.get(), &width, &height);
        if (framebuffer_width <= 1 || framebuffer_height <= 1 || width <= 1 || height <= 1) {
            glfwWaitEventsTimeout(0.05);
            continue;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        const float sidebar = std::clamp(width * 0.32f, 282.0f, 350.0f);
        controls.draw(experiment, clock, sidebar, static_cast<float>(height));

        if (controls.reset_camera) {
            for (auto& camera : cameras) {
                camera = Camera{};
                if (experiment.world_count() == 2) camera.half_height = 6.4f;
            }
            controls.reset_camera = false;
            input.reset();
        }

        const CanvasLayout layout(framebuffer_width, framebuffer_height, width, height,
                                  sidebar, experiment.world_count());
        if (!smoke) {
            input.update(layout, cameras, experiment, controls);
        }
        int ticks = 0;
        if (smoke || controls.step_requested) {
            ticks = 1;
            controls.step_requested = false;
        } else if (controls.running) {
            ticks = clock.consume(elapsed, controls.speed);
        }
        for (int i = 0; i < ticks; ++i) {
            controls.tick(experiment);
        }

        glViewport(0, 0, framebuffer_width, framebuffer_height);
        glClearColor(0.037f, 0.052f, 0.077f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        for (int i = 0; i < experiment.world_count(); ++i) {
            draw_world(renderer, experiment.world(i), cameras[i], layout.viewports[i], controls, i);
            if (smoke && frame % frames_per_scene == frames_per_scene - 1) {
                verify_canvas(layout.viewports[i]);
            }
        }
        label_canvas(experiment.scene(), layout, static_cast<float>(height));
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        if (smoke) {
            if (const auto error = glGetError(); error != GL_NO_ERROR) {
                throw std::runtime_error("Graphics smoke test: OpenGL error " + std::to_string(error));
            }
            if (frame % frames_per_scene == frames_per_scene - 1) {
                std::printf("Rendered %s (%d viewports, %dx%d)\n", scene_names[frame / frames_per_scene],
                            experiment.world_count(), framebuffer_width, framebuffer_height);
            }
        }

        glfwSwapBuffers(window.get());
        ++frame;
    }

    if (smoke && frame != smoke_frames) {
        throw std::runtime_error("Graphics smoke test: window closed before all scenes rendered");
    }
    return 0;
}

}  // namespace
}  // namespace balance

int main(int argc, char** argv) {
    const bool smoke = argc == 2 && std::string_view(argv[1]) == "--smoke";
    if (argc != 1 && !smoke) {
        std::fprintf(stderr, "Usage: %s [--smoke]\n", argv[0]);
        return 2;
    }
    try {
        return balance::run(smoke);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
