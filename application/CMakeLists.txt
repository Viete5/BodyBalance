add_library(bodybalance_core
    src/simulation/external_effects.cpp
    src/simulation/simulation.cpp
)
target_include_directories(bodybalance_core PUBLIC include)
target_link_libraries(bodybalance_core PUBLIC engine_physics)
enable_project_warnings(bodybalance_core)

if(BALANCE_BUILD_GUI)
    add_library(bodybalance_ui
        src/scene/balance_scene.cpp
        src/ui/scene_viewport.cpp
        src/ui/simulation_panel.cpp
        src/ui/inspector.cpp
    )
    target_link_libraries(bodybalance_ui PUBLIC bodybalance_core engine_physics_renderer)
    enable_project_warnings(bodybalance_ui)

    add_executable(bodybalance src/main.cpp)
    target_link_libraries(bodybalance PRIVATE bodybalance_ui)
    target_compile_definitions(bodybalance PRIVATE BODYBALANCE_ENGINE_ASSETS_DIR="${ENGINE_ASSETS_DIR}")
    enable_project_warnings(bodybalance)
endif()
