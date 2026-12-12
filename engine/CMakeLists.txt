add_library(engine_physics
    src/physics/physics_world.cpp
    src/physics/contacts.cpp
    src/physics/world_snapshot.cpp
)
target_link_libraries(engine_physics PUBLIC box2d)
target_include_directories(engine_physics PUBLIC include ../include_external)
enable_project_warnings(engine_physics)

add_library(engine_core
    src/core/log.cpp
    src/core/paths.cpp
    src/core/time.cpp
    src/graphics/camera.cpp
)
target_include_directories(engine_core PUBLIC include)
enable_project_warnings(engine_core)

if(ENGINE_BUILD_GUI)
    add_library(engine_imgui
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )
    target_include_directories(engine_imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
    target_link_libraries(engine_imgui PUBLIC glfw OpenGL::GL)

    add_library(engine_graphics
        src/core/application.cpp
        src/platform/input.cpp
        src/platform/window.cpp
        src/graphics/renderer2d.cpp
        src/graphics/opengl/GLVertexBuffer.cpp
        src/graphics/opengl/GLVertexArray.cpp
        src/graphics/opengl/GLIndexBuffer.cpp
        src/graphics/opengl/GLShaderProgram.cpp
        src/ui/imgui_session.cpp
    )
    target_link_libraries(engine_graphics PUBLIC engine_core engine_imgui)
    target_compile_definitions(engine_graphics PUBLIC GLFW_INCLUDE_NONE GL_SILENCE_DEPRECATION)
    enable_project_warnings(engine_graphics)

    add_library(engine_physics_renderer src/physics/physics_renderer.cpp)
    target_link_libraries(engine_physics_renderer PUBLIC engine_physics engine_graphics)
    enable_project_warnings(engine_physics_renderer)

    foreach(shader IN ITEMS primitives.vert primitives.frag)
        configure_file(
            ../assets/engine/shaders/${shader}
            "${ENGINE_ASSETS_DIR}/shaders/${shader}"
            COPYONLY
        )
    endforeach()
endif()
