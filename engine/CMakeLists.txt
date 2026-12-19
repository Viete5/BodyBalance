add_library(engine_physics src/physics/physics_world.cpp)
target_link_libraries(engine_physics PUBLIC box2d)
target_include_directories(engine_physics PUBLIC include ../include_external)
enable_project_warnings(engine_physics)

add_library(engine_core
    src/core/time.cpp
    src/graphics/camera2d.cpp
)
target_include_directories(engine_core PUBLIC include)
enable_project_warnings(engine_core)

if(ENGINE_BUILD_GUI)
    add_library(engine_graphics
        src/platform/input.cpp
        src/platform/window.cpp
        src/graphics/renderer2d.cpp
        src/graphics/opengl/GLVertexBuffer.cpp
        src/graphics/opengl/GLVertexArray.cpp
        src/graphics/opengl/GLIndexBuffer.cpp
        src/graphics/opengl/GLShaderProgram.cpp
    )
    target_link_libraries(engine_graphics PUBLIC engine_core glfw OpenGL::GL)
    target_compile_definitions(engine_graphics PUBLIC GLFW_INCLUDE_NONE GL_SILENCE_DEPRECATION)
    enable_project_warnings(engine_graphics)

    foreach(shader IN ITEMS primitives.vert primitives.frag)
        configure_file(
            ../assets/engine/shaders/${shader}
            "${ENGINE_ASSETS_DIR}/shaders/${shader}"
            COPYONLY
        )
    endforeach()
endif()
