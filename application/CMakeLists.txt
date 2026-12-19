add_library(bodybalance_core
    src/control/balance_controller.cpp
    src/control/joint_controller.cpp
    src/control/balance_analyzer.cpp
    src/model/human.cpp
    src/simulation/simulation.cpp
)
target_include_directories(bodybalance_core PUBLIC include)
target_link_libraries(bodybalance_core PUBLIC engine_physics)
enable_project_warnings(bodybalance_core)

if(BALANCE_BUILD_GUI)
    add_library(bodybalance_imgui
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )
    target_include_directories(bodybalance_imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
    target_link_libraries(bodybalance_imgui PUBLIC glfw OpenGL::GL)

    add_library(bodybalance_ui
        src/application.cpp
        src/ui/imgui_session.cpp
        src/ui/simulation_panel.cpp
    )
    target_link_libraries(bodybalance_ui PUBLIC bodybalance_core engine_graphics bodybalance_imgui)
    enable_project_warnings(bodybalance_ui)

    add_executable(bodybalance src/main.cpp)
    target_link_libraries(bodybalance PRIVATE bodybalance_ui)
    target_compile_definitions(bodybalance PRIVATE BODYBALANCE_ENGINE_ASSETS_DIR="${ENGINE_ASSETS_DIR}")
    enable_project_warnings(bodybalance)
endif()
